from playwright.sync_api import sync_playwright
from common import *
import time,os,secrets,subprocess,traceback,sys
from contextlib import contextmanager
def launch(p):
 return p.chromium.launch(executable_path=os.environ.get('TIMETABLE_CHROME'),args=['--disable-gpu','--no-sandbox','--disable-dev-shm-usage'])
bridge="""window.chrome=window.chrome||{};window.msgs=[];window.chrome.webview={postMessage(message){msgs.push(message)},addEventListener(type,callback){const prev=window.receiveFromWindows;window.receiveFromWindows=e=>{prev?.(e);callback(e)}}};"""
@contextmanager
def native(k):
 path=Path('build')
 saved=path/'sample.json'
 saved.unlink(missing_ok=True)
 code=secrets.token_hex(32)
 process=subprocess.Popen([str(path/'host'),str(Path('web/Timetable.html')),str(saved)],env={**os.environ,'TIMETABLE_TEST_CODE':code},stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
 url=process.stdout.readline().strip()
 assert url
 try:yield url,saved,code
 finally:
  process.terminate();process.wait()
def load(b,k,mode='html',address=None,w=1366,h=768,online=False):
 phone=mode=='phone'
 if phone:w,h=390,844
 t=b.new_page(viewport={'width':w,'height':h},is_mobile=phone,has_touch=phone,timezone_id='Asia/Tashkent')
 t.set_default_timeout(3600)
 t.errors=[]
 def err(e):
  t.errors.append(e);print('PAGE ERROR',str(e)[:149])
 t.on('pageerror',err)
 if mode=='host':
  t.add_init_script(bridge)
  t.goto(address)
 if phone:
  t.add_init_script('window.TimetablePhone={theme(v){this.dark=v},publish(x){this.last=JSON.parse(x)},save(kind,body){this.saved={kind,body}},printPage(){this.printed=true}}')
  t.route('https://appassets.androidplatform.net/timetable/',lambda route:route.fulfill(path='android/assets/planner.html',content_type='text/html;charset=UTF-8'))
  t.goto('https://appassets.androidplatform.net/timetable/')
 if mode=='html':
  if not online:t.route('http://127.0.0.1:*/**',lambda r:r.abort())
  t.goto((Path('web/Timetable.html')).resolve().as_uri())
 t.evaluate('document.fonts.ready')
 t.wait_for_timeout(265)
 assert not t.errors
 return t
def click(t,sel,wait=110):
 t.locator(sel).first.click()
 t.wait_for_timeout(wait)
def info(t):
 return t.evaluate("""()=>[appMode,activeViewTab,document.documentElement.dataset.toolbar,document.querySelectorAll("td[data-event]").length,innerWidth,document.documentElement.scrollWidth,innerHeight,document.documentElement.scrollHeight,document.querySelector(".brand-icon").naturalWidth]""")
def view(b,k):
 with native(k) as (url,s,c):
  for m in ['host','html','phone']:
   t=load(b,k,m,url)
   print(k,m,info(t))
   if m=='host':print(t.evaluate('window.msgs'))
   name='build/'+k+'-'+m
   t.screenshot(path=name+'.png')
   click(t,'#toggleTools')
   t.screenshot(path=name+'-open.png')
   if m=='host':
    click(t,'#pinTools')
    for x in [1060,820,700,520]:
     t.set_viewport_size({'width':x,'height':660});t.wait_for_timeout(140)
     print('resize',info(t))
     t.screenshot(path=name+'-'+str(x)+'.png')
   assert not t.errors
   t.close()
if __name__=='__main__':
 with sync_playwright() as p:
  b=launch(p)
  for k in names:
   view(b,k)
  b.close()
