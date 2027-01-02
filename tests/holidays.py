from playwright.sync_api import sync_playwright
from pathlib import Path as P
import json
with sync_playwright() as api:
 b=api.chromium.launch(executable_path=__import__('os').environ.get('TIMETABLE_CHROME'),args=['--no-sandbox'])
 for k in ['public']:
  for mobile in [False,True]:
   path=P('android/assets/planner.html' if mobile else 'web/Timetable.html')
   p=b.new_page(viewport={'width':390 if mobile else 1366,'height':840},is_mobile=mobile,has_touch=mobile,timezone_id='Asia/Tashkent')
   if mobile:p.add_init_script('window.TimetablePhone={theme(){},publish(x){this.data=JSON.parse(x)},save(){},wifi(){},scanQR(){}}')
   errors=[]
   p.on('pageerror',lambda e:errors.append(str(e)[:195]));p.on('dialog',lambda d:d.accept())
   p.goto(path.resolve().as_uri());p.wait_for_timeout(300);p.set_default_timeout(3200)
   loc=p.locator;ev=p.evaluate
   if mobile:assert ev('activeViewTab')=='today';ev("switchWorkspaceTab('matrix')")
   def cmd(n):loc('[data-tw="'+n+'"]').first.click()
   def fill(k,v):loc('#tw'+k).fill(v)
   print(k,mobile,'loaded',errors)
   ev("tt2.applyRows([{d:'2027-01-05',a:'08:15',b:'09:00',exam:true,subject:'Exam Alpha',room:'Gym'}])")
   ev("tt2.applyRows([{d:'2027-01-04',repeat:true,a:'09:00',b:'10:00',exam:false,subject:'Regular lesson',room:'101'}])")
   orig=ev('JSON.stringify(buildBackupPayload().templateA)')
   loc('#toggleTools').click();loc('#twOpen').click();cmd('tab6');cmd('newBreak')
   fill('Holiday','Winter break');fill('First','2027-01-04');fill('Last','2027-01-17')
   for day,subject in [('1','Chemistry practice'),('2','Physics review'),('7','Reading')]:
    loc('#twDow').select_option(day);fill('Topic',subject);fill('Begin','14:00');fill('Finish','15:30');cmd('addSlot')
   cmd('saveBreak');p.wait_for_timeout(510)
   print('saved',errors,loc('#twError').text_content(),ev('viewWeekStart'),loc('[data-event="study"]').count(),loc('#twWeekend').inner_text())
   assert ev("tt2.week().map(x=>x[1].length)")==[1,2,0,0,0,0,1]
   assert ev("getSessions(0).length===0 && getSessions(4).length===0")
   assert loc('#scheduleBody [data-holiday] .clock-gap').count()==0
   ev("runCommand('add Blocked monday p1')")
   assert ev('JSON.stringify(buildBackupPayload().templateA)')==orig
   if mobile:assert ev("TimetablePhone.data.holidays[0].study.length")==3
   assert ev('JSON.stringify(buildBackupPayload().templateA)')==orig
   ev("navigateWeek(1)");assert ev("tt2.week().map(x=>x[1].length)")==[1,1,0,0,0,0,1]
   ev("navigateWeek(1)");assert ev("tt2.week().flatMap(r=>r[1]).length")==1 and ev("getSessions(0).some(e=>e.name==='Regular lesson')")
   p.reload();p.wait_for_timeout(340)
   assert ev("holidays[0].study.length")==3,errors
   if mobile:assert ev('activeViewTab')=='today';ev("switchWorkspaceTab('matrix')")
   ev("viewWeekStart='2027-01-04';prefs.layout='timeline';renderAll()")
   p.wait_for_timeout(280);print('timeline',loc('.tl-row .tw-study').count(),errors)
   assert loc('.tl-row .tw-study').count()==2
   assert not errors
   p.close()
 b.close()