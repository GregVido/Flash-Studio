// The same controls move between the layout and the floating layer. Keeping
// a single DOM tree preserves editor state, WebView messages and undo history.
const storage = 'swfnova.timeline.dock.v1';
const icons = {
  grip:'M6 4h1 M11 4h1 M6 9h1 M11 9h1 M6 14h1 M11 14h1',
  float:'M9 3H3v12h12V9 M10 8l6-6 M10 2h6v6',
  dock:'M2 3h14v12H2z M11 3v12',
  side:'M7 3L2 8l5 5 M2 8h14 M11 3l5 5-5 5',
  flip:'M4 7l5-5 5 5 M9 2v14 M4 11l5 5 5-5'
};

export function panelRect(rect, bounds, wide) {
  const clamp = (n,min,max) => Math.min(max,Math.max(min,n));
  const width = clamp(rect.width,wide ? 460 : 236,bounds.width);
  const height = clamp(rect.height,wide ? 170 : 138,bounds.height);
  return {width,height,left:clamp(rect.left,bounds.left,bounds.left+bounds.width-width),
    top:clamp(rect.top,bounds.top,bounds.top+bounds.height-height)};
}

let localize;
export function initDocks(labels) {
  if (localize) return localize(labels);
  const root = document.documentElement, area = document.querySelector('main');
  const panes = [...document.querySelectorAll('.dock')];
  const home = new Map(), sides = ['time','side','props'];
  const hint = document.createElement('div');
  hint.id = 'dock-drop';
  hint.hidden = true;
  document.body.append(hint);
  let z = 10, drag, state = {};
  try {
    const saved = JSON.parse(localStorage.getItem(storage));
    if (saved && typeof saved === 'object' && !Array.isArray(saved)) state = saved;
  } catch {}
  const persist = () => {
    try { localStorage.setItem(storage, JSON.stringify(state)); } catch {}
  };
  const rect = (pane, box) => {
    for (const k of ['width','height','left','top']) pane.style[k] = box[k]+'px';
  };
  const front = pane => { pane.style.zIndex = ++z; };
  const icon = (btn, key, title) => {
    btn.title = btn.ariaLabel = title;
    btn.innerHTML = '<svg aria-hidden="true" viewBox="0 0 18 18"><path d="'+icons[key]+'"/></svg>';
  };
  const titleOf = id => ({items:labels.instances,props:labels.properties,time:labels.timePanel})[id];
  const caption = pane => {
    const floating = pane.classList.contains('floating'), id = pane.dataset.panel;
    const tools = pane.querySelector('.dock-tools');
    const name = titleOf(id);
    icon(tools.querySelector('.grip'),'grip',name+' · '+labels.dragPanel);
    icon(tools.querySelector('.swap'),id==='time'?'flip':'side',name+' · '+labels.swapPanel);
    if (id!=='time') icon(tools.querySelector('.swap-rows'),'flip',labels.swapRows);
    icon(tools.querySelector('.pop'),floating?'dock':'float',name+' · '+(floating?labels.dockPanel:labels.floatPanel));
  };
  localize = dictionary => {
    labels = dictionary;
    panes.forEach(caption);
  };
  function layout() {
    for (const key of sides) root.toggleAttribute('data-flip-'+key,state[key]===true);
    for (const pane of panes) {
      const id = pane.dataset.panel, floating = pane.classList.contains('floating');
      root.toggleAttribute('data-float-'+id,floating);
      caption(pane);
    }
    persist();
  }
  function place(pane, box) {
    const id = pane.dataset.panel;
    if (box) {
      if (!pane.classList.contains('floating')) {
        document.body.append(pane);
        pane.classList.add('floating');
        front(pane);
      }
      state[id+'Rect'] = panelRect(box,area.getBoundingClientRect(),id==='time');
      rect(pane,state[id+'Rect']);
    } else {
      delete state[id+'Rect'];
      pane.classList.remove('floating');
      for (const k of ['width','height','left','top','zIndex']) pane.style[k]='';
      home.get(pane).after(pane);
    }
    layout();
  }
  function toggle(pane) {
    if (pane.classList.contains('floating')) return place(pane,null);
    const {left,top,width,height} = pane.getBoundingClientRect();
    const wide = pane.dataset.panel==='time';
    place(pane,{left:left+(wide ? 30 : -35),top:top-25,
      width:wide ? width*.88 : width,height:Math.min(innerHeight*.58,Math.max(height,wide ? 238 : 285))});
  }
  function target(pane,x,y) {
    const a=area.getBoundingClientRect();
    if (pane.dataset.panel==='time') return y<a.top+50?'top':y>a.bottom-50?'bottom':null;
    return x<a.left+58?'left':x>a.right-58?'right':null;
  }
  function begin(event,pane,resize) {
    if (event.button || drag) return;
    drag = {pane,resize,x:event.clientX,y:event.clientY,box:pane.getBoundingClientRect(),
      floating:pane.classList.contains('floating'),pointer:event.pointerId};
    // Keep press/release on the grip until a drag starts, otherwise Chromium
    // targets the double-click at the root rather than at the grip.
  }
  root.addEventListener('pointermove',e=>{
    if (drag?.pointer !== e.pointerId) return;
    if (!(e.buttons & 1)) return finish(null,true);
    const {pane,resize,box} = drag, dx=e.clientX-drag.x, dy=e.clientY-drag.y;
    if (!drag.started && Math.hypot(dx,dy)<5) return;
    if (!drag.started) {
      drag.started=true;
      root.setPointerCapture(e.pointerId);
      if (!drag.floating) {
        box.height=Math.min(box.height,area.clientHeight*.72);
        place(pane,box);
      }
      pane.classList.add('dragging');
    }
    const proposed = resize ?
      {left:box.left,top:box.top,width:box.width+dx,height:box.height+dy} :
      {left:box.left+dx,top:box.top+dy,width:box.width,height:box.height};
    drag.current = panelRect(proposed,area.getBoundingClientRect(),pane.dataset.panel==='time');
    rect(pane,drag.current);
    const side = !resize && target(pane,e.clientX,e.clientY);
    drag.side=side;
    hint.hidden=!side;
    if (side) {
      const a=area.getBoundingClientRect(), horizontal=side==='top'||side==='bottom';
      const width=horizontal?a.width:a.width*.28, height=horizontal?a.height*.3:a.height;
      rect(hint,{width,height,left:side==='right'?a.right-width:a.left,top:side==='bottom'?a.bottom-height:a.top});
    }
  });
  const finish = (event,cancel) => {
    if (!drag || (event && event.pointerId !== drag.pointer)) return;
    const {pane,started,box,floating,current,side,pointer}=drag;
    drag=null;
    if (root.hasPointerCapture(pointer)) root.releasePointerCapture(pointer);
    if (!started) return;
    hint.hidden=true;
    pane.classList.remove('dragging');
    if (cancel) place(pane,floating?box:null);
    else if (!side) place(pane,current);
    else {
      if (pane.dataset.panel==='time') state.time = side==='top';
      else {
        state.side=side==='left';
        const a=area.getBoundingClientRect();
        state.props=(event.clientY < a.top+a.height/2) === (pane.dataset.panel==='props');
      }
      place(pane,null);
    }
  };
  root.addEventListener('pointerup',e=>finish(e,false));
  root.addEventListener('pointercancel',e=>finish(e,true));
  window.addEventListener('blur',()=>finish(null,true));
  root.addEventListener('lostpointercapture',e=>finish(e,true));
  root.addEventListener('keydown',e=>{
    if (drag && e.key==='Escape') { e.stopPropagation(); finish(null,true); }
  },true);
  for (const pane of panes) {
    const id = pane.dataset.panel;
    const placeholder = document.createComment(id);
    home.set(pane,placeholder);
    pane.before(placeholder);
    const bar = pane.querySelector('.dock-tools');
    const action = (name,run) => {
      const btn=document.createElement('button');
      btn.type='button';
      btn.className=name;
      btn.onclick=run;
      bar.append(btn);
      return btn;
    };
    const grip=action('grip',e=>{if (!e.detail) toggle(pane);});
    grip.onpointerdown=e=>begin(e,pane,false);
    grip.ondblclick=()=>toggle(pane);
    const swap = key => {
      state[key]=!state[key];
      if (pane.classList.contains('floating')) place(pane,null);
      else layout();
    };
    action('swap',()=>swap(id==='time'?'time':'side'));
    if (id!=='time') action('swap-rows',()=>swap('props'));
    action('pop',()=>toggle(pane));
    const corner=document.createElement('div');
    corner.className='dock-resize';
    corner.onpointerdown=e=>begin(e,pane,true);
    pane.append(corner);
    pane.addEventListener('pointerdown',()=>{if (pane.classList.contains('floating')) front(pane);});
  }
  const fit = () => {
    for (const pane of panes) {
      const box = state[pane.dataset.panel+'Rect'];
      if (box && ['width','height','left','top'].every(k=>Number.isFinite(box[k]))) place(pane,box);
    }
  };
  fit();
  layout();
  window.addEventListener('resize', fit);
  document.getElementById('reset-layout').onclick = () => {
    state={};
    for (const pane of panes) place(pane,null);
    for (const key of sides) document.getElementById('split-'+key).ondblclick();
  };
}
