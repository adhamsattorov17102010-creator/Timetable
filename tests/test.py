import os,sys,json,secrets,subprocess,tempfile,time,copy
from pathlib import Path
from urllib import request,parse
class Pair:
 def __init__(self,k):
    self.temp=tempfile.TemporaryDirectory();path=Path(self.temp.name)
    self.k=k;self.root=Path('.')
    self.path=path/'pc';self.phone=path/'android'
    self.header=path/'pc.status'
    self.data=json.loads((self.root/'android/assets/starter.json').read_text())
    self.pc=None;self.mobile=None
    self.start();self.connect()
 def start(self):
    if self.pc:self.stop()
    self.header.unlink(missing_ok=True)
    self.pc=subprocess.Popen([str(self.root/'build/host'),str(self.root/'web/Timetable.html'),str(self.path)],env={**os.environ,'TIMETABLE_TEST_CODE':secrets.token_hex(32)},stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    self.url=self.pc.stdout.readline().strip()
    assert self.url
    self.status()
 def connect(self):
    if self.mobile:self.mobile.terminate();self.mobile.wait()
    name='school'
    self.mobile=subprocess.Popen(['java','-cp','sdk/json.jar:build/remote/'+self.k,'com.timetable.'+name+'.Client',str(self.phone)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
 def android(self,cmd,**kw):
    self.mobile.stdin.write(json.dumps(dict(cmd=cmd,**kw))+'\n');self.mobile.stdin.flush()
    r=json.loads(self.mobile.stdout.readline())
    assert 'pin' not in r and 'token' not in r
    return r
 def status(self,st=None):
    for _ in range(220):
        try:
            r=json.loads(self.header.read_text())
            if not st or r['state']==st:return r
        except (ValueError,OSError):pass
        time.sleep(.018)
    raise RuntimeError('PC status timeout '+str(st)+' actual '+json.loads(self.header.read_text())['state'])
 def action(self,cmd,st=None):
    c=self.path.with_suffix('.command')
    f=self.path.with_suffix('.part');f.write_text(cmd);f.replace(c)
    for _ in range(120):
        if not c.exists():break
        time.sleep(.017)
    time.sleep(.013)
    return self.status(st)
 def update(self,profile=None):
    if profile is not None:
        r=self.update()
        request.urlopen(request.Request(self.url+'save',data=json.dumps(dict(revision=r['revision'],profile=profile,pick='')).encode(),headers={'Content-Type':'application/json','Origin':'http://'+parse.urlparse(self.url).netloc,'X-Timetable':'planner'}),timeout=5).read()
    return json.load(request.urlopen(self.url+'data',timeout=5))
 def stop(self):
    if self.pc:self.pc.terminate();self.pc.wait();self.pc=None
 def close(self):
    self.stop()
    if self.mobile:self.mobile.terminate();self.mobile.wait()
    self.temp.cleanup()
def run(k):
 t=Pair(k)
 try:
    def go(expect,cmd='tick',**kw):
        r=t.android(cmd,**kw);assert r['state']==expect,[cmd,expect,r['state']];return r
    print('Testing',k,flush=True)
    d=copy.deepcopy(t.data)
    assert t.status()['state']=='off'
    t.action('pair','pairing')
    go('compare','find',data=d,host='127.0.0.1')
    go('off','cancel')
    t.status('pairing')
    q=go('compare','find',data=d,host='127.0.0.1')
    assert t.status('compare')['code']==q['code']
    t.action('reject','off')
    assert t.android('confirm')['state'] in ['offline','rejected']
    t.android('cancel')
    print('  Pair rejected and no writes',flush=True)
    assert not t.path.exists()
    t.action('pair','pairing')
    q=go('compare','find',data=d)
    assert t.status('compare')['code']==q['code']
    go('compare','confirm')
    assert not t.path.exists()
    t.action('approve','linked')
    go('linked')
    go('linked')
    print('  Manual IP, discovery, two-sided confirmation and initial sync',flush=True)
    def ack(r):
        go('linked','ack',data=r['data'],revision=r['revision'])
        return r['data']
    d['prefs']['title']='Phone 1'
    go('linked','edit',data=d)
    t.action('editing')
    go('editing')
    assert t.update()['profile']['prefs']['title']!='Phone 1'
    t.action('idle')
    go('linked')
    saved=t.update()['profile']
    assert saved['prefs']['title']=='Phone 1'
    saved['prefs']['title']='PC 2'
    t.update(saved)
    r=go('pending');assert r['data']['prefs']['title']=='PC 2'
    saved['prefs']['title']='PC 3'
    t.update(saved)
    t.connect();r=go('pending','background')
    assert r['data']['prefs']['title']=='PC 3'
    d=ack(r)
    go('linked')
    print('  Android to PC, PC to Android, pending download after phone restart',flush=True)
    t.stop()
    d['prefs']['title']='Offline phone'
    t.android('edit',data=d);go('offline')
    t.connect();t.start();t.status('linked')
    saved=t.update()['profile']
    saved['showSaturday']=not saved['showSaturday']
    t.update(saved)
    d=ack(go('pending'))
    assert d['prefs']['title']=='Offline phone' and d['showSaturday']==saved['showSaturday']
    print('  PC reboot, offline edits and automatic merge',flush=True)
    saved=t.update()['profile'];saved['prefs']['title']='PC new'
    t.update(saved)
    d['prefs']['title']='Phone new';t.android('edit',data=d)
    conflict=go('review')
    assert t.update()['profile']['prefs']['title']=='PC new'
    saved['prefs']['title']='PC newest';t.update(saved)
    conflict=go('review','phone',revision=conflict['revision'])
    go('linked','phone',revision=conflict['revision'])
    assert t.update()['profile']['prefs']['title']=='Phone new'
    t.android('unlink');t.status('off')
    print('  Collision held, stale choice refused, phone chosen, unlink',flush=True)
    t.action('pair','pairing')
    go('compare','find',data=t.data)
    t.action('approve','linked')
    conflict=go('review','confirm')
    assert conflict['first']
    d=ack(go('pending','pc',revision=conflict['revision']))
    assert d['prefs']['title']=='Phone new'
    t.action('remove','off')
    assert t.android('tick')['state'] in ['denied','offline']
    print('  Initial mismatch, PC chosen and revocation OK',flush=True)
 finally:t.close()
if __name__=='__main__':
 run('public')
