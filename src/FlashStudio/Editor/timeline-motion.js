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
export function ease(fraction, easing) {
  if (Array.isArray(easing)) {
    if (fraction <= 0 || fraction >= 1) return fraction;
    const [x1, y1, x2, y2] = easing;
    let low = 0, high = 1;
    for (let i = 0; i < 24; ++i) {
      const t = (low + high) / 2;
      const x = cubic(0, x1, x2, 1, t);
      if (x === fraction) return cubic(0, y1, y2, 1, t);
      if (x < fraction) low = t;
      else high = t;
    }
    return cubic(0, y1, y2, 1, (low + high) / 2);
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

export function interpolate(start, end, turn, fraction, easing, sample) {
  if (fraction <= 0) return start;
  if (fraction >= 1) return end;
  const t = ease(fraction, easing);
  const mix = (a, b) => a + (b - a) * t;
  const basis = rotate(end.matrix, -turn);
  const matrix = rotate(start.matrix.map((value, i) => mix(value, basis[i])), t * turn);
  const [x,y] = sample ? sample(t) : [mix(start.x, end.x), mix(start.y, end.y)];
  return { x: Math.round(x), y: Math.round(y), matrix };
}

// A move tag inherits fields from the preceding key. Reordering keys past
// one another would change the target of an update or a removal.
export function keyDestination(keys, from, to) {
  if (keys.some(([n]) => n !== from && n >= Math.min(from, to) && n <= Math.max(from, to))) return false;
  return true;
}
