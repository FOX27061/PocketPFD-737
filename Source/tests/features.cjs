/* Runs against features.py's isolated local test host only. */
'use strict';
const {chromium}=require('playwright'),assert=require('node:assert/strict'),path=require('node:path');
const [url,out]=process.argv.slice(2);
const delay=ms=>new Promise(resolve=>setTimeout(resolve,ms));
(async()=>{
 const b=await chromium.launch({executablePath:process.env.CHROME_PATH||'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
   headless:true,args:['--disable-background-networking','--no-first-run','--disable-component-update','--disable-sync']});
 let replies=[],issues=[];
 try{
   const p=await b.newPage({viewport:{width:932,height:430},hasTouch:true,isMobile:true,deviceScaleFactor:1});
   p.setDefaultTimeout(8000);
   p.on('pageerror',e=>issues.push(e.message));
   p.on('response',r=>{if(r.url().endsWith('/press'))replies.push([r.request().headers()['x-pocket-action'],r.status()])});
   async function exactly(name){
     for(let i=0;i<40&&!replies.length;i++)await delay(30);
     await delay(150);
     assert.deepEqual(replies,[[name,204]]);replies=[];
   }
   const open=async(show)=>{
     await p.goto(url+'?show='+show,{waitUntil:'domcontentloaded'});
     await p.waitForFunction(()=>document.getElementById('tabletState').classList.contains('paired')&&document.getElementById('notice').hidden);
     if(await p.locator('#hide').isVisible())await p.tap('#hide');
     await delay(240);
   };
   const tile=async()=>await p.locator('.tile[data-screen=efb]').boundingBox();
   const tap=async(x,y,name,flip=false)=>{
     const r=await tile();
     const pt=[r.x+r.width*x/894,r.y+r.height*(flip?1-y/590:y/590)];
     const target=await p.evaluate(pt=>{
       const t=document.elementFromPoint(...pt);
       return {pt,tag:t.tagName,id:t.id||t.dataset.screen||t.className,body:document.body.className,state:document.getElementById('tabletState').textContent};
     },pt);
     await p.touchscreen.tap(...pt);
     try{await exactly('e_'+name)}catch(e){
       console.log('target',name,JSON.stringify(target),JSON.stringify(issues));
       await p.screenshot({path:path.join(out,'tablet-debug.png')});
       throw e;
     }
   };
   await open('efb');
   await tap(154,167,'menu1');
   await tap(860,241,'right');
   await tap(383,554,'home');
   await tap(97,552,'back');
   await tap(849,19,'info');
   await tap(692,555,'spec');
   let r=await tile();
   await p.mouse.move(r.x+r.width*.85,r.y+r.height/2);await p.mouse.down();
   await p.mouse.move(r.x+r.width*.31,r.y+r.height/2,{steps:9});await p.mouse.up();
   await exactly('e_right');
   await p.mouse.move(r.x+r.width*.2,r.y+r.height*.34);await p.mouse.down();await delay(700);await p.mouse.up();
   await p.waitForSelector('#choose',{state:'visible'});assert.equal(replies.length,0);
   await p.tap('#choose');await p.tap('#layout');await p.tap('#flip');await p.tap('#done');await delay(240);
   await tap(155,330,'menu5',true);
   await p.evaluate(()=>localStorage.removeItem('ppfd3.layout'));
   await p.setViewportSize({width:393,height:852});
   await open('capt,efb');
   await tap(535,168,'menu3');
   await tap(726,337,'menu8');
   await p.setViewportSize({width:1180,height:820});
   await open('capt,nd,efb,upper');
   await tap(346,338,'menu6');
   await open('efb');
   await tap(535,331,'menu7');
   await p.waitForFunction(()=>!document.getElementById('aviKeys').hidden);
   r=await tile();
   await p.mouse.move(r.x+r.width*.69,r.y+r.height*.37);await p.mouse.down();
   await p.mouse.move(r.x+r.width*.22,r.y+r.height*.38,{steps:10});await p.mouse.up();
   await exactly('e_avi_pan_right');
   await p.touchscreen.tap(r.x+r.width*.32,r.y+r.height*.32);
   await p.waitForSelector('#aviKeys button:not(:disabled)');
   assert.equal(replies.length,0);
   for(const name of ['zoom_in','zoom_out','recentre']){
     await p.tap('#aviKeys [data-action=avi_'+name+']');await exactly('e_avi_'+name);
   }
   await p.setViewportSize({width:320,height:620});await delay(210);
   assert(await p.locator('#aviKeys').evaluate(e=>e.scrollWidth<=e.clientWidth+1&&e.getBoundingClientRect().left>=0));
   await p.tap('#hide');await delay(210);
   await tap(390,554,'home');
   await p.waitForFunction(()=>document.getElementById('aviKeys').hidden);
   console.log('AviTab swipe, visible commands, menu lockout and narrow layout passed');
   await p.setViewportSize({width:852,height:393});
   await p.goto(url+'?show=capt',{waitUntil:'domcontentloaded'});await p.waitForSelector('#screen img');
   await p.tap('#tools [data-mode=mcp]');
   await p.waitForSelector('#switches .leverKey:not(:disabled)');
   await p.waitForFunction(()=>document.querySelector('[data-action="flight_director_toggle"]')?.getAttribute('aria-checked')==='false');
   await delay(370);
   const sel=n=>'[data-action="'+n+'"]';
   const fd='flight_director_toggle';
   const test=sel(fd);
   await p.evaluate(sel=>{
     window.motion=[];
     const b=document.querySelector(sel),c=b.querySelector('.lever u');
     window.motionStart=0;
     const tick=()=>{
       const r=c.getBoundingClientRect();
       window.motion.push([Math.round(performance.now()-window.motionStart),r.top,r.height]);
       if(performance.now()-window.motionStart<750)requestAnimationFrame(tick);
     };
     b.addEventListener('pointerdown',()=>{window.motionStart=performance.now();tick()},{once:true,capture:true});
   },test);
   await p.tap(test);await exactly('m_'+fd);
   await p.waitForFunction(s=>document.querySelector(s).getAttribute('aria-checked')==='true',test);
   await delay(820);
   const track=await p.evaluate(()=>window.motion);
   assert(track.length>4&&track.every(z=>z[2]>6)&&track[0][1]-track.at(-1)[1]>20,JSON.stringify(track));
   assert(new Set(track.map(t=>Math.round(t[1]))).size>=3,'no intermediate positions');
   const tapTo=async(n,dir,emit=true)=>{
     const rect=await p.locator(sel(n)).boundingBox();
     const x=rect.x+rect.width*.34,y=rect.y+rect.height*.5;
     await p.mouse.move(x,y-rect.height*.25*dir);await p.mouse.down();
     await p.mouse.move(x,y+rect.height*.25*dir,{steps:6});await p.mouse.up();
     if(emit)await exactly('m_'+n);
     else {await delay(280);assert.equal(replies.length,0)}
   };
   await tapTo(fd,-1,false);await tapTo(fd,1);
   await tapTo('flight_director_fo_toggle',-1);
   await tapTo('autothrottle_arm_toggle',-1);
   await tapTo('disconnect_toggle',1);
   await delay(340);
   await p.screenshot({path:path.join(out,'v42-switches.png')});
   await p.emulateMedia({reducedMotion:'reduce'});
   assert.equal(await p.locator(test+' .lever u').evaluate(e=>getComputedStyle(e).transitionDuration),'0s');
   assert.deepEqual(issues,[]);
   console.log('Touch: single / combined / flipped EFB, arrow swipe, long press toolbar; 4 switches and same-direction lockout passed. '+track.length+' animation samples, no flat lever.');
 }finally{await b.close()}
})().catch(e=>{console.error(e.message?.slice(0,900),e.stack?.slice(-450));process.exitCode=1});
