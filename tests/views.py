from test import Pair
from functionality import *
def testUI(b,k):
 t=Pair(k);errors=[]
 js="""window.chrome=window.chrome||{};window.chrome.webview=Object.assign(new EventTarget(),{postMessage(message){if(message.startsWith('phone:'))pcCommand(message.slice(6)).then(s=>this.dispatchEvent(new MessageEvent('message',{data:'phone:'+JSON.stringify(s)})))}});"""
 mobile="""window.TimetablePhone={publish(x){this.widget=JSON.parse(x)},theme(d){},wifi(cmd,arg){nativePhone(cmd,arg).then(x=>{window.received=x.state;window.onWifiStatus(x)})}}"""
 try:
    def pc(cmd):return t.action(cmd) if cmd!='status' else t.status()
    def phone(cmd,arg):return t.android(cmd,**json.loads(arg))
    a=b.new_page(viewport={'width':1366,'height':768},timezone_id='Asia/Tashkent')
    p=b.new_page(viewport={'width':390,'height':844},is_mobile=True,has_touch=True,timezone_id='Asia/Tashkent')
    for x in (a,p):
        x.on('pageerror',lambda e:errors.append(str(e)[:94]))
        x.set_default_timeout(4900)
    a.expose_function('pcCommand',pc)
    a.add_init_script(js)
    a.goto(t.url)
    p.expose_function('nativePhone',phone)
    p.add_init_script(mobile)
    origin='https://appassets.androidplatform.net/timetable/'
    p.route(origin,lambda r:r.fulfill(path=str(t.root/'android/assets/planner.html'),content_type='text/html;charset=utf-8'))
    p.goto(origin)
    p.wait_for_timeout(470)
    def snap(page,tag):
        page.screenshot(path='build/remote/'+k+'-'+tag+'.png')
    def action(x,cmd):
        click(x,'#wifiPanel [data-cmd="'+cmd+'"]',218)
    for x,tag in [(a,'pc'),(p,'phone')]:
        if info(x)[2]=='closed':click(x,'#toggleTools')
        snap(x,tag+'-tools')
        print(k,tag,info(x),'errors',errors)
        assert x.locator('#wifiBtn').is_visible()
        click(x,'#wifiBtn')
        snap(x,tag+'-pair')
    action(a,'pair');t.status('pairing')
    action(p,'local')
    if os.environ.get('TIMETABLE_MANUAL') == '1':
        action(p,'manual')
        p.locator('#wsIP').fill('127.0.0.1')
        action(p,'connect')
        print('Manual address pairing')
    else:action(p,'find')
    p.locator('.ws-code').wait_for()
    a.locator('.ws-code').wait_for()
    assert p.locator('.ws-code').inner_text()==a.locator('.ws-code').inner_text()
    print('Matching codes')
    action(a,'approve');action(p,'confirm')
    p.wait_for_function('["review","pending","linked"].includes(window.received)')
    print('First link',p.evaluate('window.received'))
    if p.evaluate("received==='review'"):
        snap(p,'initial')
        action(p,'pc');action(p,'use-pc')
    p.wait_for_function("received==='linked'")
    action(p,'done');action(a,'done')
    print('Both devices connected')
    add(a,'Class from PC',False,'17:00')
    p.wait_for_function("Object.values(templateA.cellData).some(x=>x.customName==='Class from PC')",timeout=10600)
    assert p.evaluate('activeViewTab')=='today'
    p.evaluate("switchWorkspaceTab('matrix')")
    assert p.locator('td[data-event]').filter(has_text='Class from PC').count()==1
    print('14:00-15:30 lesson from PC reached phone')
    if info(p)[2]=='closed':click(p,'#toggleTools')
    mode(p,True)
    add(p,'Exam from Android',True)
    a.wait_for_function("listExams(getExamSet()).some(e=>e.cell.subject==='Exam from Android')",timeout=10700)
    assert a.evaluate('appMode')=='regular'
    print('14:00-15:30 exam from phone reached PC without switching views')
    p.reload();p.wait_for_timeout(1000)
    assert p.evaluate('appMode')=='exam'
    assert p.evaluate("listExams(getExamSet()).some(e=>e.cell.subject==='Exam from Android')")
    if info(p)[2]=='closed':click(p,'#toggleTools')
    click(p,'#wifiBtn');snap(p,'connected');action(p,'done')
    assert not errors,errors
    print('Persistence passed',k)
 except Exception:
    print('Errors',errors)
    for x,n in [(a,'pc'),(p,'phone')]:
        try:
            snap(x,n+'-fail')
            print(n,x.evaluate("""()=>[window.received,document.querySelector('#wsContent h2')?.innerText,document.querySelector('[data-a11y-overlay]:not(.hidden),.tt-modal:not(.hidden),dialog[open]:not(#wifiPanel)')?.id,document.activeElement?.tagName,document.hidden,document.documentElement.dataset.toolbar]"""))
        except:pass
    raise
 finally:
    a.close();p.close();t.close()
if __name__=='__main__':
 with sync_playwright() as runner:
    b=launch(runner)
    for k in names:testUI(b,k)
    b.close()
