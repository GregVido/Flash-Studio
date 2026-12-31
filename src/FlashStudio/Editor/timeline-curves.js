import { ease, pathSampler, splitSegment } from './timeline-motion.js';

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
const presets = {
  linear:[1/3,1/3,2/3,2/3], in:[1/3,0,2/3,1/3], out:[1/3,2/3,2/3,1], smooth:[1/3,0,2/3,1]
};
export const validGuide = g => g && Array.isArray(g.path) && g.path.length >= 4 &&
  (g.span == null || (Array.isArray(g.span) && g.span.length===2 && g.span.every(Number.isInteger) &&
    g.span[0] >= 1 && g.span[1] <= 65535 && g.span[0] < g.span[1])) &&
  g.path.length <= 97 && g.path.length % 3 === 1 &&
  g.path.every(p => Array.isArray(p) && p.length === 2 && p.every(v => Number.isFinite(v) && Math.abs(v) <= 1073741824)) &&
  ((typeof g.easing === 'string' && Object.hasOwn(presets, g.easing)) || (Array.isArray(g.easing) && g.easing.length === 4 &&
    g.easing.every(v => Number.isFinite(v) && v >= 0 && v <= 1)));

export function curveEditor() {
  const board = $('path-graph'), graph = $('time-graph'), mode = $('easing');
  let points, control, drag, scale, ox, oy, timer, dot, sample, chosen, anchor;
  const easing = () => mode.value === 'custom' ? control : mode.value;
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
  function draw(target, nodes, spatial) {
    target.replaceChildren();
    for (let i=0; i<nodes.length-1; i+=3)
      svg(target,'path',{d:'M'+nodes[i]+' L'+nodes[i+1]+' M'+nodes[i+2]+' L'+nodes[i+3],stroke:'var(--muted)','stroke-dasharray':'4 3',fill:'none'});
    svg(target,'path',{d:geometry(nodes),fill:'none',stroke:'currentColor','stroke-width':2});
    if (spatial) {
      sample = pathSampler(points);
      for (let n=1; n<12; ++n) {
        const [cx,cy] = toBoard(sample(ease(n/12,easing())));
        svg(target,'circle',{cx,cy,r:2.2,fill:'var(--text)'});
      }
      dot = svg(target,'circle',{cx:nodes[0][0],cy:nodes[0][1],r:6,fill:'#51d3ba','pointer-events':'none'});
    }
    nodes.forEach(([cx,cy],i) => {
      if (!i || (!spatial && i===3)) return;
      if (spatial && i === anchor)
        svg(target,'circle',{cx,cy,r:10,stroke:'#43b9a2',fill:'none','pointer-events':'none'});
      svg(target,'circle',{cx,cy,r:6,class:i%3 ? 'knot' : 'knot anchor','data-index':i});
    });
  }
  function paint() {
    const c = mode.value === 'custom' ? control : presets[mode.value];
    draw(graph, [[16,116],[16+c[0]*328,116-c[1]*102],[16+c[2]*328,116-c[3]*102],[344,14]], false);
    draw(board,points.map(toBoard),true);
    $('curve-points').value = c.map(n=>n.toFixed(2)).join('  ·  ');
    $('path-add').disabled = points.length >= 97;
    $('path-remove').disabled = !anchor;
  }
  function animate(now) {
    const [x,y] = toBoard(sample(ease((now % 2400)/2400,easing())));
    dot.setAttribute('cx',x);
    dot.setAttribute('cy',y);
    timer = requestAnimationFrame(animate);
  }
  for (const target of [board, graph]) {
    target.onpointerdown = e => {
      const i = Number(e.target.dataset.index);
      if (!i || e.button !== 0) return;
      if (target === graph) {
        if (mode.value !== 'custom') control = [...presets[mode.value]];
        mode.value = 'custom';
      } else {
        chosen = Math.min(points.length-4, Math.floor((i-1)/3)*3);
        anchor = points.length === 4 ? 0 : clamp(Math.round(i/3)*3, 3, points.length-4);
        paint();
      }
      drag = {target,i};
      target.setPointerCapture(e.pointerId);
      e.preventDefault();
    };
    target.onpointermove = e => {
      if (drag?.target !== target || !target.hasPointerCapture(e.pointerId)) return;
      const {x,y} = new DOMPoint(e.clientX,e.clientY).matrixTransform(target.getScreenCTM().inverse());
      const i = drag.i;
      if (target === graph) {
        control[2*i-2] = clamp((x-16)/328,0,1);
        control[2*i-1] = clamp((116-y)/102,0,1);
      } else {
        const next = point((clamp(x,8,352)-ox)/scale,(clamp(y,8,176)-oy)/scale);
        if (i%3===0) {
          for (const j of [i-1,i+1]) if (points[j])
            points[j] = point(...points[j].map((v,k)=>v+next[k]-points[i][k]));
        } else if (e.shiftKey) {
          const center = Math.round(i/3)*3, other = 2*center-i;
          if (points[other]) points[other] = point(...points[center].map((v,k)=>2*v-next[k]));
        }
        points[i] = next;
        syncEnd();
      }
      paint();
    };
    target.onlostpointercapture = () => {drag = null;};
  }
  function syncEnd() {
    $('end-x').value = points.at(-1)[0]/20;
    $('end-y').value = points.at(-1)[1]/20;
  }
  $('path-add').onclick = () => {
    points = splitSegment(points, chosen);
    chosen += 3;
    anchor = chosen;
    paint();
  };
  $('path-remove').onclick = () => {
    if (!anchor) return;
    points.splice(anchor-1,3);
    chosen = anchor-3;
    anchor = Math.min(anchor, points.length-4);
    fit();
    paint();
  };
  $('path-reset').onclick = () => {points = line(points[0],end()); chosen=anchor=0; fit(); paint();};
  for (const id of ['end-x','end-y']) $(id).onchange = $(id).oninput = () => {
    if (points.length === 4 && points.every((p,i) => i===0 || i===3 ||
        p.every((v,k)=>Math.abs(v-points[0][k]-(points[3][k]-points[0][k])*i/3)<.01)))
      points = line(points[0],end());
    else points[points.length-1] = end();
    fit();
    paint();
  };
  $('curve-reset').onclick = () => {mode.value = 'linear'; paint();};
  mode.onchange = paint;
  $('motion').addEventListener('close',()=>cancelAnimationFrame(timer));
  return {
    load(start, guide, guideOnly) {
      const a = guideOnly && guide ? guide.path[0] : [start.x,start.y];
      chosen = 0;
      $('motion').classList.toggle('guide-only',guideOnly);
      $('delete-guide').hidden = !(guideOnly && guide);
      $('keep-guide').checked = !!guide;
      control = Array.isArray(guide?.easing) ? [...guide.easing] : [.25,.1,.25,1];
      mode.value = Array.isArray(guide?.easing) ? 'custom' : guide?.easing ?? 'linear';
      points = guide ? guide.path.map(p => p.map((v,k)=>clamp(a[k]+v-guide.path[0][k], -1073741824, 1073741823))) : line(a,end());
      anchor = points.length > 4 ? 3 : 0;
      syncEnd();
      fit();
      paint();
      cancelAnimationFrame(timer);
      if (!matchMedia('(prefers-reduced-motion: reduce)').matches) timer = requestAnimationFrame(animate);
    },
    value: () => ({path: points.map(p=>[...p]), easing:easing()}),
  };
}
