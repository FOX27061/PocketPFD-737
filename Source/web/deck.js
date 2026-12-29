/* The native CDU/MCP images come from the same subscription as the
   instruments. Only the surrounding physical keys and indicators are UI. */
const deck=$('deck'),surface=$('surface'),fmc=$('fmcPanel'),mcp=$('mcpPanel');
const tags=Array.from(document.querySelectorAll('button[data-mode]'));
const mcpWindows=[],keys=[],indexByKey=new Map(catalog.ids.map((id,i)=>[id,i]));
const valueKey='ppfd4.pair';
const localHost=location.hostname==='127.0.0.1'||location.hostname==='localhost';
let token='',allowed=false,lights=null,authSerial=0,toastTimer;
let hold=null,queue=[],sending=false,request=null,inputEpoch=0;
try{token=sessionStorage.getItem(valueKey)||''}catch(e){}
const fromQR=location.hash.match(/^#k=([0-9a-f]{32})$/);
if(fromQR){
  token=fromQR[1];
  try{history.replaceState(null,'',location.pathname+location.search)}catch(e){location.hash=''}
  try{sessionStorage.setItem(valueKey,token)}catch(e){}
}
if(localHost)token='local';
function message(text,delay=2800){
  if(mode==='view'&&text){show(text,delay);return}
  clearTimeout(toastTimer);
  $('toast').textContent=text;
  $('toast').hidden=!text;
  if(text)toastTimer=setTimeout(()=>{$('toast').hidden=true},delay);
}
const pairHelp='仅查看。请在电脑的 Plugins → PocketPFD 737 里选择 Wi-Fi 或 USB 连接，重新扫码配对。';
function checkAccess(s){
  const serial=++authSerial;
  allowed=false;updateDeck();
  if(!token){message(pairHelp,4800);return}
  fetch('/unlock',{method:'POST',mode:'same-origin',credentials:'omit',cache:'no-store',redirect:'error',
    headers:{'X-Pocket-Key':token}}).then(r=>{
    if(source!==s||serial!==authSerial)return;
    allowed=r.status===204;
    if(allowed)message('');
    else message(pairHelp,4800);
    updateDeck();
  }).catch(()=>{
    if(source===s&&serial===authSerial){allowed=false;updateDeck();message('配对状态未知，轻触右上角重试')}
  });
}
function receiveLights(data){
  try{
    const v=JSON.parse(data);
    if(!v.epoch||!Number.isInteger(v.epoch)||typeof v.map!=='string'||v.map.length!==catalog.ids.length)return;
    if(lights&&lights.epoch!==v.epoch)discardInputs();
    lights=v;updateDeck();
  }catch(e){}
}
function actionID(b){return (b.dataset.panel==='view'?'e_':b.dataset.panel==='fmc'?(rightCDU?'f2_':'f1_'):'m_')+b.dataset.action}
function ready(b){
  return !!(allowed&&shown&&!held&&lights&&b.dataset.panel===mode&&!document.hidden&&source&&
    source.readyState===1&&performance.now()-liveAt<1500&&lights.map[indexByKey.get(actionID(b))]==='1');
}
function light(name,el){
  const bit=catalog.lamps[name];
  el.classList.toggle('on',!!(lights&&(lights.lit&bit)));
  el.classList.toggle('unknown',!(lights&&(lights.known&bit)));
}
function updateDeck(){
  if(mode==='view'){displayTablet();return}
  const status=$('permission');
  status.classList.toggle('paired',allowed&&shown&&!held&&!!lights);
  status.lastElementChild.textContent=!allowed?'只读':shown&&lights&&!held?'可控':'等待';
  status.title=allowed?'已配对 · 仅在画面实时更新时允许操作':pairHelp;
  for(const b of keys)if(b.dataset.panel===mode){
    b.disabled=!ready(b);
    if(b.dataset.lamp)light(b.dataset.lamp,b);
    if(b.dataset.switch)syncLever(b);
    if(b.dataset.extra)light(b.dataset.extra,b.querySelector('i'));
  }
  if(mode==='fmc')light(rightCDU?'execR':'execL',$('execLamp'));
  else {
    const bank=lights?.bank;
    $('bankText').textContent=bank>=0&&bank<=4?'BANK\n'+[10,15,20,25,30][bank]+'°':'BANK';
  }
}
function endHold(){
  if(!hold)return;
  clearTimeout(hold.timer);hold.b.classList.remove('held');hold=null;
}
function discardInputs(){
  endHold();cancelLevers();tabletReset();inputEpoch++;queue=[];sending=false;
  if(request){request.abort();request=null}
}
function resetDeck(){
  discardInputs();lights=null;
  $('cduImage').textContent='';
  for(const w of mcpWindows)w.el.textContent='';
  updateDeck();
}
async function drain(){
  if(!queue.length||sending)return;
  const next=queue.shift();
  if(!ready(next.b)||next.epoch!==inputEpoch||performance.now()-next.when>560||(next.page&&lights.page!==next.page)){
    tabletBusy=0;cancelLevers();queue=[];endHold();message('输入已过期，请确认屏幕后重新按键');return;
  }
  sending=true;
  const serial=inputEpoch,controller=new AbortController();
  request=controller;
  const timeout=setTimeout(()=>controller.abort(),1400);
  try{
    const r=await fetch('/press',{method:'POST',mode:'same-origin',credentials:'omit',cache:'no-store',redirect:'error',
      headers:{'X-Pocket-Key':token,'X-Pocket-Epoch':String(lights.epoch),'X-Pocket-Action':next.id,...(next.page?{'X-Pocket-Page':String(next.page)}:{})},
      signal:controller.signal});
    if(serial!==inputEpoch)return;
    if(r.status===204)feedback(next.b);
    else{
      cancelLevers();queue=[];endHold();
      if(r.status===403){allowed=false;updateDeck();message(pairHelp,4500)}
      else if(r.status===404)message('当前机模未提供这个按键');
      else if(r.status===409)message('画面正在更新，请稍后再按');
      else if(r.status===429)message('输入过快，请稍候');
      else message('输入未确认，请核对机模画面');
    }
  }catch(e){
    if(serial===inputEpoch){cancelLevers();queue=[];endHold();message('没有收到确认，请先核对机模画面')}
  }finally{
    clearTimeout(timeout);
    if(serial===inputEpoch){if(next.page)tabletBusy=0;request=null;sending=false;drain()}
  }
}
function activate(b,repeat=false){
  if(!ready(b)){
    if(!allowed)message(pairHelp,4500);
    else message('机模画面或按键暂不可用');
    endHold();return;
  }
  if(repeat&&(sending||queue.length))return;
  if(queue.length>=8){message('输入过快，请核对机模画面');return}
  if(b.dataset.switch&&!moveLever(b))return;
  queue.push({id:actionID(b),epoch:inputEpoch,b,page:mode==='view'?lights.page:0,when:performance.now()});
  drain();
}
function repeating(b){
  b.classList.add('detent');
  b.addEventListener('pointerdown',e=>{
    if(!e.isPrimary||e.button!==0||b.disabled)return;
    e.preventDefault();endHold();
    const now=performance.now();
    const current=hold={b,id:e.pointerId};
    b.classList.add('held');
    try{b.setPointerCapture(e.pointerId)}catch(err){}
    activate(b);
    const again=()=>{
      if(hold!==current)return;
      const elapsed=performance.now()-now;
      if(elapsed>=15000||document.hidden||!ready(b)){endHold();return}
      activate(b,true);
      current.timer=setTimeout(again,elapsed>=1650?45:elapsed>=800?90:150);
    };
    current.timer=setTimeout(again,410);
  });
  b.addEventListener('pointermove',e=>{
    if(!hold||hold.b!==b||hold.id!==e.pointerId)return;
    const r=b.getBoundingClientRect();
    if(e.clientX<r.left-12||e.clientX>r.right+12||e.clientY<r.top-12||e.clientY>r.bottom+12)endHold();
  });
  b.oncontextmenu=e=>e.preventDefault();
  b.onclick=e=>{if(e.detail===0||!window.PointerEvent)activate(b)};
}
function buildKey(parent,which,name,text,options={}){
  const b=make('button');
  b.dataset.action=name;b.dataset.panel=which;b.className='key';
  b.setAttribute('aria-label',options.label||text.replace(/\n/g,' '));
  b.appendChild(make('span',text));b.disabled=true;
  if(options.lamp){
    b.dataset.lamp=name;b.classList.add('litKey');
  }
  if(options.extra){
    b.dataset.extra=options.extra;
    b.appendChild(make('i',options.extra==='atLight'?'ARM':'MA'));
  }
  if(options.repeat)repeating(b);else b.onclick=()=>activate(b);
  parent.appendChild(b);keys.push(b);
  return b;
}
function buildFMC(){
  const group=(id,entries)=>{
    for(const item of entries){
      const [name,txt]=Array.isArray(item)?item:[item,item];
      buildKey($(id),'fmc',name,txt);
    }
  };
  for(const side of ['L','R'])for(let n=1;n<=6;n++){
    const row=buildKey($(side==='L'?'lineLeft':'lineRight'),'fmc',n+side,'',{label:'LSK '+n+side});
    row.style.top=(17.55+(n-1)*14.12)+'%';
  }
  group('functions',[['init_ref','INIT\nREF'],['rte','RTE'],['clb','CLB'],['crz','CRZ'],['des','DES']]);
  const lamp=make('div');lamp.id='execLamp';lamp.setAttribute('aria-label','EXEC 指示灯');
  $('functions').append(lamp);
  group('functions',[['menu','MENU'],['legs','LEGS'],['dep_app','DEP\nARR'],['hold','HOLD'],['prog','PROG'],['exec','EXEC']]);
  group('pages',[['n1_lim','N1\nLIMIT'],['fix','FIX'],['prev_page','PREV\nPAGE'],['next_page','NEXT\nPAGE']]);
  group('numbers',[...'123456789',['period','.'],'0',['minus','+⁄−']]);
  group('letters',[...'ABCDEFGHIJKLMNOPQRSTUVWXYZ','SP',['del','DEL'],['slash','/'],['clr','CLR']]);
}
function buildMCP(){
  /* Source boxes in the model's 341x157 MCP tile. Scale a single unmodified
     PNG into six cropped windows without synthesizing numbers or symbols. */
  const dials=[
    ['course_pilot','COURSE L',0,0,113,51],['airspeed','IAS / MACH',115,0,226,51],
    ['heading','HEADING',0,53,113,51],['altitude','ALTITUDE',115,53,226,51],
    ['vertical_speed','VERT SPEED',0,106,226,51],['course_copilot','COURSE R',228,106,113,51]];
  for(const [name,text,x,y,w,h] of dials){
    const dial=make('div');dial.className='dial';dial.dataset.dial=name;
    const windowBox=make('div');windowBox.className='glass';
    const el=make('div');el.className='digits';el.style.aspectRatio=w+'/'+h;
    windowBox.append(el);mcpWindows.push({el,x,y,w,h,text});
    const pair=make('div');pair.className='step';
    for(const [d,s] of [['dn','−'],['up','+']])
      buildKey(pair,'mcp',name+'_'+d,s,{repeat:true,label:text+' '+s});
    dial.append(make('strong',text),windowBox,pair);$('dials').append(dial);
  }
  for(const [name,text,lamp,extra] of [
    ['flight_director_toggle','F/D L',true,'masterL'],['autothrottle_arm_toggle','A/T',true,'atLight'],
    ['change_over_press','C/O'],['spd_interv','SPD INTV'],['alt_interv','ALT INTV'],
    ['flight_director_fo_toggle','F/D R',true,'masterR']])
    buildKey($('switches'),'mcp',name,text,{lamp,extra});
  for(const [name,text] of [
    ['n1','N1'],['speed','SPEED'],['lvl_chg','LVL CHG'],['vnav','VNAV'],['lnav','LNAV'],
    ['hdg_sel','HDG SEL'],['vorloc','VOR LOC'],['app','APP'],['alt_hld','ALT HLD'],['vs','V/S'],
    ['cmd_a','CMD A'],['cmd_b','CMD B'],['cws_a','CWS A'],['cws_b','CWS B']])
    buildKey($('modes'),'mcp',name+'_press',text,{lamp:true});
  const bank=$('bankBar');
  bank.prepend(buildKey(bank,'mcp','bank_angle_dn','−',{label:'BANK −'}));
  buildKey(bank,'mcp','bank_angle_up','+',{label:'BANK +'});
  const disc=buildKey($('bottomKeys'),'mcp','disconnect_toggle','A/P DISENGAGE',{lamp:true});
  disc.id='disconnect';
}
function paintDeck(original){
  if(mode==='fmc'){
    const copy=original.cloneNode(false);
    $('cduImage').replaceChildren(copy);
  }else if(mode==='mcp'){
    for(const {el,x,y,w,h,text} of mcpWindows){
      const copy=original.cloneNode(false);copy.alt=text+' 原画';
      Object.assign(copy.style,{width:34100/w+'%',height:15700/h+'%',left:(-x*100/w)+'%',top:(-y*100/h)+'%'});
      el.replaceChildren(copy);
    }
  }
}
function fitDeck(){
  if(mode==='view')return;
  const w=surface.clientWidth-18,h=surface.clientHeight-18;
  if(w<=0||h<=0)return;
  const landscape=w/h>1.12;
  deck.classList.toggle('wide',landscape);
  if(mode==='fmc'){
    const width=Math.min(w,h*(landscape?2.68:.715));
    const height=Math.min(h,width*(landscape ? .52 : 1.93));
    const left=landscape?Math.min(width*.53,height*1.46):width;
    const faceHeight=left*.78*470/549;
    fmc.classList.toggle('stamp',landscape&&height-faceHeight>65);
    const kWidth=landscape?width-left-10:width;
    const kHeight=landscape?height:height-faceHeight-10;
    const size=Math.min(kWidth/8,kHeight/8);
    fmc.style.setProperty('--slot',Math.min(9,Math.max(3,size*.101))+'px');
    fmc.style.setProperty('--unit',size+'px');
    fmc.style.setProperty('--face',left+'px');
    fmc.style.setProperty('--lcd',faceHeight+'px');
    Object.assign(fmc.style,{width:width+'px',height:height+'px'});
  }else{
    const wide=landscape&&w>=698;
    mcp.classList.toggle('row',wide);
    const width=Math.min(w,wide?h*3.15:landscape?h*2.25:h*.942);
    const height=Math.min(h,width*(wide ? .402 : 2.16));
    const unit=Math.min(width/(wide?13:3),height/(wide?4.5:9.4));
    mcp.classList.toggle('smallrow',landscape&&!wide);
    mcp.style.setProperty('--unit',unit+'px');
    mcp.style.setProperty('--slot',Math.max(4,Math.min(14,unit*.095))+'px');
    Object.assign(mcp.style,{width:width+'px',height:height+'px'});
    const digitH=wide?Math.min((width*.113-8)*51/226,height*.122):Math.min((width/(landscape?6:3)-14)*51/226,height*(landscape ? .082 : .061));
    for(const v of mcpWindows)v.el.style.width=Math.max(20,digitH*v.w/v.h)+'px';
    for(const step of document.querySelectorAll('#dials .step')){
      const diameter=Math.max(12,Math.min(step.clientWidth*(wide ? .535 : .60),step.clientHeight*.81));
      step.style.setProperty('--dia',diameter+'px');
    }
  }
}
function switchMode(next,seat){
  if(!['view','fmc','mcp'].includes(next))return;
  if(next===mode&&seat===undefined){if(next==='view')show('');return}
  if(next==='fmc'&&seat===undefined&&mode==='view')rightCDU=side==='fo';
  if(seat!==undefined)rightCDU=seat;
  closeSheet();clearTimeout(timer);message('');discardInputs();allowed=false;authSerial++;
  mode=next;
  const view=mode==='view';
  stage.hidden=!view;deck.hidden=view;tools.hidden=!view;
  body.classList.toggle('control',!view);
  body.classList.remove('quiet');
  for(const b of tags)press(b,b.dataset.mode===mode);
  fmc.hidden=$('cduSeat').hidden=mode!=='fmc';mcp.hidden=mode!=='mcp';
  press($('leftCDU'),!rightCDU);press($('rightCDU'),rightCDU);
  $('panelName').textContent=mode==='mcp'?'MODE CONTROL PANEL':(rightCDU?'CDU 2':'CDU 1');
  update();fit();
  subscribeTo(view?active:[mode==='mcp'?'mcp':rightCDU?'cdufo':'cdu'],true);
  if(view)show('');else updateDeck();
  stayAwake();
}
function setupDeck(){
  buildFMC();buildMCP();mountHardware();
  for(const b of tags)b.onclick=()=>switchMode(b.dataset.mode);
  $('leftCDU').onclick=()=>{if(rightCDU)switchMode('fmc',false)};
  $('rightCDU').onclick=()=>{if(!rightCDU)switchMode('fmc',true)};
  $('permission').onclick=()=>{
    if(allowed)message('当前设备可操作机模。电脑端停止并重新共享可取消手机配对。',3600);
    else if(source)checkAccess(source);
  };
  $('deckFs').onclick=()=>fullscreen(true);$('deckFs').hidden=standalone();
  for(const event of ['pointerup','pointercancel','lostpointercapture'])
    window.addEventListener(event,e=>{if(hold&&e.pointerId===hold.id)endHold()},true);
  window.addEventListener('blur',endHold);
  window.addEventListener('resize',endHold);
  if(window.ResizeObserver)new ResizeObserver(fitDeck).observe(surface);
}
