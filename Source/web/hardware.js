/* The wide panel follows the 737's left-to-right hardware groups. Below
   tablet width the same real, labelled controls wrap into touch rows.
   Positions are percentages of the panel, independent of the image feed. */
function mountHardware(){
  for(const el of [fmc,mcp,$('tools').querySelector('nav'),$('sheet'),$('panelBar')]){
    for(let i=0;i<4;i++){
      const screw=make('i');screw.className='screw s'+i;
      screw.setAttribute('aria-hidden','true');el.append(screw);
    }
  }
  const part=(element,x,y,w,h)=>{
    element.classList.add('part');
    for(const [prop,num] of Object.entries({x,y,w,h}))element.style.setProperty('--'+prop,num+'%');
  };
  const action=k=>mcp.querySelector('[data-action="'+k+'"]');
  const layout=[
    ['course_pilot','COURSE',.95,8.75,.75,27,9.2,35],
    ['airspeed','IAS / MACH',16.6,11.9,20.02,31.4,8.3,35],
    ['heading','HEADING',35.35,8.45,35.17,25.4,8.8,27],
    ['altitude','ALTITUDE',50.85,11.9,50.95,31.4,8.4,35],
    ['vertical_speed','VERT SPEED',63.55,11.9,65.98,28,9,68],
    ['course_copilot','COURSE',90.35,8.7,90.12,27,9.1,35]
  ];
  for(const [id,title,x,w,kx,ky,kw,kh] of layout){
    const dial=mcp.querySelector('[data-dial="'+id+'"]');
    const name=dial.querySelector('strong'),glass=dial.querySelector('.glass'),step=dial.querySelector('.step');
    name.dataset.legend=title;
    part(name,x,2.65,w,6.15);part(glass,x,9.8,w,14.7);part(step,kx,ky,kw,kh);
    const rotor=make('i');rotor.className='rotor';rotor.setAttribute('aria-hidden','true');
    rotor.append(make('i'));step.append(rotor);
    if(id==='vertical_speed'){
      step.classList.add('thumb');
      for(const d of ['up','dn']){
        const cap=action(id+'_'+d);cap.querySelector('span').textContent=d==='up'?'UP':'DN';
        cap.setAttribute('aria-label',title+(d==='up'?' +':' −'));
      }
    }
  }
  for(const [id,x,y,w,h] of [
    ['flight_director_toggle',1.3,68,8.3,28],['autothrottle_arm_toggle',10.25,7,5.96,53],
    ['flight_director_fo_toggle',90.5,68,8.2,28],['change_over_press',15.88,30.7,4.47,29],
    ['spd_interv',28.23,34.8,6.86,27],['alt_interv',59.55,34.7,6.1,27],
    ['n1_press',10.42,72,6.05,21],['speed_press',17.35,72,6.05,21],
    ['lvl_chg_press',28.68,72,6.05,21],['vnav_press',28.68,7.56,6.05,21],
    ['hdg_sel_press',36.53,72,6.05,21],['lnav_press',44.31,7.56,6.05,21],
    ['vorloc_press',44.31,39.73,6.05,21],['app_press',44.31,72,6.05,21],
    ['alt_hld_press',51.78,72,6.05,21],['vs_press',58.79,72,6.05,21],
    ['cmd_a_press',76.58,12.2,6.05,21],['cmd_b_press',83.48,12.2,6.05,21],
    ['cws_a_press',76.58,39.77,6.05,21],['cws_b_press',83.48,39.77,6.05,21],
    ['disconnect_toggle',76.45,67.5,13.21,28.9]]){
    const b=action(id);part(b,x,y,w,h);
    if(id.includes('director')||id.startsWith('autothrottle')){
      b.classList.add('leverKey');
      const lever=make('em');lever.className='lever';lever.setAttribute('aria-hidden','true');
      lever.append(make('s'),make('u'));b.append(lever);bindLever(b,false);
      const mark=make('small','OFF');b.append(mark);
    }else if(['change_over_press','spd_interv','alt_interv'].includes(id)){
      b.classList.add('pushKey');
      if(id!=='change_over_press')b.querySelector('span').textContent=id==='spd_interv'?'SPD\nINTV':'ALT\nINTV';
    }else if(id.endsWith('_press')){
      const label=b.querySelector('span');
      if(['lvl_chg','vorloc','hdg_sel','alt_hld','cmd_a','cmd_b','cws_a','cws_b'].some(k=>id===k+'_press'))
        label.textContent=label.textContent.replace(' ','\n');
    }
  }
  part($('bankBar'),34.78,53.25,9.54,14.6);
  const engage=make('strong','A/P ENGAGE');engage.id='apLabel';
  mcp.append(engage);part(engage,76.4,3.4,13.22,5.68);
  const disc=$('disconnect');disc.firstElementChild.textContent='DISENGAGE';
  const bar=make('i');bar.className='handle';bar.setAttribute('aria-hidden','true');disc.append(bar);bindLever(disc,true);
  const nameplate=make('span','FLIGHT MANAGEMENT COMPUTER');nameplate.className='cduStamp';
  $('cduFace').append(nameplate);
}
/* Keep the metal head upright. The shaft pivots about a fixed axle, while
   the actual green/amber indications always come from the aircraft. */
const switches=[];
function positionLever(b,value){
  const next=String(value);
  if(b.style.getPropertyValue('--detent')!==next)b.style.setProperty('--detent',next);
}
function finishLever(b){
  clearTimeout(b.timeout);b.goal=null;
  b.classList.remove('moving');
  positionLever(b,b.actual??0);
}
function syncLever(b){
  const known=!b.classList.contains('unknown'),on=b.classList.contains('on');
  const previous=b.actual;
  b.actual=known?(on===b.inverted?1:-1):null;
  if(known)b.setAttribute('aria-checked',String(on));
  else b.removeAttribute('aria-checked');
  if(b.disabled||!known){
    b.drag=null;b.classList.remove('dragging');finishLever(b);return;
  }
  if(b.goal===b.actual)finishLever(b);
  if(b.drag&&previous!==b.actual){
    b.drag=null;b.classList.remove('dragging');
  }
  if(b.goal==null&&!b.drag)positionLever(b,b.actual);
}
function cancelLevers(){
  for(const b of switches){
    b.drag=null;b.classList.remove('dragging');finishLever(b);
  }
}
function moveLever(b){
  if(b.goal!=null)return false;
  if(b.actual==null)return true;
  b.goal=-b.actual;
  b.classList.add('moving');positionLever(b,b.goal);
  clearTimeout(b.timeout);
  b.timeout=setTimeout(()=>finishLever(b),820);
  return true;
}
function bindLever(b,inverted){
  switches.push(b);
  b.dataset.switch='1';b.inverted=inverted;b.setAttribute('role','switch');
  b.goal=b.actual=b.drag=null;
  const reset=()=>{
    b.drag=null;b.classList.remove('dragging');
    if(b.goal==null)positionLever(b,b.actual??0);
  };
  b.addEventListener('pointerdown',e=>{
    if(!e.isPrimary||e.button!==0||b.disabled||b.goal!=null||!ready(b))return;
    b.drag={x:e.clientX,y:e.clientY,id:e.pointerId,old:b.actual};
    try{b.setPointerCapture(e.pointerId)}catch(err){}
  });
  b.addEventListener('pointermove',e=>{
    const g=b.drag;if(!g||e.pointerId!==g.id||g.old==null)return;
    const dy=e.clientY-g.y;
    if(Math.abs(dy)<4&&!g.moved)return;
    g.moved=true;b.classList.add('dragging');
    const travel=Math.max(15,b.clientHeight*(inverted ? .19 : .51));
    positionLever(b,Math.min(1,Math.max(-1,g.old+2*dy/travel)).toFixed(3));
  });
  b.addEventListener('pointerup',e=>{
    const g=b.drag;if(!g||e.pointerId!==g.id)return;
    b.drag=null;b.classList.remove('dragging');
    const dy=e.clientY-g.y,dx=e.clientX-g.x;
    const swipe=Math.abs(dy)>=Math.max(8,Math.min(15,b.clientHeight*.16));
    if(Math.abs(dx)>Math.max(22,b.clientWidth*.65)||b.actual!==g.old||!ready(b)||
       (g.moved&&!swipe)||(swipe&&(g.old==null||Math.sign(dy)===g.old))){reset();return}
    activate(b);
    if(b.goal==null)reset();
  });
  for(const type of ['lostpointercapture','pointercancel'])
    b.addEventListener(type,()=>{if(b.drag)reset()});
  b.oncontextmenu=e=>e.preventDefault();
  b.onclick=e=>{if(e.detail===0||!window.PointerEvent)activate(b)};
}
/* Give visual movement to the rotary control on a confirmed click only.
   Motion is detent feedback. Display values always come from the aircraft. */
function feedback(button){
  const step=button.parentElement;
  if(!step||!step.classList.contains('step'))return;
  const direction=button.dataset.action.endsWith('up')?1:-1;
  step.style.setProperty('--turn',String(direction*14)+'deg');
  step.style.setProperty('--roll',String(direction*4)+'px');
  clearTimeout(step.settle);step.settle=setTimeout(()=>{
    step.style.setProperty('--turn','0deg');step.style.setProperty('--roll','0px');
  },105);
}
