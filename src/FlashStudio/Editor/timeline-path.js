import { timingAt, pathPoint, pathSampler, splitSegment } from './timeline-motion.js';
import { geometry } from './timeline-curves.js';

const clamp = v => Math.round(Math.max(-1073741824, Math.min(1073741823, v)));

export function movePoint(path, index, dx, dy, align) {
  const next = path.slice();
  const shift = i => next[i] = [clamp(path[i][0]+dx), clamp(path[i][1]+dy)];
  shift(index);
  if (index%3 === 0) {
    // Preserve the tangents on both sides of an anchor.
    if (path[index-1]) shift(index-1);
    if (path[index+1]) shift(index+1);
  } else if (align) {
    const center = Math.round(index/3)*3, other = center*2-index;
    if (path[other]) next[other] = path[center].map((v,k) => clamp(2*v-next[index][k]));
  }
  return next;
}

export function splitNear(path, x, y) {
  // Find the closest parameter on the picked segment, then subdivide exactly.
  const distance = (i,t) => {
    const u = 1-t;
    const at = k => u*u*u*path[i][k] + 3*u*u*t*path[i+1][k] + 3*u*t*t*path[i+2][k] + t*t*t*path[i+3][k];
    return (at(0)-x)**2 + (at(1)-y)**2;
  };
  let best = Infinity, segment = 0, t = 0;
  for (let i=0; i+3<path.length; i+=3) {
    for (let n=0; n<=32; n++) {
      const d = distance(i,n/32);
      if (d<best) { best=d; segment=i; t=n/32; }
    }
  }
  let lo = Math.max(.001,t-1/32), hi = Math.min(.999,t+1/32);
  for (let i=0; i<24; i++) {
    const a = (2*lo+hi)/3, b = (lo+2*hi)/3;
    if (distance(segment,a) < distance(segment,b)) hi=b;
    else lo=a;
  }
  return { path:splitSegment(path, segment, (lo+hi)/2), index:segment+3 };
}

export function poseSampler(guide) {
  const sample = pathSampler(guide.path);
  return t => pathPoint(sample,timingAt(guide,t)).map(clamp);
}

export function pathHandles(root, guide, scale, selected) {
  const points = guide.path;
  const draw = (tag, attrs) => {
    const node = document.createElementNS(root.namespaceURI,tag);
    for (const [k,v] of Object.entries(attrs)) node.setAttribute(k,v);
    root.append(node);
  };
  const stroke = {'vector-effect':'non-scaling-stroke'};
  draw('path',{...stroke,d:geometry(points),stroke:'#ff9045','stroke-width':2});
  const sample = poseSampler(guide);
  // Different timing on X and Y can take the artwork off the drawn guide.
  if (guide.curves?.['position.x'] || guide.curves?.['position.y']) {
    const trace=Array.from({length:65},(_,n)=>sample(n/64));
    draw('path',{...stroke,d:'M'+trace.join('L'),stroke:'#42d9c0','stroke-width':1.7,
      'stroke-dasharray':'4 3','pointer-events':'none'});
  }
  for (let i=1;i<16;i++) {
    const [cx,cy] = sample(i/16);
    draw('circle',{cx,cy,r:2.4/scale,fill:'white',stroke:'#402210',...stroke});
  }
  draw('path',{...stroke,d:geometry(points),stroke:'transparent','stroke-width':14,'data-trace':'','pointer-events':'stroke'});
  for (let i=0;i<points.length-1;i+=3)
    draw('path',{...stroke,d:'M'+points[i]+'L'+points[i+1]+' M'+points[i+2]+'L'+points[i+3],
      stroke:'#ffbf88','stroke-width':1.4,'stroke-dasharray':'4 3'});
  points.forEach(([cx,cy],i) => {
    const anchor = i%3 === 0;
    const attrs = {...stroke,stroke:anchor ? '#032824' : '#582004','stroke-width':1.6,
      'data-knot':i,'pointer-events':'all',fill:anchor ? '#62ead6' : '#ffa261'};
    if (i===selected) draw('circle',{...stroke,cx,cy,r:10/scale,stroke:'white','stroke-width':1.8});
    if (anchor) draw('rect',{...attrs,x:cx-6/scale,y:cy-6/scale,width:12/scale,height:12/scale,rx:1.6/scale});
    else draw('circle',{...attrs,cx,cy,r:5/scale});
  });
}
