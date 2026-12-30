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

export function ease(fraction, easing) {
  return easing === 'in' ? fraction ** 2 : easing === 'out' ? 1 - (1 - fraction) ** 2 :
    easing === 'smooth' ? fraction * fraction * (3 - 2 * fraction) : fraction;
}

export function interpolate(start, end, turn, fraction, easing) {
  if (fraction <= 0) return start;
  if (fraction >= 1) return end;
  const t = ease(fraction, easing);
  const mix = (a, b) => a + (b - a) * t;
  const basis = rotate(end.matrix, -turn);
  const matrix = rotate(start.matrix.map((value, i) => mix(value, basis[i])), t * turn);
  return { x: Math.round(mix(start.x, end.x)), y: Math.round(mix(start.y, end.y)), matrix };
}

// A move tag inherits fields from the preceding key. Reordering keys past
// one another would change the target of an update or a removal.
export function keyDestination(keys, from, to) {
  if (keys.some(([n]) => n !== from && n >= Math.min(from, to) && n <= Math.max(from, to))) return false;
  return true;
}
