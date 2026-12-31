import { curveFor, presets, splitSegment, timingAt, validEase } from './timeline-motion.js';
import { filterFields, filterPairs } from './timeline-effects.js';
import { filterNames } from './timeline-effects-panel.js';

const $=id=>document.getElementById(id);
const tr=(fr,en)=>document.documentElement.lang==='fr' ? fr : en;
const clamp=(v,a,b)=>Math.max(a,Math.min(v,b));
const parent=id=>id.slice(0,Math.max(0,id.lastIndexOf('.')));
const points=c=>{
  const list=typeof c==='string'?presets[c]:c;
  return [[0,0],...Array.from({length:list.length/2},(_,i)=>list.slice(2*i,2*i+2)),[1,1]];
};
const pack=nodes=>nodes.slice(1,-1).flat();

// Subdivide in time, retaining both tangents so inserting a key alone leaves
// the sampled animation unchanged. Keys can reverse progress, but never time.
export function insertTimeKey(curve,time,value) {
  const nodes=points(curve);
  if (nodes.length>=97) return;
  let i=0;
  while (i+3<nodes.length && nodes[i+3][0]<time) i+=3;
  const [a,b,c,d]=nodes.slice(i,i+4);
  if (!d || time-a[0]<.002 || d[0]-time<.002) return;
  let lo=0,hi=1;
  for (let j=0;j<35;j++) {
    const t=(lo+hi)/2,u=1-t;
    const x=u*u*u*a[0]+3*u*u*t*b[0]+3*u*t*t*c[0]+t*t*t*d[0];
    if (x<time) lo=t; else hi=t;
  }
  const next=splitSegment(nodes,i,(lo+hi)/2);
  if (value!=null) moveTimeKey(next,i+3,time,value);
  return {curve:pack(next),index:i+3};
}

export function moveTimeKey(nodes,i,x,y) {
  const left=Math.floor((i-1)/3)*3;
  const a=nodes[left], b=nodes[i%3===0?i+3:left+3];
  const anchor=i%3===0, margin=anchor ? .001 : 0;
  const next=[clamp(x,a[0]+margin,b[0]-margin),clamp(y,0,1)];
  if (anchor) {
    for (const j of [i-1,i+1]) {
      nodes[j]=[clamp(nodes[j][0]+next[0]-nodes[i][0],j<i?a[0]:next[0],j<i?next[0]:b[0]),
        clamp(nodes[j][1]+next[1]-nodes[i][1],0,1)];
    }
    nodes[i-2][0]=Math.min(nodes[i-2][0],next[0]);
    nodes[i+2][0]=Math.max(nodes[i+2][0],next[0]);
  }
  nodes[i]=next;
}

function properties({effectsOnly,morph,guideOnly,fx,startFx,finishFx}) {
  const rows=new Map([['',tr('Ensemble','All properties')]]);
  if (!effectsOnly) {
    rows.set('position','Position').set('position.x','X').set('position.y','Y');
    if (!guideOnly) {
      rows.set('rotation','Rotation').set('scale',tr('Échelle','Scale')).set('scale.x','X').set('scale.y','Y');
      rows.set('skew',tr('Inclinaison','Skew')).set('skew.x','X').set('skew.y','Y');
      if (morph) rows.set('morph',tr('Forme','Shape'));
    }
  }
  if (!fx || guideOnly) return rows;
  rows.set('color',tr('Couleur','Color'));
  const names=tr(['Rouge','Vert','Bleu','Opacité'],['Red','Green','Blue','Opacity']);
  [...'rgba'].forEach((channel,i)=>{
    const id='color.'+channel;
    rows.set(id,names[i]).set(id+'.mult',tr('Multiplicateur','Multiplier')).set(id+'.add',tr('Décalage','Offset'));
  });
  const labels=tr(['Flou X','Flou Y','Intensité','Distance','Biais','Diviseur','Angle','Couleur','Lumière','Couleurs','Positions','Matrice','Noyau'],
    ['Blur X','Blur Y','Strength','Distance','Bias','Divisor','Angle','Color','Highlight','Colors','Positions','Matrix','Kernel']);
  const families=filterNames(document.documentElement.lang==='fr');
  for (const {x,id} of filterPairs(startFx,finishFx)) {
    rows.set('filters',tr('Filtres','Filters')).set(id,families[x.kind]+' '+id.split('-')[1]);
    filterFields.forEach((field,i)=>{ if (field in x) rows.set(id+'.'+field,labels[i]); });
  }
  return rows;
}

let clipboard;
const toGraph=([x,y])=>[16+328*x,184-168*y];
const path=c=>'M16 184 C'+points(c).slice(1).map(toGraph).join(' ');
function svg(tag,attrs) {
  const el=document.createElementNS('http://www.w3.org/2000/svg',tag);
  for (const [k,v] of Object.entries(attrs)) el.setAttribute(k,v);
  $('time-graph').append(el);
  return el;
}

export function timingEditor() {
  const graph=$('time-graph'), mode=$('easing'), scrub=$('time-scrub');
  const panel=$('timing-editor'), list=$('channels'), play=$('time-play');
  const fields=[$('time-x'),$('time-y')];
  let profile,context,rows,current,chosen,drag,playing,timer,time,head,knob,previous;
  const active=()=>curveFor(profile,current);
  const expanded=new Set();
  const buttons=new Map();
  function tree() {
    rows=properties(context);
    while (current && !rows.has(current)) current=parent(current);
    const parents=new Set([...rows.keys()].filter(Boolean).map(parent));
    const offset=list.scrollTop;
    list.replaceChildren();buttons.clear();
    for (const [id,label] of rows) {
      const group=parent(id);
      if (group && (!expanded.has(group)||!buttons.has(group))) continue;
      const row=document.createElement('section');
      row.className='channel';
      row.style.paddingLeft=(Math.max(0,id.split('.').length-1)*11)+'px';
      if (id && parents.has(id)) {
        const open=document.createElement('button');
        open.type='button';open.textContent=expanded.has(id)?'⌄':'›';
        open.setAttribute('aria-expanded',expanded.has(id));
        open.setAttribute('aria-label',label);
        open.onclick=()=>{
          if (!expanded.delete(id)) expanded.add(id);
          else if (current.startsWith(id+'.')) {current=id;chosen=1;}
          tree();draw();
        };
        row.append(open);
      }
      const node=document.createElement('button');
      node.type='button';node.dataset.channel=id;
      node.textContent=label;node.title=label;
      node.onclick=()=>{
        current=id;chosen=1;
        if (id.startsWith('skew')) $('skew-options').open=true;
        draw();
      };
      buttons.set(id,node);
      row.append(node);list.append(row);
    }
    list.scrollTop=offset;
  }
  function draw() {
    const curve=active(), nodes=points(curve);
    chosen=clamp(chosen,1,nodes.length-2);
    mode.value=typeof curve==='string'?curve:'custom';
    const customParents=new Set();
    for (const key of Object.keys(profile.curves)) {
      for (let group=parent(key);group;group=parent(group)) customParents.add(group);
    }
    for (const [id,button] of buttons) {
      button.setAttribute('aria-pressed',id===current);
      button.classList.toggle('has-curve',!!profile.curves[id]);
      button.classList.toggle('has-children',!expanded.has(id)&&customParents.has(id));
    }
    $('channel-title').textContent=(current.includes('.')?rows.get(parent(current))+' · ':'')+rows.get(current);
    $('channel-title').title=$('channel-title').textContent;
    graph.replaceChildren();
    for (let i=0;i<5;i++) {
      const x=16+i*82,y=16+i*42;
      svg('path',{d:'M'+x+' 16V184 M16 '+y+'H344',stroke:'var(--line)','stroke-width':.8});
    }
    const compare=$('compare-curves').checked;
    if (compare) {
      const seen=new Set([curve]);
      for (const [id,c] of [['',profile.easing],...Object.entries(profile.curves)]) {
        if (seen.has(c)||!rows.has(id)) continue;
        seen.add(c);
        svg('path',{d:path(c),fill:'none',stroke:id?'#aa87e6':'#40beae','stroke-width':1.5,'stroke-dasharray':'4 3',opacity:.8});
        if (seen.size>32) break;
      }
    }
    svg('path',{d:path(curve)+' L344 184H16Z',fill:'currentColor',opacity:.08});
    svg('path',{d:path(curve),fill:'none',stroke:'currentColor','stroke-width':2.3});
    head=svg('line',{y1:9,y2:190,stroke:'var(--text)',opacity:.5,'pointer-events':'none'});
    knob=svg('circle',{r:4.5,fill:'var(--text)','pointer-events':'none'});
    const pos=nodes.map(toGraph);
    for(let i=0;i<pos.length-1;i+=3)
      svg('path',{d:'M'+pos[i]+'L'+pos[i+1]+' M'+pos[i+2]+'L'+pos[i+3],stroke:'var(--muted)','stroke-dasharray':'3 2'});
    pos.forEach(([cx,cy],i)=>{
      if (!i || i===pos.length-1) return;
      if (i===chosen) svg('circle',{cx,cy,r:9,stroke:'var(--text)',fill:'none','pointer-events':'none'});
      svg('circle',{cx,cy,r:i%3?5:6,class:i%3?'knot':'knot anchor','data-index':i});
    });
    fields.forEach((field,k)=>{
      if (field!==document.activeElement) field.value=+(nodes[chosen][k]*100).toFixed(2);
    });
    $('time-remove').disabled=chosen%3!==0;
    $('time-add').disabled=nodes.length>=97;
    $('time-paste').disabled=!clipboard;
    $('curve-reset').textContent=current?tr('Hériter','Inherit'):tr('Linéaire','Linear');
    $('curve-reset').disabled=!!current&&!profile.curves[current];
    context.redraw?.(profile);
    seek(time);
  }
  function write(value) {
    if (value!==undefined && !validEase(value)) return;
    if (!current) profile.easing=value??'linear';
    else if (value===undefined) delete profile.curves[current];
    else profile.curves[current]=value;
    draw();
  }
  const point=e=>{
    const {x,y}=new DOMPoint(e.clientX,e.clientY).matrixTransform(graph.getScreenCTM().inverse());
    return [clamp((x-16)/328,0,1),clamp((184-y)/168,0,1)];
  };
  function add(t,y) {
    const result=insertTimeKey(active(),t,y);
    if (!result) return false;
    chosen=result.index;write(result.curve);return true;
  }
  $('time-add').onclick=()=>{
    pause();
    if (add(time)) return;
    const p=points(active());
    let j=0;
    for (let i=3;i<p.length-1;i+=3) if (p[i+3][0]-p[i][0]>p[j+3][0]-p[j][0]) j=i;
    add((p[j][0]+p[j+3][0])/2);
  };
  $('time-remove').onclick=()=>{
    const p=points(active());
    if (chosen%3===0) {p.splice(chosen-1,3);chosen=1;write(pack(p));}
  };
  graph.ondblclick=e=>{ if (!e.target.dataset.index) {pause();add(...point(e));} };
  graph.onpointerdown=e=>{
    if (e.button!==0) return;
    pause();
    const i=Number(e.target.dataset.index);
    drag={pointer:e.pointerId,i};
    if (i) { chosen=i; draw(); } else seek(point(e)[0]);
    graph.setPointerCapture(e.pointerId);
    e.preventDefault();
  };
  graph.onpointermove=e=>{
    if (drag?.pointer!==e.pointerId||!graph.hasPointerCapture(e.pointerId)) return;
    const [x,y]=point(e);
    if (!drag.i) return seek(x);
    const nodes=points(active());
    moveTimeKey(nodes,chosen,x,y);
    write(pack(nodes));
  };
  graph.onlostpointercapture=()=>{drag=null;};
  for (const field of fields) {
    field.oninput=()=>{
      if (!fields.every(f=>Number.isFinite(f.valueAsNumber))) return;
      const nodes=points(active());
      moveTimeKey(nodes,chosen,...fields.map(f=>f.valueAsNumber/100));
      write(pack(nodes));
    };
    field.onblur=()=>{field.value=+(points(active())[chosen][fields.indexOf(field)]*100).toFixed(2);};
  }
  $('curve-reset').onclick=()=>{chosen=1;write();};
  mode.onchange=()=>{chosen=1;write(mode.value==='custom'?[.25,.1,.25,1]:mode.value);};
  $('time-copy').onclick=()=>{clipboard=active();$('time-paste').disabled=false;};
  $('time-paste').onclick=()=>{chosen=1;write(clipboard);};
  $('compare-curves').onchange=draw;
  function seek(t) {
    time=t;
    scrub.value=Math.round(t*1000);
    const at=timingAt(profile,t), y=at(current);
    head.setAttribute('x1',16+t*328);head.setAttribute('x2',16+t*328);
    knob.setAttribute('cx',16+t*328);knob.setAttribute('cy',184-y*168);
    const {first,last}=context;
    const n=first+Math.round(t*(last-first));
    $('curve-points').value=(first?tr('Image ','Frame ')+n:'')+' · '+Math.round(100*y)+' %';
    context.preview?.(t,at);
  }
  function pause() {
    playing=false;
    cancelAnimationFrame(timer);
    play.textContent='▶';play.title=tr('Lire','Play');
    play.setAttribute('aria-label',play.title);
  }
  function release() {
    pause();
    context=null;
    buttons.clear();
    list.replaceChildren();
    graph.replaceChildren();
  }
  function tick(now) {
    if (!playing) return;
    if (now-previous>=32) {
      seek((time+Math.min(100,now-previous)/2400)%1);
      previous=now;
    }
    timer=requestAnimationFrame(tick);
  }
  scrub.oninput=()=>{pause();seek(Number(scrub.value)/1000);};
  play.onclick=()=>{
    if (playing) return pause();
    playing=true;previous=performance.now();play.textContent='Ⅱ';play.title='Pause';
    play.setAttribute('aria-label',play.title);
    timer=requestAnimationFrame(tick);
  };
  function load(data,options) {
    pause();
    context=options;
    profile={easing:data?.easing??'linear',curves:{...data?.curves}};
    current='';chosen=1;time=.5;drag=null;
    expanded.clear();
    for (const id of ['position','scale','color','filters']) expanded.add(id);
    tree();list.scrollTop=0;draw();
    if (!matchMedia('(prefers-reduced-motion: reduce)').matches && !options.effectsOnly) play.onclick();
  }
  function value() {
    return Object.keys(profile.curves).length?{...profile,curves:{...profile.curves}}:{easing:profile.easing};
  }
  function tune(data,startFx,finishFx,last,preview,done,first) {
    const dialog=$('timing-dialog');
    $('timing-slot').append(panel);
    load(data,{effectsOnly:true,fx:true,startFx,finishFx,first,last,preview});
    $('timing-apply').onclick=()=>dialog.close('apply');
    $('timing-cancel').onclick=()=>dialog.close('cancel');
    dialog.returnValue='';
    dialog.onclose=()=>{
      release();
      dialog.onclose=null;
      $('timing-home').prepend(panel);
      done(dialog.returnValue==='apply'?value():null);
    };
    dialog.showModal();
  }
  return {load,value,pause,release,tune,repaint:draw,refresh:options=>{Object.assign(context,options);tree();draw();},seek};
}
