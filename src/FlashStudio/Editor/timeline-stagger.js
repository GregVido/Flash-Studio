import { attachEnd, placePreset } from './timeline-presets.js';
import { motionSampler } from './timeline-profiles.js';
import { timingAt, pathSampler, pathPoint } from './timeline-motion.js';
import { effectSampler, emptyEffects } from './timeline-effects.js';

// Map output frames back to the original samples. Reversing the time index
// also reverses asymmetric easing, path orientation and discrete FX switches.
export function motionPlayback(length,{mode='once',cycles=1,reverse=false}={}) {
  if (!Number.isInteger(length) || length<2 || !['once','loop','pingpong'].includes(mode)) return null;
  if (mode==='once') cycles=1;
  const turn=length-1, back=mode==='pingpong';
  const frames=back ? 1+2*turn*cycles : length*cycles;
  if (!Number.isInteger(cycles) || cycles<1 || frames>65535) return null;
  return {length,frames,reverse,index(frame) {
    // Both endpoints belong to the cycle. Share each turnaround once.
    const n=back ? turn-Math.abs(turn-frame%(2*turn)) : frame%length;
    return reverse ? turn-n : n;
  }};
}

// A portable sequence has no start frame or target layers. Consecutive
// steps share their joining key, including after a hold.
export function sequenceTiming(steps,playback) {
  let length=1;
  const spans=[];
  for (const step of steps) {
    const clock=motionPlayback(step.length,step);
    const pause=step.pause??0;
    if (!clock || !Number.isInteger(pause) || pause<0) return null;
    spans.push({...step,pause,clock,offset:length-1});
    // Hold the final sample after all local cycles, before global playback.
    length+=clock.frames-1+pause;
  }
  const timing=motionPlayback(length,playback);
  return timing && {timing,spans};
}

// Items arrive in visible layer order. A stable sort preserves this order for
// equal registration coordinates.
export function motionSchedule(items,first,steps,gap,order,playback) {
  const sequence=sequenceTiming(steps,playback);
  if (!sequence || !items.length || ![first,gap].every(Number.isInteger) || first<1 || gap<0) return null;
  const {timing,spans}=sequence;
  const last=first+timing.frames-1+gap*(items.length-1);
  if (last>65535) return null;
  const sorted=items.slice();
  if (order==='reverse') sorted.reverse();
  const axis={right:'x',left:'x',down:'y',up:'y'}[order];
  if (axis) {
    const sign=order==='left'||order==='up'?-1:1;
    sorted.sort((a,b)=>sign*(a[axis]-b[axis]));
  }
  const rows=sorted.map((item,i)=>{
    const start=first+i*gap;
    return {item,start,end:start+timing.frames-1};
  });
  return {first,last,rows,timing,spans};
}

function prepareStep(step,first,entry,prior) {
  const {preset,withEffects,length,clock}=step;
  const {pose,style}=entry;
  // Retracing an adjacent step can restore even a fully collapsed axis,
  // an absolute filter stack or a discontinuous rotation at a shared key.
  if (prior && prior.preset===preset && prior.withEffects===withEffects &&
      prior.endsAtOne===clock.reverse) return prior.curve;

  // A standalone reversal plays the original samples in reverse. Inside
  // a chain, align the end of a relative path with the preceding pose.
  const anchored=prior && clock.reverse;
  const base=anchored ? {x:0,y:0,matrix:[1,0,0,1]} : pose;
  const draft=placePreset(preset,first,base,first+length-1,withEffects);
  if (!draft) return null;
  const {finish,...properties}=draft;
  const profile={...properties,morph:false,linked:false,effects:!!finish,
    basis:draft.orient?base.matrix:undefined};
  const path=pathSampler(profile.guide.path);
  const sample=motionSampler(base,profile,path);
  const end=anchored && sample(1);
  const align=anchored && attachEnd(end.matrix,pose.matrix);
  if (anchored && !align) return null;
  // A new preset only supplies an absolute FX target. Keep the join's FX
  // and run the transition towards that target with reversed timing.
  const appearance=finish && (anchored ? effectSampler(finish,style,profile.at) :
    effectSampler(style,finish,profile.at));
  const position=t=>{
    const [x,y]=pathPoint(path,timingAt(profile.guide,t));
    return anchored ? [pose.x+x-end.x,pose.y+y-end.y] : [x,y];
  };
  return {profile,position,at(t) {
    if (prior && t===(anchored?1:0)) return entry;
    const progress=timingAt(profile.guide,t),p=sample(t,progress);
    return {pose:anchored ? {x:pose.x+p.x-end.x,y:pose.y+p.y-end.y,matrix:align(p.matrix)} : p,
      style:appearance?appearance(progress(''),t,progress):style,endpoint:t===0 || t===1};
  }};
}

// Compile relative paths against the previous *sampled* endpoint, including
// orientation, nonuniform scaling, skew, tint and filters. Never decompose
// the matrix or reset to the original instance between steps.
export function prepareSequence({x,y,matrix,effects},start,{spans,timing}) {
  let entry={pose:{x,y,matrix},style:effects,endpoint:true},hasEffects=false;
  const parts=[];
  for (const step of spans) {
    const {preset,withEffects,clock,length,offset}=step;
    const curve=prepareStep(step,start+offset,entry,parts.at(-1));
    if (!curve) return null;
    const repeated=clock.frames>length ? [] : null;
    const at=local=>{
      const index=clock.index(local);
      if (repeated?.[index]) return repeated[index];
      const value=curve.at(index/(length-1));
      if (repeated) repeated[index]=value;
      return value;
    };
    entry=at(clock.frames-1);
    parts.push({preset,withEffects,curve,offset,at,end:entry,endsAtOne:clock.index(clock.frames-1)===length-1});
    if (curve.profile.effects) hasEffects=true;
  }
  const cache=timing.frames>timing.length ? [] : null;
  const plain=parts.length===1 && !timing.reverse && !cache && !spans[0].reverse && !spans[0].pause &&
    spans[0].clock.frames===spans[0].length;
  return {hasEffects,profile:plain ? parts[0].curve.profile : null,
    get maxScale() {
      let size=0;
      for (const {curve} of parts) for (const t of [0,1]) {
        const [a,b,c,d]=curve.at(t).pose.matrix;
        size=Math.max(size,Math.hypot(a,b),Math.hypot(c,d));
      }
      return size;
    },
    // Trace each path just once. Scrubbing need not allocate a filter stack
    // or an SVG path per frame of a long or repeated sequence.
    traces() {
      return parts.map(({curve})=>Array.from({length:33},(_,i)=>curve.position(i/32)));
    },
    sample(frame) {
      const index=timing.index(frame);
      if (cache?.[index]) return cache[index];
      // The preceding step owns a shared endpoint, even in reverse.
      let a=0,b=parts.length;
      while (a+1<b) {
        const mid=(a+b)>>1;
        if (parts[mid].offset<index) a=mid; else b=mid;
      }
      const part=parts[a], local=index-part.offset;
      const last=spans[a].clock.frames-1;
      const sample=local>=last ? part.end : part.at(local);
      const value={...sample,step:a,paused:local>last,endpoint:local<=last && sample.endpoint};
      if (cache) cache[index]=value;
      return value;
    }};
}

// Build the whole edit against the unchanged display list. A conflict on
// the last layer must leave the other layers and the undo stack untouched.
export function staggerMotion(plan,{read,original,overwrite,refining,retime=false,capacity=100000}) {
  if (!plan) return {error:'presetBounds'};
  const {first,last,rows,timing}=plan;
  const reverse=timing.reverse || plan.spans[0].reverse;
  if (rows.reduce((count,row)=>count+last-(reverse?first:row.start)+1,0)>100000) return {error:'staggerLarge'};
  const edits=[];
  let bytes=0;
  for (const {item,start,end} of rows) {
    const {depth,character,x,y,matrix,name,effects}=item;
    const sequence=prepareSequence(item,start,plan);
    if (!sequence) return {error:'presetBounds',depth};
    const changedStart=!!read(depth,first).prior;
    let pose={x,y,matrix},style=effects,endpoint=false;
    for (let frame=first;frame<=last;frame++) {
      const {source,prior}=read(depth,frame);
      const occupant=prior?.character??source?.[1];
      const key=source?.[0]===frame;
      if (prior?.remove || prior?.target || (occupant && occupant!==character) ||
          (key && !source[1] && !prior?.character) ||
          (frame>first && !overwrite && (key || prior) && !refining?.(frame,prior)))
        return {error:'limit',frame,depth};
      // Existing, unmodified holds already play correctly before takeoff.
      // Keep the original last frame for native timeline extension.
      if (frame<start && !reverse && frame<original && source?.[1] && !changedStart && !overwrite && !retime) continue;
      if (!prior && --capacity<0) return {error:'staggerLarge'};
      const waiting=frame<start || frame>end;
      let paused=false;
      // Reuse the endpoint across holds without solving the curves or
      // re-encoding the filter stack for every waiting frame.
      if (!waiting || (reverse && frame===first)) {
        ({pose,style,endpoint,paused}=sequence.sample(Math.max(0,frame-start)));
        if (![pose.x,pose.y].every(v=>v>=-1073741824 && v<=1073741823) ||
            !pose.matrix.every(v=>Number.isFinite(v) && Math.abs(v)<16384))
          return {error:'invalidTransform',frame,depth};
      }
      const hold=waiting || paused;
      const edit={...prior,depth,frame,...pose,motion:true,hold,endpoint:!hold && endpoint};
      delete edit.effectTween;
      delete edit.tween;
      delete edit.spanStart;
      // Only attach a curve to the exact forward span it describes.
      if (!hold && sequence.profile) {
        edit.spanStart=start;
        if (frame===start) edit.tween=sequence.profile;
      }
      if (!source?.[1]) {
        edit.character=character;
        if (name) edit.name=name;
      }
      if (sequence.hasEffects || (retime && (prior?.effects || source?.[7]))) edit.effects=style??emptyEffects;
      else if (style && (changedStart || !source?.[1]) && !prior?.effects) edit.effects=style;
      // The WebView host accepts 12 MiB including the rest of the document.
      bytes+=JSON.stringify(edit).length;
      if (bytes>12*1024*1024) return {error:'staggerLarge'};
      edits.push(edit);
    }
  }
  return {edits,last};
}
