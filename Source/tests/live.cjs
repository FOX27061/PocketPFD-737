const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert/strict'),crypto=require('crypto');
const [url,out]=process.argv.slice(2),bin=process.env.BUILD_DIR||path.resolve(__dirname,'../../bin');
const fixture=path.join(bin,'state-test.txt');
const hashes=JSON.parse(fs.readFileSync(path.join(bin,'screen-digests.json'),'utf8'));
const setMode=v=>fs.writeFileSync(fixture,v);
const pilot=['capt','nd'],copilot=['ndfo','fo'],main=['capt','nd','upper','fo','ndfo','lower'];
const shot=(page,name)=>page.screenshot({path:path.join(out,'m3-'+name+'.png')});
async function verify(p,keys,expectedCols){
 await p.waitForFunction(n=>document.querySelectorAll('#screen img').length===n&&document.querySelector('#notice').hidden,keys.length);
 const data=await p.evaluate(()=>Array.from(document.querySelectorAll('.tile')).map(t=>{
   const im=t.firstChild,b=t.getBoundingClientRect();
   return {key:t.dataset.screen,source:im?.src,rect:[b.left,b.top,b.right,b.bottom],fit:im&&getComputedStyle(im).objectFit,nat:[im?.naturalWidth,im?.naturalHeight]};
 }));
 assert.equal(await p.locator('canvas').count(),0);
 assert.deepEqual(data.map(e=>e.key).sort(),keys.slice().sort());
 const v=await p.evaluate(()=>[innerWidth,innerHeight]);
 for(const {key,source,rect,fit,nat} of data){
   assert.equal(crypto.createHash('sha256').update(Buffer.from(source.split(',')[1],'base64')).digest('hex'),hashes[key],key);
   assert.equal(fit,'contain');
   assert(rect[0]>-1&&rect[1]>-1&&rect[2]<=v[0]+1&&rect[3]<=v[1]+1,JSON.stringify(rect));
   assert(Math.abs((rect[2]-rect[0])/(rect[3]-rect[1])-nat[0]/nat[1])<.03,key);
   for(const b of data)if(key!==b.key){
     const x=Math.min(b.rect[2],rect[2])-Math.max(b.rect[0],rect[0]);
     const y=Math.min(b.rect[3],rect[3])-Math.max(b.rect[1],rect[1]);
     assert(x<.25||y<.25,'overlap '+key+' '+b.key);
   }
 }
 if(expectedCols){
   const rect=k=>data.find(d=>d.key===k).rect;
   const centers=keys.map(k=>[(rect(k)[0]+rect(k)[2])/2,(rect(k)[1]+rect(k)[3])/2]);
   for(let i=1;i<centers.length;i++){
     if(i%expectedCols===0)assert(centers[i][1]>centers[i-1][1]+10,JSON.stringify(centers));
     else assert(centers[i][0]>centers[i-1][0]+10&&Math.abs(centers[i][1]-centers[i-1][1])<1,JSON.stringify(centers));
   }
 }
 return data;
}
const show=async p=>{
 for(let attempt=0;attempt<3;attempt++){
    if(await p.evaluate(()=>!document.body.classList.contains('quiet'))){
      await p.waitForSelector('#choose',{state:'visible'});return;
    }
    await p.tap('#screen');
    await p.waitForTimeout(330);
 }
 throw Error('Unable to show controls '+await p.evaluate(()=>document.body.className));
};
async function open(p){await show(p);await p.tap('#choose');await p.waitForSelector('#sheet',{state:'visible'})}
async function close(p){await p.tap('#done');await p.waitForSelector('#sheet',{state:'hidden'})}
(async()=>{
 const b=await chromium.launch({executablePath:process.env.CHROME_PATH||'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:true,
 args:['--disable-background-networking','--no-first-run','--disable-component-update','--disable-sync']});
 const errors=[];
 const p=await b.newPage({viewport:{width:1024,height:768},hasTouch:true,deviceScaleFactor:1});
 const q=await b.newPage({viewport:{width:393,height:852},isMobile:true,hasTouch:true,deviceScaleFactor:1});
 try{
  for(const page of [p,q]){
   page.setDefaultTimeout(9500);
   page.on('pageerror',e=>{errors.push(String(e));console.error(e)});
   page.on('request',r=>{if(!r.url().startsWith(url)&&!r.url().startsWith('data:'))errors.push('external request')});
  }
  await Promise.all([p.goto(url),q.goto(url)]);
  await Promise.all([verify(p,pilot,2),verify(q,pilot,1)]);
  await q.tap('#fo');await verify(q,copilot,1);
  await verify(p,pilot,2);
  await Promise.all([p,q].map(async t=>{await t.tap('#screen');await t.waitForFunction(()=>!!document.fullscreenElement);await t.waitForSelector('#tools',{state:'hidden'})}));
  await shot(p,'tablet');await shot(q,'portrait');
  await q.setViewportSize({width:852,height:393});await q.waitForTimeout(200);
  await verify(q,copilot,2);await shot(q,'landscape');
  await open(p);await p.tap('[data-preset="main"]');await verify(p,main,3);
  await shot(p,'options');await close(p);await shot(p,'six');
  console.log('Two independent clients, both seats, fullscreen, rotation and six instruments match the original pixels');
  await open(p);await p.tap('button[data-key="cdu"]');await p.tap('button[data-key="cdufo"]');
  await verify(p,[...main,'cdu','cdufo']);
  await p.tap('#layout');await p.tap('[data-cols="4"]');
  await p.tap('#order [data-key="nd"] button:first-of-type');
  const custom=['nd','capt',...main.slice(2),'cdu','cdufo'];
  await verify(p,custom,4);await shot(p,'arrange');
  await p.tap('#flip');assert(await p.$eval('#screen',s=>s.classList.contains('flip')));await p.tap('#flip');
  await close(p);await p.reload();await verify(p,custom,4);
  await verify(q,copilot,2);
  console.log('Custom placement, four columns, reorder, flip and per-device saved layouts OK');
  await open(q);await q.tap('#all');await verify(q,Object.keys(hashes));
  await q.tap('#solo');await q.tap('button[data-key="ndfo"]');await verify(q,['ndfo'],1);
  assert(!await q.isVisible('#sheet'));await show(q);await q.tap('#capt');await verify(q,['nd'],1);
  await q.waitForTimeout(3400);assert(!await q.isVisible('#tools'));
  await verify(q,['nd'],1);
  console.log('All displays in one connection, individual selection and 3 s autohide OK');
  await q.setViewportSize({width:320,height:640});await q.waitForTimeout(150);
  await open(q);await shot(q,'small');
  for(const selector of ['#sheet','header','#pick','#groups','.preset']){
   const o=await q.$eval(selector,e=>({w:e.clientWidth,s:e.scrollWidth,r:e.getBoundingClientRect().right}));
   assert(o.s<=o.w+1&&o.r<=321,selector+JSON.stringify(o));
  }
  await q.tap('[data-preset="pilot"]');await close(q);await verify(q,pilot,1);
  await show(q);const bar=await q.locator('nav').boundingBox();assert(bar.x>=0&&bar.x+bar.width<=320,JSON.stringify(bar));
  await open(p);await p.tap('#reset');await close(p);await verify(p,pilot,2);
  setMode('delay');
  await Promise.all([p,q].map(t=>t.waitForSelector('#notice',{state:'visible'})));
  assert.equal(await p.locator('#screen img').count(),0);
  setMode('normal');await verify(p,pilot,2);await verify(q,pilot,1);
  setMode('other');await p.waitForFunction(()=>document.getElementById('state').textContent.includes('等待 737'));
  assert.equal(await p.locator('#screen img').count(),0);
  setMode('normal');await verify(p,pilot);
  setMode('off');await p.waitForFunction(()=>document.getElementById('state').textContent.includes('连接中断'));
  await q.waitForTimeout(500);
  setMode('on');await verify(p,pilot);await verify(q,pilot);
  console.log('320px screen, stale frame timeout, model change, restart and reconnect OK');
  assert.deepEqual(errors,[]);console.log('No external network or JavaScript errors.');
 }catch(err){
   await Promise.all([shot(p,'failed-a'),shot(q,'failed-b')]);throw err;
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
