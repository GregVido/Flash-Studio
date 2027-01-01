import { prepareSequence } from './timeline-stagger.js';
import { previewArtwork } from './timeline-curves.js';
import { paint } from './timeline-fx-preview.js';

const $=id=>document.getElementById('preset-'+id);
function svg(parent,name,attributes={}) {
  const el=document.createElementNS('http://www.w3.org/2000/svg',name);
  for (const [k,v] of Object.entries(attributes)) el.setAttribute(k,v);
  parent.append(el);
  return el;
}

function scene(sequence,stage,source) {
  const traces=sequence.traces();
  let left=Infinity,top=Infinity,right=-Infinity,bottom=-Infinity;
  for (const points of traces) for (const [x,y] of points) {
    left=Math.min(x,left);right=Math.max(x,right);
    top=Math.min(y,top);bottom=Math.max(y,bottom);
  }
  const scale=Math.min(272/Math.max(1,right-left),64/Math.max(1,bottom-top));
  const place=([x,y])=>[180+(x-(left+right)/2)*scale,68+(y-(top+bottom)/2)*scale];
  const lines=traces.map(points=>svg(stage,'polyline',{points:points.map(place).join(' '),
    stroke:'var(--muted)','stroke-width':1.5,fill:'none'}));
  for (const points of traces) {
    const [cx,cy]=place(points[0]);
    svg(stage,'circle',{cx,cy,r:3,fill:'var(--muted)'});
  }
  const art=previewArtwork(source);
  // Filter distances are in SWF twips. Scale the filtered result with
  // the symbol, outside the FX group, just like the curve editor does.
  const size=(art?.size??1)/Math.max(1,sequence.maxScale);
  const group=svg(stage,'g'),scaled=svg(group,'g',{transform:'scale('+size+')'});
  const fx=svg(scaled,'g'),shape=svg(fx,'g');
  if (art) svg(shape,'use',art.use);
  else svg(shape,'path',{d:'M-10 -10 L14 0 L-10 10 L-5 0 Z',fill:'var(--accent)'});
  svg(group,'circle',{r:1.75,fill:'var(--text)'});
  let current;
  return index=>{
    const {pose,style,step,paused}=sequence.sample(index);
    if (step!==current) {
      lines[current]?.setAttribute('stroke','var(--muted)');
      $('steps').children[current]?.classList.remove('playing');
      lines[step].setAttribute('stroke','var(--accent)');
      $('steps').children[step]?.classList.add('playing');
      current=step;
    }
    group.setAttribute('transform','translate('+place([pose.x,pose.y])+')');
    shape.setAttribute('transform','matrix('+[...pose.matrix,0,0]+')');
    paint(fx,style);
    return paused;
  };
}

// Only compile the first scheduled instance, and only on demand. No
// timeline edits or native frame requests are made during preview.
export function sequencePreview(labels,{base,source,fps},single) {
  const play=$('play'),seek=$('seek'),view=$('view'),toggle=$('preview'),stage=$('stage');
  let plan,draw,raf;
  function playing(value) {
    play.textContent=value?'Ⅱ':'▶';
    play.title=play.ariaLabel=value?labels.pause:labels.play;
  }
  function pause() {
    cancelAnimationFrame(raf);
    raf=null;
    playing(false);
  }
  function show(index) {
    seek.value=index;
    const paused=draw(index);
    $('counter').textContent=(paused?'Ⅱ ':'')+(plan.first+index)+' / '+plan.rows[0].end;
  }
  function update(next) {
    pause();
    plan=next;
    draw=null;
    stage.replaceChildren();
    $('steps').querySelector('.playing')?.classList.remove('playing');
    toggle.disabled=!plan && view.hidden;
    if (view.hidden) return;
    const item=plan && base(plan);
    const sequence=plan && prepareSequence(item,plan.first,plan);
    play.disabled=seek.disabled=!sequence;
    if (!sequence) { $('counter').textContent='—';return; }
    draw=scene(sequence,stage,source(item.depth));
    seek.max=plan.timing.frames-1;
    show(0);
  }
  function visible(open) {
    view.hidden=!open;
    $('list').hidden=open;
    $('heading').textContent=open?(single?labels.previewMotion:labels.previewFirst):labels.presets;
    toggle.textContent=open?labels.presets:labels.previewMotion;
    toggle.setAttribute('aria-expanded',open);
    update(plan);
  }
  toggle.onclick=()=>visible(view.hidden);
  seek.oninput=()=>{pause();show(seek.valueAsNumber);};
  play.onclick=()=>{
    if (raf!=null) return pause();
    const end=Number(seek.max);
    if (seek.valueAsNumber===end) show(0);
    const start=performance.now(),from=seek.valueAsNumber;
    playing(true);
    function tick(now) {
      const index=Math.min(end,from+Math.floor(Math.max(0,now-start)*(fps||24)/1000));
      if (index!==seek.valueAsNumber) show(index);
      if (index===end) pause();
      else raf=requestAnimationFrame(tick);
    }
    raf=requestAnimationFrame(tick);
  };
  visible(false);
  return {update,pause,close() {
    visible(false);
    toggle.onclick=play.onclick=seek.oninput=null;
  }};
}
