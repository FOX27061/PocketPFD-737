/* The image is untouched. Pointer positions are mapped to its visible
   content rect only, including an optional vertical inversion. */
let tabletGesture=null,tabletBusy=0,tabletHoldTime=0,tabletDebounce=0;
const tabletOn=()=>mode==='view'&&active.includes('efb');
const tabKeys=new Map(['power',...catalog.touch.map(d=>d[0]),...catalog.avi.map(n=>'avi_'+n)].map(name=>{
  const b=make('button');b.dataset.panel='view';b.dataset.action=name;
  return [name,b];
}));
const aviActive=()=>tabletOn()&&catalog.avi.some(n=>lights?.map[indexByKey.get('e_avi_'+n)]==='1');
for(const [name,cap,hint] of [
  ['zoom_out','−','缩小'],['pan_left','←','向左平移'],['pan_up','↑','向上平移'],
  ['recentre','CTR','重新居中'],['pan_down','↓','向下平移'],['pan_right','→','向右平移'],['zoom_in','+','放大']
]){
  const b=tabKeys.get('avi_'+name);
  b.textContent=cap;b.title=hint;b.setAttribute('aria-label',hint);
  b.onclick=e=>{e.stopPropagation();tapKey('avi_'+name);show('',4000)};
  $('aviKeys').append(b);
}
function displayTablet(){
  const state=$('tabletState'),power=$('tabletStart'),visible=tabletOn();
  state.hidden=!visible;
  const linked=visible&&allowed&&shown&&!!lights?.page&&!held;
  const app=linked&&aviActive();$('aviKeys').hidden=!app;
  if(app)for(const n of catalog.avi){const b=tabKeys.get('avi_'+n);b.disabled=!ready(b)}
  state.classList.toggle('paired',linked);
  state.textContent=app?'AviTab · 滑动平移，长按调出缩放和居中':linked?'EFB 可控 · 点原画操作，长按唤出工具栏':
    !token||!allowed?'EFB 只读 · 请扫描模拟器内的配对码':'EFB · 等待机模';
  const box=images.get('efb')?.box;
  power.hidden=!(linked&&lights.power===0&&ready(tabKeys.get('power'))&&box);
  if(!power.hidden){
    const rect=box.getBoundingClientRect();
    power.style.left=rect.left+rect.width/2+'px';
    power.style.top=rect.top+rect.height/2+'px';
    power.style.maxWidth=Math.max(42,rect.width-6)+'px';
  }
}
function tabletReset(){
  clearTimeout(tabletHoldTime);tabletGesture=null;tabletDebounce=0;tabletBusy=0;
  $('tabletStart').hidden=true;
}
function tapKey(name,x,y){
  if(!tabletOn()||!sheet.hidden)return;
  if(!allowed){
    show(pairHelp,4600);
    if(token&&source)checkAccess(source);
    return;
  }
  if(!lights?.page||held||!shown){show('EFB 信号中断，已暂停输入');return}
  const b=tabKeys.get(name);
  if(!b||!ready(b)){show('当前页面没有启用这个按键',2000);return}
  if(tabletBusy||performance.now()<tabletDebounce)return;
  tabletBusy=lights.page;tabletDebounce=performance.now()+120;
  if(Number.isFinite(x)){
    const ring=$('touchPoint');ring.style.left=x+'px';ring.style.top=y+'px';
    ring.hidden=false;
    clearTimeout(ring.out);ring.out=setTimeout(()=>{ring.hidden=true},150);
  }
  hide();stayAwake();activate(b);
}
function touchPoint(box,x,y){
  const im=box.firstElementChild;if(!im||!im.naturalWidth||!im.naturalHeight||!lights)return;
  const r=box.getBoundingClientRect();
  const scale=Math.min(r.width/im.naturalWidth,r.height/im.naturalHeight);
  if(!(scale>0))return;
  const width=im.naturalWidth*scale,height=im.naturalHeight*scale;
  const a=(x-r.left-(r.width-width)/2)/width;
  const b=(y-r.top-(r.height-height)/2)/height;
  if(a<0||a>1||b<0||b>1)return;
  const lu=lights.family===2;
  const px=a*(lu?880:894),py=(flipped?1-b:b)*(lu?600:590);
  for(const item of catalog.touch){
    const [l,t,right,bottom]=item[lu?2:1];
    if(px>=l&&px<right&&py>=t&&py<bottom&&ready(tabKeys.get(item[0])))return item[0];
  }
}
function tabletHint(){
  return aviActive()?'AviTab · 滑动平移，使用 − / + 缩放，CTR 居中':'点按 EFB 原画 · 左右滑动翻页';
}
function installTablet(box){
  box.setAttribute('aria-label','EFB 原画触控，长按显示工具栏');
  box.oncontextmenu=e=>e.preventDefault();
  box.addEventListener('pointerdown',e=>{
    if(e.button!==0||!e.isPrimary||!sheet.hidden||!tabletOn())return;
    const g=tabletGesture={x:e.clientX,y:e.clientY,id:e.pointerId,page:lights?.page,epoch};
    try{box.setPointerCapture(e.pointerId)}catch(err){}
    clearTimeout(tabletHoldTime);
    tabletHoldTime=setTimeout(()=>{
      if(tabletGesture===g){g.stop=true;show(allowed?tabletHint():pairHelp,4400)}
    },530);
  });
  box.addEventListener('pointermove',e=>{
    const g=tabletGesture;
    if(g&&e.pointerId===g.id&&Math.hypot(g.x-e.clientX,g.y-e.clientY)>10)clearTimeout(tabletHoldTime);
  });
  box.addEventListener('pointercancel',()=>{clearTimeout(tabletHoldTime);tabletGesture=null});
  box.addEventListener('pointerup',e=>{
    const g=tabletGesture;if(!g||g.id!==e.pointerId)return;
    clearTimeout(tabletHoldTime);tabletGesture=null;
    if(g.stop||!sheet.hidden||!tabletOn()||g.epoch!==epoch||g.page!==lights?.page)return;
    if(!allowed){tapKey('home');return}
    const dx=e.clientX-g.x,dy=e.clientY-g.y;
    if(aviActive()&&Math.max(Math.abs(dx),Math.abs(dy))>Math.max(26,Math.min(box.clientWidth,box.clientHeight)*.08)){
      if(touchPoint(box,g.x,g.y))return;
      const dir=Math.abs(dx)>Math.abs(dy)?(dx<0?'right':'left'):((flipped?-dy:dy)<0?'down':'up');
      tapKey('avi_pan_'+dir,e.clientX,e.clientY);return;
    }
    if(Math.abs(dx)>Math.max(42,box.clientWidth*.095)&&Math.abs(dx)>Math.abs(dy)*2){
      tapKey(dx<0?'right':'left',e.clientX,e.clientY);return;
    }
    if(Math.hypot(dx,dy)>14)return;
    const name=touchPoint(box,g.x,g.y);
    if(name&&name===touchPoint(box,e.clientX,e.clientY))tapKey(name,e.clientX,e.clientY);
    else if(!body.classList.contains('quiet'))hide();
    else show(tabletHint(),aviActive()?4400:2600);
  });
  box.onclick=e=>{
    e.stopPropagation();
    if(!sheet.hidden){hide();return}
    if(!window.PointerEvent){
      const name=touchPoint(box,e.clientX,e.clientY);
      if(name||!allowed)tapKey(name||'home',e.clientX,e.clientY);else show('');
    }
  };
}
$('tabletStart').onclick=e=>{e.stopPropagation();tapKey('power')};
$('tabletState').onclick=()=>{
  if(allowed)show(aviActive()?tabletHint():'EFB 原画触控 · 长按原画调出工具栏，左右滑动翻页',3500);
  else{show(pairHelp,4500);if(source)checkAccess(source)}
};
