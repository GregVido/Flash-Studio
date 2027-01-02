import {clipBlocks,editClip} from './timeline-clips.js';

export function clipStrip(host,gutter,controls,refresh) {
  let drag,tip,timer=0;
  const targets=new WeakMap();
  let selection;
  const picked=(clip,i)=>selection?.clip===clip && selection.indices.has(i);
  function choose(next) {
    selection=next;
    for (const node of host.querySelectorAll('.motion-block')) {
      const {clip,block}=targets.get(node);
      node.setAttribute('aria-pressed',picked(clip,block.i));
    }
    controls.pickBlocks(next);
  }
  controls.clearBlocks=()=>{if (selection) choose();};
  document.addEventListener('pointerdown',e=>{
    if (selection && !e.target.closest('.motion-block,#copy-keys')) choose();
  },true);
  function paint(row,{clips,owner},left,right,cell,labels) {
    row.classList.add('sequence-lane');
    const caption=document.createElement('span');
    caption.className='track-name';
    caption.textContent='↳   '+labels.motionLane;
    caption.title=labels.editLane;
    row.append(caption);
    for (const original of clips) {
      const clip=drag?.clip===original && drag.next || original;
      if (clip.last<left-1 || clip.start>right+1) continue;
      for (const b of clipBlocks(clip,left-1,right+1)) {
        const {preset,reverse}=clip.draft.steps[b.i];
        const node=document.createElement('button'),handle=document.createElement('i');
        node.type='button';
        node.className='motion-block';
        node.disabled=controls.blocked(owner);
        node.dataset.step=b.i;
        node.setAttribute('aria-pressed',picked(original,b.i));
        node.toggleAttribute('data-back',b.back);
        node.toggleAttribute('data-hold',b.pause);
        node.toggleAttribute('data-active',drag?.clip===original && drag.block.i===b.i && drag.block.pause===b.pause);
        node.style.left=gutter+(b.from-.5)*cell+'px';
        node.style.width=(b.to-b.from)*cell+'px';
        const text=b.pause?'Ⅱ '+(b.to-b.from):(reverse!==b.back?'← ':'→ ')+preset.name;
        node.title=node.ariaLabel=(b.pause?labels.holdLane+' · ':'')+text+'   '+b.from+' – '+b.to+'\n'+labels.editLane;
        node.textContent=text;
        node.append(handle);
        targets.set(node,{clip:original,block:b,cell,labels});
        node.ondblclick=()=>controls.openClip(original,b.i);
        node.onclick=e=>{
          if (!e.detail && !e.ctrlKey && !e.shiftKey) return controls.openClip(original,b.i);
          const same=selection?.clip===original;
          const indices=new Set(same && e.ctrlKey ? selection.indices : []);
          const anchor=same && e.shiftKey ? selection.anchor : b.i;
          if (e.ctrlKey && indices.has(b.i)) indices.delete(b.i);
          else for (let i=Math.min(anchor,b.i);i<=Math.max(anchor,b.i);i++) indices.add(i);
          choose(indices.size?{clip:original,indices,anchor}:undefined);
        };
        row.append(node);
      }
    }
  }

  function preview() {
    const {x,y,clip,block,action,start,cell,labels}=drag;
    const rect=host.getBoundingClientRect();
    const speed=x>rect.right-12?1:x<rect.left+gutter?-1:0;
    const scroll=host.scrollLeft;
    if (speed) host.scrollLeft+=speed*cell/2;
    if (scroll!==host.scrollLeft) timer=requestAnimationFrame(preview);
    const delta=Math.round((x+host.scrollLeft-start)/cell);
    if (!delta && !drag.moved) return;
    drag.moved=true;
    tip.style.left=Math.max(0,Math.min(innerWidth-tip.offsetWidth-12,x+12))+'px';
    tip.style.top=Math.max(0,y-38)+'px';
    if (delta===drag.delta) return;
    drag.delta=delta;
    const next=drag.next=editClip(clip,block,action,delta);
    tip.hidden=false;
    tip.classList.toggle('error',!next);
    const step=next?.draft.steps[block.i];
    tip.textContent=!next?labels.presetBounds:action==='resize'?
      (block.pause?labels.holdLane+' · '+step.pause:step.preset.name+' · '+step.length)+' '+labels.presetFrames:
      labels.frame+' '+Math.max(1,block.from+delta)+'   ('+(delta>0?'+':'')+delta+')';
    refresh();
  }
  function finish(apply) {
    const {clip,next,moved,id}=drag;
    drag=null;
    cancelAnimationFrame(timer);
    tip.remove();
    host.classList.remove('editing-clip');
    if (host.hasPointerCapture(id)) host.releasePointerCapture(id);
    if (!moved) return;
    controls.clearBlocks();
    refresh();
    if (!apply) return;
    if (!next) return controls.fail();
    if (next!==clip) {
      const error=controls.retimeClip(clip,next);
      if (error) controls.fail(error);
    }
  }
  host.addEventListener('pointerdown',e=>{
    const node=e.target.closest('.motion-block');
    if (!node || node.disabled || e.button || drag) return;
    const {clip,block,cell,labels}=targets.get(node);
    controls.stop();
    const action=e.shiftKey?'shift':e.target===node?'move':'resize';
    drag={clip,block,cell,labels,action,id:e.pointerId,start:e.clientX+host.scrollLeft};
    tip=document.createElement('output');
    tip.className='clip-tip';
    tip.hidden=true;
    document.body.append(tip);
    // Capture on the persistent strip only once the pointer moves. Otherwise
    // a simple double click must still reach the same button.
    node.setPointerCapture(e.pointerId);
  });
  host.addEventListener('pointermove',e=>{
    if (e.pointerId!==drag?.id || !(e.buttons&1)) return;
    drag.x=e.clientX;drag.y=e.clientY;
    if (Math.abs(drag.x+host.scrollLeft-drag.start)<4 && !drag.moved) return;
    host.setPointerCapture(e.pointerId);
    host.classList.add('editing-clip');
    cancelAnimationFrame(timer);
    preview();
  });
  host.addEventListener('pointerup',e=>{if (e.pointerId===drag?.id) finish(true);});
  host.addEventListener('pointercancel',e=>{if (e.pointerId===drag?.id) finish(false);});
  host.addEventListener('lostpointercapture',e=>{
    if (drag?.id===e.pointerId && !host.hasPointerCapture(e.pointerId)) finish(false);
  });
  window.addEventListener('blur',()=>{if (drag) finish(false);});
  window.addEventListener('keydown',e=>{
    if (!drag) return;
    if (e.key==='Escape') finish(false);
    e.preventDefault();e.stopImmediatePropagation();
  },true);
  return paint;
}
