(function(){
'use strict';
const $=id=>document.getElementById(id), root=document.documentElement, body=document.body;
const stage=$('screen'),tools=$('tools'),sheet=$('sheet'),pick=$('pick'),order=$('order');
const definitions=/*DISPLAYS*/;
const catalog=/*CONTROLS*/;
let mode='view',rightCDU=false;
const list=definitions.map(d=>d[0]);
const meta=Object.create(null);
for(const [key,label,category,width,height] of definitions)meta[key]={label,category,ratio:width/height};
const pair=[['capt','fo'],['nd','ndfo'],['cdu','cdufo'],['clock','clockfo']];
const storage='ppfd3.layout';
const read=(key,other)=>{try{return localStorage.getItem(key)||other}catch(e){return other}};
const fromURL=new URLSearchParams(location.search);
const valid=a=>Array.isArray(a)?[...new Set(a.filter(k=>typeof k==='string'&&list.includes(k)))]:[];
let saved={};
try{saved=JSON.parse(read(storage,'{}'))||{}}catch(e){}
let side=saved.side==='fo'||(!saved.side&&read('ppfd2.seat','')==='fo')?'fo':'capt';
let active=valid((fromURL.get('show')||'').split(','));
if(!active.length)active=valid(saved.active);
if(!active.length)active=side==='fo'?['ndfo','fo']:['capt','nd'];
let columns=Number(fromURL.get('cols')||saved.columns||0);
if(!Number.isInteger(columns)||columns<0||columns>6)columns=0;
let flipped=saved.flipped===true;
const ios=/iP(hone|ad|od)/.test(navigator.userAgent)||(navigator.platform==='MacIntel'&&navigator.maxTouchPoints>1);
const standalone=()=>navigator.standalone===true||matchMedia('(display-mode: standalone)').matches;
const full=()=>!!(document.fullscreenElement||document.webkitFullscreenElement);
const hint=ios?'在 Safari 中点“分享”再添加到主屏幕，可隐藏地址栏。':'轻触全屏 · 选屏组合仪表，扫码操控 EFB / FMC / MCP';
let timer,attempted=false,everLive=false,single=false,lease=null;
let held=false,epoch=0,source=null,lastSignal=0,liveAt=0,shown=false,subscription='';
const images=new Map(),buttons=new Map();
const press=(el,b)=>el.setAttribute('aria-pressed',b?'true':'false');
const eq=(a,b)=>a.length===b.length&&a.every((k,i)=>k===b[i]);
const make=(tag,txt)=>{const x=document.createElement(tag);if(txt!==undefined)x.textContent=txt;return x};
/*DECK*/
function remember(){try{localStorage.setItem(storage,JSON.stringify({active,columns,side,flipped}))}catch(e){}}
function preset(name){
  return {pilot:['capt','nd'],copilot:['ndfo','fo'],main:['capt','nd','upper','fo','ndfo','lower'],
          pfd:[side],nav:[side==='fo'?'ndfo':'nd'],center:['upper','lower'],
          tablet:['efb'],pfdefb:[side,'efb'],cdus:['cdu','cdufo']}[name];
}
function updateSide(){
  const a=pair.some(p=>active.includes(p[0])),b=pair.some(p=>active.includes(p[1]));
  if(a!==b)side=a?'capt':'fo';
  press($('capt'),a&&!b);press($('fo'),b&&!a);
  $('capt').disabled=$('fo').disabled=!(a||b)||pair.every(([l,r])=>active.includes(l)===active.includes(r));
}
function switchSide(next){
  const n=next==='fo'?1:0;
  if(eq(active,preset('pilot'))||eq(active,preset('copilot')))select(preset(n?'copilot':'pilot'));
  else select(active.map(k=>{const p=pair.find(x=>x.includes(k));return p&&!p.every(id=>active.includes(id))?p[n]:k}));
  show('');
}
function closeSheet(){
  sheet.hidden=true;$('choose').setAttribute('aria-expanded','false');
}
function hide(){
  clearTimeout(timer);closeSheet();body.classList.add('quiet');tools.setAttribute('aria-hidden','true');
  if(tools.contains(document.activeElement)||sheet.contains(document.activeElement))document.activeElement.blur();
}
function show(text,delay=3000){
  if(mode!=='view'){if(text)message(text,delay);return}
  if(!sheet.hidden)return;
  clearTimeout(timer);body.classList.remove('quiet');tools.removeAttribute('aria-hidden');
  $('hint').textContent=text||'';$('hint').hidden=!text;timer=setTimeout(hide,delay);
}
function editing(){
  if(sheet.hidden)return;
  clearTimeout(timer);timer=setTimeout(hide,12000);
}
function showSheet(){
  hide();sheet.hidden=false;single=false;$('choose').setAttribute('aria-expanded','true');
  tab(false);update();pick.scrollTop=0;editing();
}
function tab(layout){
  pick.hidden=layout;$('arrange').hidden=!layout;
  press($('sources'),!layout);press($('layout'),layout);
  if(layout)arrange();editing();
}
function update(){
  displayTablet();updateSide();
  $('count').textContent=String(active.length);
  $('total').textContent='已选 '+active.length+' / '+list.length;
  $('fs').textContent=full()?'退出':'全屏';$('fs').hidden=standalone()&&!full();
  stage.classList.toggle('flip',flipped);press($('flip'),flipped);
  press($('multiple'),!single);press($('solo'),single);
  for(const [key,b] of buttons){
    const n=active.indexOf(key);
    press(b,n!==-1);b.firstChild.textContent=n<0?'':String(n+1);
  }
  document.querySelectorAll('[data-preset]').forEach(b=>press(b,eq(active,preset(b.dataset.preset))));
  if(!$('arrange').hidden)arrange();
}
/* Maximize the common size. Each tile and each row is centered. Wide radio
   readouts consume less vertical space than the square flight instruments.
   No clipping, stretching or changes to individual instrument pixels. */
function fit(){
  if(mode!=='view'){fitDeck();return}
  const width=stage.clientWidth,height=stage.clientHeight;
  if(!width||!height)return;
  let best=null;
  const gap=.022;
  const sizes=active.map(k=>{
    const r=meta[k].ratio;
    return {k,w:Math.min(1.55,r),h:Math.min(1,1.55/r)};
  });
  for(let c=1;c<=active.length;c++){
    if(columns&&c!==Math.min(active.length,columns))continue;
    const rows=[];let wide=0,high=0;
    for(let i=0;i<sizes.length;i+=c){
      const cells=sizes.slice(i,i+c),w=cells.reduce((v,z)=>v+z.w,0)+(cells.length-1)*gap,h=Math.max(...cells.map(z=>z.h));
      rows.push({cells,w,h});wide=Math.max(wide,w);high+=h;
    }
    high+=(rows.length-1)*gap;
    const scale=Math.min(width/wide,height/high);
    if(!best||scale>best.scale+.01)best={rows,high,scale};
  }
  if(!best)return;
  const scale=best.scale;
  let y=(height-best.high*scale)*.5;
  for(const row of best.rows){
    let x=(width-row.w*scale)*.5;
    for(const size of row.cells){
      const t=images.get(size.k);
      if(t)Object.assign(t.box.style,{left:x+'px',top:y+(row.h-size.h)*scale*.5+'px',width:size.w*scale+'px',height:size.h*scale+'px'});
      x+=(size.w+gap)*scale;
    }
    y+=(row.h+gap)*scale;
  }
  if(tabletOn())displayTablet();
}
function arrange(){
  const grid=$('cols');grid.textContent='';
  const max=Math.min(6,active.length);
  for(let i=0;i<=max;i++){
    const b=make('button',i?String(i):'自动');press(b,columns===i);
    b.dataset.cols=String(i);b.onclick=()=>{columns=i;remember();arrange();fit();editing()};
    grid.appendChild(b);
  }
  order.textContent='';
  active.forEach((k,i)=>{
    const li=make('li');li.dataset.key=k;li.append(make('i',String(i+1)),make('span',meta[k].label));
    for(const [delta,title,shape,locked] of [[-1,'上移','M6 13l6-6 6 6',i===0],[1,'下移','M6 9l6 6 6-6',i===active.length-1],[0,'移除','M6 6l12 12M18 6L6 18',active.length===1]]){
      const b=make('button');b.setAttribute('aria-label',title+meta[k].label);b.disabled=locked;
      b.innerHTML='<svg viewBox="0 0 24 24" aria-hidden="true"><path d="'+shape+'"/></svg>';
      b.onclick=()=>{
        const next=active.slice();next.splice(i,1);
        if(delta)next.splice(i+delta,0,k);
        select(next);editing();
      };
      li.appendChild(b);
    }
    order.appendChild(li);
  });
}
function fill(){
  const groups=['六块主屏','辅助显示','通信与导航','其他读数'];
  const visual=['capt','nd','upper','fo','ndfo','lower',...list.slice(6)];
  groups.forEach((label,n)=>{
    const grid=make('div');grid.className='grid';
    for(const key of visual.filter(k=>meta[k].category===n)){
      const b=make('button');b.append(make('i',''),make('span',meta[key].label));
      b.dataset.key=key;b.setAttribute('aria-label',meta[key].label);b.firstChild.setAttribute('aria-hidden','true');
      b.onclick=()=>{
        if(single){select([key]);hide();return}
        if(active.includes(key)){
          if(active.length===1){$('total').textContent='请至少保留一块';return}
          select(active.filter(k=>k!==key));
        }else select(active.concat(key));
        editing();
      };
      buttons.set(key,b);grid.appendChild(b);
    }
    $('groups').append(make('h2',label),grid);
  });
}
function select(keys,resetCols=false){
  const next=valid(keys);if(!next.length)return;
  if(resetCols||columns>next.length)columns=0;
  active=next;update();remember();fit();
  if(mode==='view')subscribeTo(active);
}
function subscribeTo(keys,force=false){
  const signature=keys.slice().sort().join(',');
  if(force||signature!==subscription){
    subscription=signature;
    clear();
    for(const [key,d] of images)if(!keys.includes(key)){d.box.remove();images.delete(key)}
    for(const key of keys)if(!images.has(key)){
      const box=make('div');box.className='tile';box.dataset.screen=key;stage.appendChild(box);
      if(key==='efb')installTablet(box);
      images.set(key,{key,box,busy:false,pending:''});
    }
    fit();notify('正在连接仪表','等待机模显示屏');reconnect();
  }
}
async function stayAwake(){
  if(!navigator.wakeLock||lease||document.hidden)return;
  try{
    const hold=await navigator.wakeLock.request('screen');lease=hold;
    hold.addEventListener('release',()=>{if(lease===hold)lease=null});
  }catch(e){}
}
async function fullscreen(exit){
  attempted=true;stayAwake();
  if(standalone()&&!full()){hide();return}
  try{
    if(full()&&exit){
      const leave=document.exitFullscreen||document.webkitExitFullscreen;
      if(leave)await leave.call(document);
    }else if(!full()){
      const enter=root.requestFullscreen||root.webkitRequestFullscreen;
      if(!enter)throw Error();
      await enter.call(root);hide();
    }
  }catch(e){show(ios?hint:'浏览器限制了全屏。请从浏览器菜单进入全屏，或添加到主屏幕打开。',5400)}
  update();fit();
}
function clear(){
  epoch++;shown=false;held=false;$('frozen').hidden=true;
  tabletReset();
  resetDeck();
  for(const d of images.values()){
    d.pending='';d.busy=false;d.box.textContent='';
  }
}
function notify(title,detail){
  clear();
  if($('state').textContent!==title)$('state').textContent=title;
  if($('detail').textContent!==detail)$('detail').textContent=detail;
  $('notice').hidden=false;
}
function decode(d,data){
  if(d.busy){d.pending=data;return}
  const token=epoch,img=new Image();d.busy=true;
  img.alt=meta[d.key].label+' 原画';img.draggable=false;
  img.onload=()=>{
    if(token!==epoch)return;
    d.busy=false;
    if(!held)liveAt=performance.now();
    const wasEmpty=!d.box.firstChild;
    if(wasEmpty)d.box.appendChild(img);else d.box.replaceChild(img,d.box.firstChild);
    if(mode!=='view')paintDeck(img);
    const r=img.naturalWidth/img.naturalHeight;
    if(Math.abs(meta[d.key].ratio-r)>.00001){meta[d.key].ratio=r;fit()}
    if(!shown&&Array.from(images.values()).every(d=>!!d.box.firstChild)){
      shown=true;$('notice').hidden=true;
      updateDeck();
      if(mode==='view'&&!everLive){everLive=true;if(!attempted&&!full()&&!standalone())show(hint,3300)}
    }
    if(d.pending){const p=d.pending;d.pending='';decode(d,p)}
  };
  img.onerror=()=>{if(token===epoch){notify('图像接收中断','正在重新连接模拟器');reconnect()}};
  img.src='data:image/png;base64,'+data;
}
function stop(){
  if(source){source.close();source=null}
  clear();
}
function reconnect(){
  stop();if(document.hidden)return;
  lastSignal=performance.now();liveAt=0;
  if(!window.EventSource){notify('浏览器不支持实时画面','请用新版 Chrome、Edge 或 Safari 打开');return}
  const controlFeed=mode!=='view'||(tabletOn()&&!!token);
  allowed=false;displayTablet();
  const s=new EventSource('/feed?list='+subscription+(controlFeed?'&controls=1':''));source=s;
  if(controlFeed){
    s.onopen=()=>{if(source===s)checkAccess(s)};
    s.addEventListener('lamps',e=>{if(source===s)receiveLights(e.data)});
  }
  function resumeDisplay(){
    if(held){held=false;$('frozen').hidden=true;liveAt=performance.now();updateDeck()}
  }
  for(const [k,d] of images)s.addEventListener(k,e=>{
    if(source!==s)return;
    lastSignal=performance.now();
    if(e.data.length>0&&e.data.length<9100000){resumeDisplay();decode(d,e.data)}
  });
  s.addEventListener('pulse',()=>{
    if(source!==s)return;
    lastSignal=performance.now();
    resumeDisplay();
    if(shown)liveAt=lastSignal;
    else if(!Array.from(images.values()).some(d=>d.busy))reconnect();
  });
  s.addEventListener('reset',()=>{
    if(source!==s)return;
    lastSignal=performance.now();notify('正在切换机模','等待新的仪表画面');
  });
  s.addEventListener('held',e=>{
    if(source!==s)return;
    lastSignal=performance.now();
    if(!shown){
      notify('机外视角没有仪表画面',e.data==='0'?'请在插件菜单中开启 Live outside':'请在插件菜单选择 Live view: Chase，或切回驾驶舱');return
    }
    if(!held){
      held=true;liveAt=0;discardInputs();updateDeck();$('frozen').hidden=false;
    }
  });
  s.addEventListener('wait',e=>{
    if(source!==s)return;
    lastSignal=performance.now();
    const n=Number(e.data);
    if(n===0)notify('等待 737 机模','请加载 Zibo 737 或 LevelUp 737 并进入驾驶舱');
    else if(n===4||n===5)notify('暂时无法读取面板','请在电脑的 PocketPFD 菜单中选择 Refresh cockpit capture');
    else notify('等待仪表画面','请保持模拟器运行，确认机模已加载完成');
  });
  s.onerror=()=>{
    if(source!==s)return;
    notify('连接中断','请检查模拟器、无线网络或 USB 连接，页面会自动重连');
  };
}
$('choose').onclick=showSheet;$('done').onclick=hide;
$('sources').onclick=()=>tab(false);$('layout').onclick=()=>tab(true);
$('solo').onclick=()=>{single=true;update();editing()};
$('multiple').onclick=()=>{single=false;update();editing()};
$('capt').onclick=()=>switchSide('capt');$('fo').onclick=()=>switchSide('fo');
$('flip').onclick=()=>{flipped=!flipped;update();remember();editing()};
$('fs').onclick=()=>fullscreen(true);$('hide').onclick=hide;
$('all').onclick=()=>{single=false;select(preset('main').concat(list.slice(6)),true);editing()};
$('reset').onclick=()=>{flipped=false;single=false;select(preset('pilot'),true);editing()};
for(const b of document.querySelectorAll('[data-preset]'))b.onclick=()=>{
  single=false;select(preset(b.dataset.preset),true);editing();
};
for(const ev of ['click','scroll','pointerdown','touchmove','keydown','wheel'])sheet.addEventListener(ev,editing,{capture:true,passive:true});
body.addEventListener('click',e=>{
  if(mode!=='view'){
    if(!e.target.closest('button')&&!attempted&&!standalone()&&!full())fullscreen(false);
    return;
  }
  if(e.composedPath().includes(tools)||e.composedPath().includes(sheet))return;
  if(!sheet.hidden){hide();return}
  if(!attempted&&!standalone()&&!full()){fullscreen(false);return}
  stayAwake();
  if(body.classList.contains('quiet'))show('');else hide();
});
document.addEventListener('keydown',e=>{
  if(e.key==='Escape')hide();
  else if(e.key==='Tab'&&mode==='view')show('');
  else if(mode==='view'&&!e.repeat&&e.key.toLowerCase()==='f')fullscreen(true);
});
for(const ev of ['fullscreenchange','webkitfullscreenchange'])document.addEventListener(ev,()=>{update();fit();if(full())hide();else show('')});
window.addEventListener('resize',fit);
if(window.ResizeObserver)new ResizeObserver(fit).observe(stage);
document.addEventListener('visibilitychange',()=>{
  if(document.hidden){stop();notify('等待恢复连接','')}
  else{reconnect();stayAwake()}
});
window.addEventListener('pagehide',stop);
window.addEventListener('pageshow',()=>{if(!source&&!document.hidden)reconnect()});
window.addEventListener('online',()=>{if(!shown)reconnect()});
setInterval(()=>{
  if(document.hidden||!source)return;
  const now=performance.now();
  if(shown&&!held&&now-liveAt>2700)notify('画面中断','正在等待新的仪表画面');
  if(now-lastSignal>5500){notify('等待模拟器连接','请检查 Wi-Fi 或 USB 连接');reconnect()}
},450);
setupDeck();fill();select(active);show('',3000);stayAwake();
})();
