import { validGuide } from './timeline-curves.js';
import { timingAt, rotate, interpolate, pathSampler, pathPoint, validCurves, validEase } from './timeline-motion.js';
import { emptyEffects, effectSampler } from './timeline-effects.js';

export function destinationMatrix(start,target,rotation,turn,scale,scaleY,existing) {
  const basis=existing?target:start.matrix;
  return rotate(basis.map((v,i)=>v*(i<2?scale:scaleY)),rotation-(existing?turn:0));
}

// Follow the travelled path, including independent X/Y curves and reversals.
// Work before twip rounding. On a pause retain the incoming direction, or
// look ahead if the path starts at rest. A stationary path has no heading.
export function pathHeading(sample,guide,t) {
  const point=u=>pathPoint(sample,timingAt(guide,u));
  const direction=([x,y],[u,v])=>Math.hypot(u-x,v-y)>1e-8 ? Math.atan2(v-y,u-x)*180/Math.PI : null;
  const h=1/4096;
  const angle=direction(point(Math.max(0,t-h)),point(Math.min(1,t+h)));
  if (angle!==null) return angle;
  const here=point(t);
  for (const sign of [-1,1]) {
    const limit=sign<0?t:1-t;
    for (let step=h;limit>0;step*=2) {
      const other=point(t+sign*Math.min(limit,step));
      const found=sign<0?direction(other,here):direction(here,other);
      if (found!==null) return found;
      if (step>=limit) break;
    }
  }
  return null;
}

const validBasis=m=>Array.isArray(m) && m.length===4 && m.every(Number.isFinite);

// The first stored key already faces the tangent. Keep the unaligned basis
// so refinements, changing the offset and disabling orientation are reversible.
export function motionSampler(start,profile,sample=pathSampler(profile.guide.path)) {
  const {guide,last,rotation,turn,scale,scaleY,end,target,skew,orient,offset=0}=profile;
  const base=orient && profile.basis ? {...start,matrix:profile.basis} : start;
  const finish={x:guide.path.at(-1)[0],y:guide.path.at(-1)[1],
    matrix:destinationMatrix(base,target,rotation,turn,scale,scaleY,end===last)};
  const [a,b,c,d]=base.matrix;
  const facing=(a||b?Math.atan2(b,a):Math.atan2(-c,d))*180/Math.PI;
  const moving=orient && guide.path.some(([x,y])=>x!==base.x || y!==base.y);
  return (t,progress=timingAt(guide,t))=>{
    const pose=interpolate(base,finish,rotation,t,guide.easing,sample,progress,skew);
    const heading=moving ? pathHeading(sample,guide,t) : null;
    return heading===null ? pose : {...pose,matrix:rotate(pose.matrix,heading-facing+offset)};
  };
}

// SWF stores the sampled keys. A local profile can refine a span again, but
// only if it still describes the actual keys of the file at this path.
export function validProfile(p) {
  if (!p || !Number.isInteger(p.last) || p.last>65535 || !Number.isFinite(p.at) || p.at<0 || p.at>1) return false;
  if (!p.guide) return validEase(p.easing) && validCurves(p.curves);
  if (p.skew!=null && (!Array.isArray(p.skew) || p.skew.length!==2 ||
      !p.skew.every(v=>Number.isFinite(v) && Math.abs(v)<=360))) return false;
  if (p.orient!=null && typeof p.orient!=='boolean') return false;
  if (p.orient && (!validBasis(p.basis) || !Number.isFinite(p.offset) || Math.abs(p.offset)>360)) return false;
  return validGuide(p.guide) && p.morph===false && typeof p.effects==='boolean' &&
    [p.scale,p.scaleY].every(v=>Number.isFinite(v) && v>=0 && v<=100) &&
    [p.turn,p.rotation].every(v=>Number.isFinite(v) && Math.abs(v)<=36000) &&
    (p.end===null || Number.isInteger(p.end)) &&
    validBasis(p.target);
}

export function matchesProfile(profile,first,read) {
  const {guide,last,at}=profile;
  const start=read(first), finish=read(last);
  if (!start || !finish || last<=first || start.character!==finish.character) return false;
  if (guide && (guide.path[0][0]!==start.x || guide.path[0][1]!==start.y)) return false;
  const sample=guide && motionSampler(start,profile);
  const fx=(!guide || profile.effects) && effectSampler(start.effects,finish.effects,at);
  for (let n=first;n<=last;n++) {
    const pose=read(n);
    if (!pose || pose.character!==start.character) return false;
    const t=(n-first)/(last-first), progress=timingAt(guide??profile,t);
    if (guide) {
      const expected=sample(t,progress);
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
