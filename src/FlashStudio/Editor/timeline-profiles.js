import { validGuide } from './timeline-curves.js';
import { timingAt, rotate, interpolate, pathSampler, validCurves, validEase } from './timeline-motion.js';
import { emptyEffects, effectSampler } from './timeline-effects.js';

export function destinationMatrix(start,target,rotation,turn,scale,scaleY,existing) {
  const basis=existing?target:start.matrix;
  return rotate(basis.map((v,i)=>v*(i<2?scale:scaleY)),rotation-(existing?turn:0));
}

// SWF stores the sampled keys. A local profile can refine a span again, but
// only if it still describes the actual keys of the file at this path.
export function validProfile(p) {
  if (!p || !Number.isInteger(p.last) || p.last>65535 || !Number.isFinite(p.at) || p.at<0 || p.at>1) return false;
  if (!p.guide) return validEase(p.easing) && validCurves(p.curves);
  if (p.skew!=null && (!Array.isArray(p.skew) || p.skew.length!==2 ||
      !p.skew.every(v=>Number.isFinite(v) && Math.abs(v)<=360))) return false;
  return validGuide(p.guide) && p.morph===false && typeof p.effects==='boolean' &&
    [p.scale,p.scaleY].every(v=>Number.isFinite(v) && v>=0 && v<=100) &&
    [p.turn,p.rotation].every(v=>Number.isFinite(v) && Math.abs(v)<=36000) &&
    (p.end===null || Number.isInteger(p.end)) &&
    Array.isArray(p.target) && p.target.length===4 && p.target.every(Number.isFinite);
}

export function matchesProfile(profile,first,read) {
  const {guide,last,at,rotation,turn,scale,scaleY,end,target}=profile;
  const start=read(first), finish=read(last);
  if (!start || !finish || last<=first || start.character!==finish.character) return false;
  const sample=guide && pathSampler(guide.path);
  const to=guide && {x:guide.path.at(-1)[0],y:guide.path.at(-1)[1],
    matrix:destinationMatrix(start,target,rotation,turn,scale,scaleY,end===last)};
  const fx=(!guide || profile.effects) && effectSampler(start.effects,finish.effects,at);
  for (let n=first;n<=last;n++) {
    const pose=read(n);
    if (!pose || pose.character!==start.character) return false;
    const t=(n-first)/(last-first), progress=timingAt(guide??profile,t);
    if (guide) {
      const expected=interpolate(start,to,rotation,t,guide.easing,sample,progress,profile.skew);
      if (expected.x!==pose.x || expected.y!==pose.y ||
          expected.matrix.some((v,i)=>Math.abs(v-pose.matrix[i])>1/65536)) return false;
    }
    if (fx) {
      const expected=fx(progress(''),t,progress), actual={...emptyEffects,...pose.effects};
      if (expected.blend!==actual.blend || expected.filters!==actual.filters ||
          expected.color.some((v,i)=>v!==actual.color[i])) return false;
    }
  }
  return true;
}
