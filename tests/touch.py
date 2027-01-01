"""Headless input regression test for Timetable 2.1."""
import os
from pathlib import Path
from playwright.sync_api import sync_playwright
def test(b,html,phone,personal=False):
 p=b.new_page(viewport={'width':390 if phone else 1366,'height':844 if phone else 768}, is_mobile=phone,has_touch=True,timezone_id='Asia/Tashkent')
 p.set_default_timeout(3000)
 p.clock.set_fixed_time("2027-01-01T14:10:00+05:00")
 errors=[]
 p.on('pageerror',lambda e:errors.append(str(e)[:145]))
 p.route('**/*',lambda r:r.continue_() if r.request.url.startswith('file:') else r.abort())
 if phone:p.add_init_script('window.TimetablePhone={theme(){},save(){},publish(){},wifi(){}}')
 p.goto(html.resolve().as_uri());p.wait_for_timeout(410)
 p.on('dialog',lambda d:d.accept())
 client=p.context.new_cdp_session(p)
 def tap(kind,x=0,y=0):
  pts=[] if kind in ('Cancel','End') else [{'x':x,'y':y,'id':1,'force':.65}]
  client.send('Input.dispatchTouchEvent',{'type':'touch'+kind,'touchPoints':pts})
 def pos():
  return p.evaluate("""()=>[scrollY,new DOMMatrix(getComputedStyle(plannerMain).transform).m42,ttTouchBusy(),document.querySelectorAll('.tt-down').length,document.documentElement.dataset.touch]""")
 def press(selector):
  node=p.locator(selector).first
  node.scroll_into_view_if_needed()
  r=node.bounding_box();tap('Start',r['x']+r['width']*.5,r['y']+r['height']*.5)
  p.wait_for_timeout(95)
  assert node.evaluate("n=>n.classList.contains('tt-down')&&new DOMMatrix(getComputedStyle(n).transform).m11<.995"),selector
  tap('Cancel');p.wait_for_timeout(380)
  assert not p.locator('.tt-down').count()
 assert not errors,errors
 assert pos()[-1]=='full',pos()
 assert p.evaluate('activeViewTab')==('today' if phone else 'matrix')
 assert p.evaluate("tt2.week().flatMap(r=>r[1]).length")==(35 if personal else 0)
 print('initial view',p.evaluate('activeViewTab'),personal,p.evaluate("viewWeekStart"))
 press('#toggleTools')
 if phone:
  if not personal:
   assert p.locator('#ttOpenWeek').is_visible()
   p.evaluate("""()=>{ const d=isoDateOf(new Date());tt2.applyRows(Array.from({length:8},(_,i)=>({a:toTime(480+60*i),b:toTime(525+60*i),subject:'Class '+i,room:'A',exam:false,d})));goThisWeek();switchWorkspaceTab('today');}""")
   p.wait_for_timeout(250)
  assert p.locator('.phone-lesson').count()>=6,p.locator('#todayViewSection').inner_text()
  press('.phone-next');press('.phone-lesson')
 else:
  press('td[data-event]' if personal else 'td[role="button"]')
  press('th[role="button"]')
 p.evaluate('scrollTo(0,0)')
 tap('Start',170,375)
 for i in range(1,8):tap('Move',170,375+23*i)
 assert pos()[1]>24 and pos()[3]==0,pos()
 tap('End');p.wait_for_timeout(37);tap('Start',169,438)
 held=pos()[1]
 p.wait_for_timeout(90)
 assert held>0 and pos()[1]==held,(pos(),held)
 tap('Move',169,457);tap('Move',169,486);tap('End');p.wait_for_timeout(650)
 assert pos()[1]==0 and not pos()[2],pos()
 assert not p.locator('[data-a11y-overlay]:not(.hidden)').count()
 print('press, stretch, re-grab and no accidental activation OK')
 if phone:
  p.set_viewport_size({'width':360,'height':490});p.wait_for_timeout(200)
  tap('Start',154,423)
  for yy in [413,395,377,359]:tap('Move',154,yy);p.wait_for_timeout(8)
  tap('End');start=pos()[0];p.wait_for_timeout(44)
  assert pos()[0]>start and pos()[2],(start,pos())
  tap('Start',155,340);a=pos()[0];tap('End');p.wait_for_timeout(60)
  assert pos()[0]>a,(a,pos())
  p.wait_for_timeout(600);p.evaluate('scrollTo(0,99999)');p.wait_for_timeout(100)
  tap('Start',164,405);tap('Move',164,295);tap('Move',164,237);tap('End')
  assert pos()[1]<0,pos()
  p.emulate_media(reduced_motion='reduce');p.wait_for_timeout(80)
  assert pos()[1]==0 and pos()[-1]=='reduce',pos()
  p.emulate_media(reduced_motion='no-preference');p.evaluate('ttNativeMotion(true)');p.wait_for_timeout(70)
  assert pos()[-1]=='reduce'
  p.evaluate('ttNativeMotion(false);scrollTo(0,0)');p.set_viewport_size({'width':390,'height':844});p.wait_for_timeout(175)
  p.locator('.phone-lesson').first.tap()
  p.wait_for_timeout(165)
  assert p.locator('#cellModalContent').is_visible()
  p.keyboard.press('Escape');p.wait_for_timeout(180)
  print('momentum, both edges, OS switch and editor OK')
 else:
  p.mouse.move(675,325);p.mouse.wheel(0,120);p.wait_for_timeout(55)
  assert pos()[1]<0,pos()
  p.wait_for_timeout(510)
  p.locator('#toggleTools').focus();p.keyboard.down('Space');p.wait_for_timeout(75)
  assert pos()[3]==1,pos()
  p.keyboard.up('Space');p.wait_for_timeout(135)
  assert p.evaluate('document.documentElement.dataset.toolbar')=='open'
  p.locator('#toggleTools').click()
  print('keyboard, wheel OK')
 for view in ['day','analytics','matrix','today']:
  p.evaluate("v=>{switchWorkspaceTab(v);scrollTo(0,0)}",view);p.wait_for_timeout(160)
  assert p.evaluate('activeViewTab')==view
  if view=='analytics':press('#analyticsKpiGrid>div')
  if view=='day' and p.locator('#dayFocusCardsContainer>div').count():press('#dayFocusCardsContainer>div')
 p.evaluate("scrollTo(0,0)");p.locator('#toggleTools').click();p.locator('#twOpen').click();p.locator('[data-tw="tab1"]').click()
 press('[data-tw="tab0"]')
 p.locator('#twreduceMotion').check()
 p.locator('[data-tw="style"]').click();p.wait_for_timeout(230)
 assert pos()[-1]=='reduce',pos()
 p.reload();p.wait_for_timeout(330)
 assert pos()[-1]=='reduce',pos()
 node=p.locator('#toggleTools')
 node.scroll_into_view_if_needed()
 r=node.bounding_box();tap('Start',r['x']+16,r['y']+16);p.wait_for_timeout(75)
 assert node.evaluate("e=>e.classList.contains('tt-down')&&!e.classList.contains('tt-squeeze')&&getComputedStyle(e).transform==='none'")
 tap('Cancel')
 print('all views, saved motion preference and static highlight OK')
 assert not errors,errors
 p.close()
if __name__=='__main__':
 with sync_playwright() as api:
  b=api.chromium.launch(executable_path=os.getenv('TIMETABLE_CHROME') or None,args=['--no-sandbox'])
  for k in ['public']:
   for mobile in [True,False]:
    t=Path('android/assets/planner.html' if mobile else 'web/Timetable.html')
    test(b,t,mobile)
  b.close()
