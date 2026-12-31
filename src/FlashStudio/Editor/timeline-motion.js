// Linear interpolation of matrix coefficients collapses a half-turn to a point.
// Interpolate in the rotating basis instead, retaining reflection and shear.
export function angleBetween(a, b) {
  const turn = Math.atan2(b[1], b[0]) - Math.atan2(a[1], a[0]);
  return Math.atan2(Math.sin(turn), Math.cos(turn)) * 180 / Math.PI;
}

export function rotate(matrix, degrees, scale = 1) {
  const r = degrees * Math.PI / 180;
  const cos = Math.cos(r) * scale, sin = Math.sin(r) * scale;
  const [a, b, c, d] = matrix;
  return [a * cos - b * sin, a * sin + b * cos, c * cos - d * sin, c * sin + d * cos];
}

const cubic = (a, b, c, d, t) => {
  if (a === b && b === c && c === d) return a;
  const u = 1 - t;
  return u*u*u*a + 3*u*u*t*b + 3*u*t*t*c + t*t*t*d;
};

// The X axis is elapsed time, not the cubic parameter. Solve the monotone
// time equation before evaluating the Y (progress) axis.
export const presets = {
  linear:[1/3,1/3,2/3,2/3], in:[1/3,0,2/3,1/3], out:[1/3,2/3,2/3,1], smooth:[1/3,0,2/3,1]
};

// Endpoints (0,0) and (1,1) are implicit. Each additional segment stores
// one interior key and two handles. Handle times may cross within a segment.
export function validEase(curve) {
  if (typeof curve==='string') return Object.hasOwn(presets,curve);
  if (!Array.isArray(curve) || curve.length>190 || curve.length%6!==4 ||
      !curve.every(v=>Number.isFinite(v) && v>=0 && v<=1)) return false;
  for (let i=0;i<curve.length;i+=6) {
    const a=curve[i-2]??0, b=curve[i+4]??1;
    if (b-a<.0001 || curve[i]<a || curve[i]>b || curve[i+2]<a || curve[i+2]>b) return false;
  }
  return true;
}

export function validCurves(curves) {
  if (curves===undefined) return true;
  return curves!==null && typeof curves==='object' && !Array.isArray(curves) &&
    Object.keys(curves).length<=4096 && Object.entries(curves).every(([k,c])=>
      /^(position|rotation|scale|skew|color|filters|morph)(\.[a-zA-Z0-9-]{1,20}){0,3}$/.test(k) && validEase(c));
}

export function curveFor({easing,curves},key) {
  while (key && curves) {
    if (Object.hasOwn(curves,key)) return curves[key];
    key=key.slice(0,Math.max(0,key.lastIndexOf('.')));
  }
  return easing;
}

// Share one solve per distinct curve per frame, even for long filter stacks.
export function timingAt(profile,t) {
  const common=ease(t,profile.easing);
  if (!profile.curves) return ()=>common;
  const values=new Map([[profile.easing,common]]);
  return key=>{
    const curve=curveFor(profile,key);
    if (!values.has(curve)) values.set(curve,ease(t,curve));
    return values.get(curve);
  };
}

export function ease(fraction, easing) {
  if (Array.isArray(easing)) {
    if (fraction <= 0 || fraction >= 1) return fraction;
    let i=0;
    while (i+4<easing.length && fraction>easing[i+4]) i+=6;
    const x0=easing[i-2]??0, x3=easing[i+4]??1, y0=easing[i-1]??0, y3=easing[i+5]??1;
    if (fraction===x3) return y3;
    let low = 0, high = 1;
    for (let j = 0; j < 26; ++j) {
      const t = (low + high) / 2;
      const x = cubic(x0, easing[i], easing[i+2], x3, t);
      if (x === fraction) { low=high=t; break; }
      if (x < fraction) low = t;
      else high = t;
    }
    return cubic(y0, easing[i+1], easing[i+3], y3, (low + high) / 2);
  }
  return easing === 'in' ? fraction ** 2 : easing === 'out' ? 1 - (1 - fraction) ** 2 :
    easing === 'smooth' ? fraction * fraction * (3 - 2 * fraction) : fraction;
}

export function splitSegment(points, index, t = .5) {
  const midpoint = (a, b) => [a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t];
  const [a,b,c,d] = points.slice(index, index + 4);
  const p = midpoint(a,b), q = midpoint(b,c), r = midpoint(c,d);
  const u = midpoint(p,q), v = midpoint(q,r);
  return [...points.slice(0, index + 1), p, u, midpoint(u,v), v, r, ...points.slice(index + 3)];
}

// Tabulate arc length once per edit so a linear tween runs at a steady
// speed even when knots are unevenly spaced.
export function pathSampler(points) {
  const ends = [0];
  let length = 0, prev = points[0];
  const at = (i,t) => [0,1].map(k => cubic(points[i][k], points[i+1][k], points[i+2][k], points[i+3][k], t));
  const resolution = 96;
  for (let i = 0; i + 3 < points.length; i += 3) {
    for (let j = 1; j <= resolution; ++j) {
      const p = at(i, j / resolution);
      length += Math.hypot(p[0] - prev[0], p[1] - prev[1]);
      ends.push(length);
      prev = p;
    }
  }
  return t => {
    if (!length || t <= 0) return points[0];
    if (t >= 1) return points.at(-1);
    const wanted = length * t;
    let lo = 0, hi = ends.length - 1;
    while (lo + 1 < hi) {
      const mid = (lo + hi) >>> 1;
      if (ends[mid] < wanted) lo = mid;
      else hi = mid;
    }
    const delta = (wanted - ends[lo]) / (ends[hi] - ends[lo]);
    return at(3 * Math.floor(lo / resolution), (lo % resolution + delta) / resolution);
  };
}

export function pathPoint(sample,progress) {
  const x=progress('position.x'), y=progress('position.y');
  return x===y ? sample(x) : [sample(x)[0],sample(y)[1]];
}

// Relative skew turns the two local axes independently. X skew tilts
// the vertical axis toward +X; Y skew tilts the horizontal axis toward +Y.
export function interpolate(start, end, turn, fraction, easing, sample, progress, skew) {
  if (fraction <= 0) return start;
  const tilt=skew && (skew[0] || skew[1]);
  if (fraction >= 1 && !tilt) return end;
  const at=progress ?? timingAt({easing},fraction);
  const mix = (a,b,t) => a+(b-a)*t;
  const basis = rotate(end.matrix, -turn);
  const sx=at('scale.x'), sy=at('scale.y');
  let matrix = fraction>=1 ? end.matrix :
    rotate(start.matrix.map((value,i)=>mix(value,basis[i],i<2?sx:sy)), at('rotation')*turn);
  if (tilt) {
    const [a,b]=rotate(matrix,skew[1]*at('skew.y'));
    const [,,c,d]=rotate(matrix,-skew[0]*at('skew.x'));
    matrix=[a,b,c,d];
  }
  if (fraction>=1) return {...end,matrix};
  const [x,y] = sample ? pathPoint(sample,at) :
    [mix(start.x,end.x,at('position.x')),mix(start.y,end.y,at('position.y'))];
  return { x: Math.round(x), y: Math.round(y), matrix };
}

// A move tag inherits fields from the preceding key. Reordering keys past
// one another would change the target of an update or a removal.
export function keyDestination(keys, from, to) {
  if (keys.some(([n]) => n !== from && n >= Math.min(from, to) && n <= Math.max(from, to))) return false;
  return true;
}
