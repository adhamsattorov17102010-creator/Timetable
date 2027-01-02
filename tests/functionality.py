from qa import *
def add(t,title,exam,at='08:30'):
 tr=t.locator('#scheduleBody tr').first
 tr.locator('td[data-start="'+at+'"]').first.click()
 for selector,value in zip(['exSubject','exStart','exEnd'] if exam else ['modalSubjectInput','modalStartInput','modalEndInput'],[title,'14:00','15:30']):
  t.locator('#'+selector).fill(value)
 click(t,'#exSaveBtn' if exam else '#saveCellBtn',210)
 card=tr.locator('td[data-event][data-start="14:00"][data-end="15:30"]').filter(has_text=title)
 card.first.wait_for()
 assert abs(card.first.bounding_box()['x']-t.locator('#scheduleHead [data-start="14:00"]').first.bounding_box()['x'])<2
def mode(t,exam):click(t,'.mode-switch [data-mode="'+('exam' if exam else 'regular')+'"]')
def synced(t):
 t.wait_for_function("document.querySelector('#dbLaunch').textContent==='Synced'",timeout=11000)
def app(b,k):
 with native(k) as (url,saved,code):
  t=load(b,k,'host',url)
  assert t.evaluate('msgs.filter(m=>!m.startsWith("phone:"))')==['loaded'] and t.locator('#nativeWidget').is_visible()
  assert info(t)[3]==0
  assert t.evaluate('listExams(getExamSet()).length===0 && prefs.mode==="dark"&&categories.length===8')
  click(t,'#toggleTools')
  if k=='public':
   click(t,'#dbLaunch')
   assert t.evaluate('msgs.at(-1)')=='code'
  click(t,'#pinTools')
  assert info(t)[2]=='pinned'
  add(t,'Math Studio',False,'17:00')
  t.wait_for_timeout(560)
  assert saved.exists(),t.locator('#dbLaunch').get_attribute('title')
  data=json.loads(saved.read_text())
  assert data['prefs']['toolbarPinned']
  assert any(i['customName']=='Math Studio' and i['customStart']=='14:00' for i in data['templateA']['cellData'].values())
  print('Full window, pin, 14:00-15:30 grid and autosave OK')
  u=load(b,k,'html',online=True)
  click(u,'#toggleTools')
  if k=='public':
   click(u,'#dbLaunch')
   u.locator('#deviceCode').fill(code)
   with u.expect_navigation(timeout=6000):click(u,'#deviceGo',0)
   u.wait_for_timeout(480)
  u.wait_for_function("['Synced','Review'].includes(document.getElementById('dbLaunch').textContent)",timeout=6000)
  if u.locator('#dbLaunch').text_content()=='Review':
   if info(u)[2]=='closed':click(u,'#toggleTools')
   u.on('dialog',lambda d:d.accept())
   click(u,'#dbLaunch')
   click(u,'#dbUseWidget')
  synced(u)
  if u.locator("#dbPanel[open]").count():click(u,"#dbClose")
  assert u.locator('td[data-event]').filter(has_text='Math Studio').count()==1
  print('Full Windows session -> standalone file OK')
  if info(u)[2]=='closed':click(u,'#toggleTools')
  mode(u,True)
  add(u,'Test exam',True)
  u.wait_for_timeout(590)
  synced(u)
  if u.locator("#dbPanel[open]").count():click(u,"#dbClose")
  t.bring_to_front()
  t.wait_for_function("appMode==='exam'&&listExams(getExamSet()).some(e=>e.cell.subject==='Test exam'&&e.s===840&&e.e===930)",timeout=7800)
  print('HTML -> full app, live exam and date sync OK')
  u.close()
  if info(t)[2]=='closed':click(t,'#toggleTools')
  if info(t)[2]=='pinned':click(t,'#pinTools')
  click(t,'#nativeWidget')
  t.wait_for_function("msgs.includes('widget')")
  assert not json.loads(saved.read_text())['prefs'].get('toolbarPinned')
  assert not t.errors
  t.close()
  t=load(b,k,'host',url)
  t.wait_for_timeout(190)
  assert info(t)[2]=='closed' and info(t)[0]=='exam'
  click(t,'#toggleTools')
  mode(t,False)
  t.evaluate("receiveFromWindows({data:'requestClose'})")
  t.wait_for_function("msgs.includes('close')")
  assert json.loads(saved.read_text())['appMode']=='regular'
  assert not t.errors
  t.close()
  print('Widget switch, recovery and close while saving OK')
def phone(b,k):
 t=load(b,k,'phone')
 assert info(t)[1]=='today' and info(t)[3]==0
 t.evaluate("switchWorkspaceTab('matrix')")
 assert info(t)[3]==0
 t.evaluate("switchWorkspaceTab('today')")
 click(t,'#toggleTools');click(t,'#pinTools')
 mode(t,True)
 add(t,'New exam',True)
 t.wait_for_timeout(110)
 assert t.evaluate('Object.keys(TimetablePhone.last.examState.sets[0].cells).length')==1
 t.reload();t.wait_for_timeout(290)
 assert info(t)[2]=='pinned'
 assert t.locator('td[data-event]').filter(has_text='New exam').count()==1
 assert not t.errors
 t.close()
 print('Android layout, exam editor, widget payload, persist OK')
if __name__=='__main__':
 with sync_playwright() as p:
  b=launch(p)
  for k in names:
   for func in [app,phone]:
    print(k,func.__name__)
    try:func(b,k)
    except Exception:
     traceback.print_exc()
     for ctx in b.contexts:
      for page in ctx.pages:
       try:print('STATE',info(page),page.locator('#dbLaunch').get_attribute('title',timeout=230))
       except:pass
      ctx.close()
     raise
  b.close()
