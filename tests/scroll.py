from qa import *
with sync_playwright() as p:
 b=launch(p)
 for k in names:
  for m in ['html','host']:
   with native(k) as (url,s,c):
    t=load(b,k,m,url,w=1010,h=559)
    click(t,'#toggleTools')
    click(t,'#pinTools',265)
    t.mouse.move(622,420)
    print(k,m,'scroll area',info(t),'mouse',t.evaluate("matchMedia('(any-pointer:fine)').matches"))
    t.evaluate("""()=>{window.framesSeen=[];window.renderCounts=0;const f=renderAll;renderAll=function(...a){renderCounts++;return f(...a)};
     let prev=performance.now();function step(now){if(framesSeen.length<40){framesSeen.push([window.scrollY,Math.round(now-prev)]);prev=now;requestAnimationFrame(step)}}requestAnimationFrame(step)}""")
    t.mouse.wheel(0,100);t.wait_for_timeout(275)
    values=t.evaluate('framesSeen.map(e=>e[0])')
    print('positions',values[:14], 'rerenders',t.evaluate('renderCounts'))
    assert len(set(values))>=4 and t.evaluate('scrollY')==100
    assert t.evaluate('renderCounts')==0
    assert t.locator('#appHeader').bounding_box()['y']==0
    t.mouse.wheel(0,-100)
    t.wait_for_timeout(255)
    assert t.evaluate('scrollY')==0
    check=t.evaluate("""()=>{const t=document.getElementById('scheduleBody');let take=(deltaY,args)=>!t.dispatchEvent(new WheelEvent('wheel',{bubbles:true,cancelable:true,deltaY,...args}));return [take(2.7,{}),take(100,{ctrlKey:true}),take(100,{deltaX:1})]}""")
    assert check==[False,False,False],check
    t.emulate_media(reduced_motion='reduce')
    assert t.evaluate("document.body.dispatchEvent(new WheelEvent('wheel',{bubbles:true,cancelable:true,deltaY:100}))")
    assert not t.errors;t.close()
 b.close()
