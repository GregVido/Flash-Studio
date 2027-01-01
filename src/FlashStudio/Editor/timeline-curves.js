import { pathSampler, splitSegment, pathPoint, timingAt, validEase, validCurves } from './timeline-motion.js';
import { timingEditor } from './timeline-timing.js';

const $ = id => document.getElementById(id);
const clamp = (x, a, b) => Math.min(b, Math.max(a, x));
const point = (x,y) => [x,y].map(n => Math.round(clamp(n, -1073741824, 1073741823)));
const svg = (parent, name, attributes) => {
  const shape = document.createElementNS('http://www.w3.org/2000/svg', name);
  for (const [k,v] of Object.entries(attributes)) shape.setAttribute(k, v);
  parent.append(shape);
  return shape;
};
export const geometry = points => 'M' + points[0] + ' C' + points.slice(1).join(' ');
let previewId=0;
// Reuse the artwork in the stage SVG without cloning definitions or the
// instance's placement matrix. Both motion previews apply their own poses.
export function previewArtwork(source) {
  if (!source?.isConnected || !source.transform || !source.getBBox) return null;
  const box=source.getBBox(),transforms=source.transform.baseVal;
  const m=transforms.numberOfItems===1 ? transforms.getItem(0).matrix : null;
  if (!m || Math.abs(m.a*m.d-m.b*m.c)<=1e-8 || !box.width || !box.height) return null;
  if (!source.id) source.id='motion-object-'+(++previewId);
  const {a,b,c,d,e,f}=m.inverse();
  return {size:44/Math.max(box.width,box.height),
    use:{href:'#'+source.id,transform:'translate('+[-box.x-box.width/2,-box.y-box.height/2]+') matrix('+[a,b,c,d,e,f]+')'}};
}
export const validGuide = g => g && Array.isArray(g.path) && g.path.length >= 4 &&
  (g.span == null || (Array.isArray(g.span) && g.span.length===2 && g.span.every(Number.isInteger) &&
    g.span[0] >= 1 && g.span[1] <= 65535 && g.span[0] < g.span[1])) &&
  g.path.length <= 97 && g.path.length % 3 === 1 &&
  g.path.every(p => Array.isArray(p) && p.length === 2 && p.every(v => Number.isFinite(v) && Math.abs(v) <= 1073741824)) &&
  validEase(g.easing) && validCurves(g.curves);

export function curveEditor() {
  const board = $('path-graph'), timing=timingEditor();
  let points,drag,scale,ox,oy,dot,sample,chosen,anchor,preview,options,pose;
  const show=(t,at)=>{
    const [x,y]=toBoard(pathPoint(sample,at));
    dot.setAttribute('cx',x);
    dot.setAttribute('cy',y);
    if (preview) options.preview(preview,pose,t,at,x,y);
  };
  const toBoard = ([x,y]) => [x * scale + ox, y * scale + oy];
  const end = () => point($('end-x').valueAsNumber * 20 || 0, $('end-y').valueAsNumber * 20 || 0);
  function fit() {
    const x = points.map(p => p[0]), y = points.map(p => p[1]);
    const w = Math.max(...x) - Math.min(...x), h = Math.max(...y) - Math.min(...y);
    scale = Math.min(256 / Math.max(400,w), 116 / Math.max(160,h));
    ox = 180 - (Math.min(...x) + w/2)*scale;
    oy = 92 - (Math.min(...y) + h/2)*scale;
  }
  function line(a,b) {
    const between = t => a.map((v,k) => v + (b[k] - v)*t);
    return [a, between(1/3), between(2/3), b];
  }
  function paint() {
    const nodes=points.map(toBoard);
    board.replaceChildren();
    for (let i=0; i<nodes.length-1; i+=3)
      svg(board,'path',{d:'M'+nodes[i]+' L'+nodes[i+1]+' M'+nodes[i+2]+' L'+nodes[i+3],stroke:'var(--muted)','stroke-dasharray':'4 3',fill:'none'});
    svg(board,'path',{d:geometry(nodes),fill:'none',stroke:'currentColor','stroke-width':2});
    sample=pathSampler(points);
    const profile=timing.value();
    options.prepare?.({...profile,path:points},sample);
    const trail=Array.from({length:49},(_,n)=>toBoard(pathPoint(sample,timingAt(profile,n/48))));
    if (profile.curves?.['position.x'] || profile.curves?.['position.y'])
      svg(board,'path',{d:'M'+trail.join('L'),fill:'none',stroke:'#45c3ad','stroke-dasharray':'3 2'});
    for (let n=4;n<48;n+=4) {
      const [cx,cy]=trail[n];
      svg(board,'circle',{cx,cy,r:2.2,fill:'var(--text)'});
    }
    preview=null;
    const art=options.preview && previewArtwork(options.source);
    if (art) {
      const wrapper=svg(board,'g',{'pointer-events':'none'});
      preview=svg(wrapper,'g',{});
      pose=svg(preview,'g',{});
      svg(pose,'use',art.use);
      wrapper.dataset.size=art.size;
    }
    dot=svg(board,'circle',{r:preview?2:6,fill:'#51d3ba','pointer-events':'none'});
    nodes.forEach(([cx,cy],i) => {
      if (!i) return;
      if (i===anchor)
        svg(board,'circle',{cx,cy,r:10,stroke:'#43b9a2',fill:'none','pointer-events':'none'});
      svg(board,'circle',{cx,cy,r:6,class:i%3 ? 'knot' : 'knot anchor','data-index':i});
    });
    $('path-add').disabled=points.length>=97;
    $('path-remove').disabled=!anchor;
  }
  board.onpointerdown = e => {
    const i=Number(e.target.dataset.index);
    if (!i || e.button!==0) return;
    chosen=Math.min(points.length-4,Math.floor((i-1)/3)*3);
    anchor=points.length===4?0:clamp(Math.round(i/3)*3,3,points.length-4);
    drag=i;
    timing.repaint();
    board.setPointerCapture(e.pointerId);
    e.preventDefault();
  };
  board.onpointermove = e => {
    if (!drag || !board.hasPointerCapture(e.pointerId)) return;
    const {x,y}=new DOMPoint(e.clientX,e.clientY).matrixTransform(board.getScreenCTM().inverse());
    const i=drag;
    const next=point((clamp(x,8,352)-ox)/scale,(clamp(y,8,176)-oy)/scale);
    if (i%3===0) {
      for (const j of [i-1,i+1]) if (points[j])
        points[j]=point(...points[j].map((v,k)=>v+next[k]-points[i][k]));
    } else if (e.shiftKey) {
      const center=Math.round(i/3)*3, other=2*center-i;
      if (points[other]) points[other]=point(...points[center].map((v,k)=>2*v-next[k]));
    }
    points[i]=next;
    syncEnd();
    timing.repaint();
  };
  board.onlostpointercapture=()=>{drag=0;};
  function syncEnd() {
    $('end-x').value = points.at(-1)[0]/20;
    $('end-y').value = points.at(-1)[1]/20;
  }
  $('path-add').onclick = () => {
    points = splitSegment(points, chosen);
    chosen += 3;
    anchor = chosen;
    timing.repaint();
  };
  $('path-remove').onclick = () => {
    if (!anchor) return;
    points.splice(anchor-1,3);
    chosen = anchor-3;
    anchor = Math.min(anchor, points.length-4);
    fit();
    timing.repaint();
  };
  $('path-reset').onclick = () => {points = line(points[0],end()); chosen=anchor=0; fit(); timing.repaint();};
  for (const id of ['end-x','end-y']) $(id).onchange = $(id).oninput = () => {
    if (points.length === 4 && points.every((p,i) => i===0 || i===3 ||
        p.every((v,k)=>Math.abs(v-points[0][k]-(points[3][k]-points[0][k])*i/3)<.01)))
      points = line(points[0],end());
    else points[points.length-1] = end();
    fit();
    timing.repaint();
  };
  $('motion').addEventListener('close',()=>{
    timing.release();
    board.replaceChildren();
    preview=pose=options=null;
  });
  return {
    load(start,guide,guideOnly,config) {
      options=config;
      const a = guideOnly && guide ? guide.path[0] : [start.x,start.y];
      chosen = 0;
      $('motion').classList.toggle('guide-only',guideOnly);
      $('delete-guide').hidden = !(guideOnly && guide);
      $('keep-guide').checked = !!guide;
      points = guide ? guide.path.map(p => p.map((v,k)=>clamp(a[k]+v-guide.path[0][k], -1073741824, 1073741823))) : line(a,end());
      anchor = points.length > 4 ? 3 : 0;
      syncEnd();
      fit();
      timing.load(guide,{...config,guideOnly,redraw:paint,preview:show});
    },
    value: () => ({path: points.map(p=>[...p]), ...timing.value()}),
    refresh:timing.refresh, tune:timing.tune, pause:timing.pause, seek:timing.seek,
  };
}
