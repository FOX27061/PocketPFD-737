/* This test operates ONLY the isolated host launched by tests/controls.py.
   Its disposable QR URL arrives on stdin and is never printed or saved. */
'use strict';
const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert/strict'),crypto=require('crypto');
const {url,pair,expected,out}=JSON.parse(fs.readFileSync(0,'utf8'));
const safe=s=>String(s).replace(/#k=[^\s"'<>]+/g,'').replace(/[a-f0-9]{32}/g,'…');
const shot=(p,n)=>p.screenshot({path:path.join(out,'v4-'+n+'.png')});
const wait=(p,what)=>p.waitForFunction(panel=>{
 const b=document.querySelector('#'+panel+'Panel .key');
 return b&&!b.disabled&&document.querySelector('#notice').hidden;
},what);
const nav=(p,where)=>p.tap('button[data-mode='+where+']:visible');
const key=(p,name)=>p.tap('button[data-action="'+name+'"]:visible');
async function digest(p,el,k,n){
 const inputs=await p.locator(el).evaluateAll(nodes=>nodes.map(node=>node.src.split(',')[1]));
 assert(inputs.length===n,el);
 for(const im of inputs)assert(crypto.createHash('sha256').update(Buffer.from(im,'base64')).digest('hex')===expected[k],k+' PNG');
}
async function bounds(p,mode,w,h){
 const defects=await p.evaluate(mode=>{
  const issues=[];
  const tests=[...document.querySelectorAll('#panelBar button,#'+mode+'Panel button, #'+mode+'Panel .digits, #'+mode+'Panel .glass')];
  for(const e of tests){
    const r=e.getBoundingClientRect(),el=e.dataset.action||e.id||e.className;
    if(!r.width)continue;
    if(r.left<-.5||r.top<-.5||r.right>innerWidth+.5||r.bottom>innerHeight+.5)issues.push(['out',el,r.toJSON()]);
    if(e.tagName==='BUTTON'){
     if(r.width<22||r.height<20)issues.push(['tiny',el,r.width,r.height]);
     if(e.scrollWidth>r.width+2||e.scrollHeight>r.height+2)issues.push(['overflow',el,r.width,r.height,e.scrollWidth,e.scrollHeight]);
     if(document.elementFromPoint(r.left+r.width*.5,r.top+r.height*.5)?.closest('button')!==e)issues.push(['covered',el]);
    }
    if(e.className==='digits'){
     const f=e.parentElement.getBoundingClientRect();
     if(f.width+1<r.width||f.height+1<r.height)issues.push(['clipped',el,r.width,r.height,f.width,f.height]);
    }
  }
  return issues;
 },mode);
 if(defects.length)console.log(mode,w,h,JSON.stringify(defects.slice(0,5)));
 return defects.length;
}
(async()=>{
 const b=await chromium.launch({executablePath:process.env.CHROME_PATH||'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
  headless:true,args:['--disable-background-networking','--no-first-run','--disable-component-update','--disable-sync']});
 let defects=0;
 const errors=[],sent=[],replies=[];
 const create=async()=>{
  const p=await b.newPage({viewport:{width:393,height:852},hasTouch:true,isMobile:true,deviceScaleFactor:1});
  p.setDefaultTimeout(7000);
  p.on('pageerror',e=>errors.push(safe(e)));
  p.on('request',r=>{
   if(![url,pair.split('#')[0],'data:'].some(u=>r.url().startsWith(u)))errors.push('external request');
   if(r.url().endsWith('/press'))sent.push(r.headers()['x-pocket-action']);
   if(r.url().includes('#k='))errors.push('fragment sent to server');
  });
  p.on('response',r=>{if(r.url().endsWith('/press'))replies.push(r.status())});
  return p;
 };
 const p=await create(),q=await create();
 try{
  const lan=pair.split('#')[0];
  await p.goto(pair);
  await p.waitForSelector('#screen img');
  assert(p.url()===lan&&await p.evaluate(()=>!Object.values(localStorage).some(v=>/^[a-f0-9]{32}$/.test(v))));
  await shot(p,'toolbar');
  await nav(p,'fmc');await wait(p,'fmc');await digest(p,'#cduImage img','cdu',1);
  assert.equal(await p.locator('#fmcPanel button').count(),69);
  await key(p,'menu');await key(p,'1L');await key(p,'A');await key(p,'1');await key(p,'clr');
  await p.waitForFunction(()=>true);
  await p.waitForTimeout(350);
  assert.deepEqual(sent,['f1_menu','f1_1L','f1_A','f1_1','f1_clr']);
  await p.tap('#rightCDU');await wait(p,'fmc');await digest(p,'#cduImage img','cdufo',1);
  await key(p,'exec');await key(p,'6R');await p.waitForTimeout(240);
  assert.deepEqual(sent.slice(-2),['f2_exec','f2_6R']);
  await p.tap('#leftCDU');await wait(p,'fmc');
  await p.tap('#deckFs');await p.waitForFunction(()=>!!document.fullscreenElement);
  const cases=[[393,852],[852,393],[1024,768],[768,1024],[320,568],[568,320],[360,640],[1366,768],[1280,800],[820,1180],[412,690],[667,375],[768,768]];
  for(const mode of ['fmc','mcp']){
   if(mode==='mcp'){
    await nav(p,mode);await wait(p,mode);await digest(p,'.digits img','mcp',6);
    assert.equal(await p.locator('#mcpPanel button').count(),35);
   }
   for(const [width,height] of cases){
    await p.setViewportSize({width,height});
    await p.waitForTimeout(65);
    if(width!==360)await shot(p,mode+'-'+width);
    defects+=await bounds(p,mode,width,height);
   }
  }
  await p.setViewportSize({width:1024,height:768});
  await p.waitForTimeout(180);
  const pos=await p.locator('[data-action="heading_up"]').boundingBox();
  const count=sent.length;
  await key(p,'heading_up');await p.waitForTimeout(180);
  assert(sent.length===count+1&&sent.at(-1)==='m_heading_up');
  await p.mouse.move(pos.x+pos.width/2,pos.y+pos.height/2);
  await p.mouse.down();await p.waitForTimeout(1160);await p.mouse.up();
  await p.waitForTimeout(80);
  const after=sent.length;
  assert(after>=count+6&&after<count+20);
  await p.waitForTimeout(390);
  assert.equal(sent.length,after,'a detent fired after release');
  await key(p,'heading_dn');await key(p,'lnav_press');await key(p,'bank_angle_dn');await p.waitForTimeout(340);
  assert.deepEqual(sent.slice(-3),['m_heading_dn','m_lnav_press','m_bank_angle_dn']);
  assert(sent.length===replies.length&&replies.every(v=>v===204),JSON.stringify(replies));
  await nav(p,'view');await p.waitForSelector('#screen img');
  assert.deepEqual(await p.locator('.tile').evaluateAll(nodes=>nodes.map(e=>e.dataset.screen)),['capt','nd']);
  await p.reload();await p.waitForSelector('#screen img');await nav(p,'mcp');await wait(p,'mcp');
  await q.goto(lan);await q.waitForSelector('#screen img');await nav(q,'fmc');await q.waitForSelector('#cduImage img');
  assert.equal(await q.locator('#fmcPanel .key:not(:disabled)').count(),0);
  await shot(q,'readonly');
  await nav(q,'mcp');await q.waitForSelector('.digits img');
  assert.equal(await q.locator('#mcpPanel .key:not(:disabled)').count(),0);
  await q.goto(url);await q.waitForSelector('#screen img');
  await nav(q,'mcp');await wait(q,'mcp');await key(q,'airspeed_up');await q.waitForTimeout(160);
  assert.equal(sent.at(-1),'m_airspeed_up');
  console.log('Remote browser, QR pairing vs read-only link, reload, both CDUs, six original MCP windows, tap, repeat, release and layout return OK');
  assert.deepEqual(errors,[]);assert.equal(defects,0,'remote layout defects');
  console.log('Remote layout passed all',cases.length,'mobile and tablet sizes');
 }catch(err){
  await shot(p,'failed');throw err;
 }finally{await b.close()}
})().catch(err=>{console.error(safe(err.stack));process.exitCode=1});
