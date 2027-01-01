import { placePreset } from './timeline-presets.js';
import { motionSampler } from './timeline-profiles.js';
import { timingAt } from './timeline-motion.js';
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

// Items arrive in visible layer order. A stable sort preserves this order for
// equal registration coordinates. Consecutive steps share their joining key.
export function motionSchedule(items,first,steps,gap,order,playback) {
  let length=1;
  const spans=[];
  for (const step of steps) {
    if (!Number.isInteger(step.length) || step.length<2) return null;
    spans.push({...step,offset:length-1});
    length+=step.length-1;
  }
  const timing=motionPlayback(length,playback);
  if (!timing || !items.length || ![first,gap].every(Number.isInteger) || first<1 || gap<0) return null;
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

// Compile relative paths against the previous *sampled* endpoint, including
// orientation, nonuniform scaling, skew, tint and filters. Never decompose
// the matrix or reset to the original instance between steps.
export function prepareSequence({x,y,matrix,effects},start,{spans,timing}) {
  let base={x,y,matrix}, style=effects, hasEffects=false;
  const parts=[];
  for (const {preset,length,offset,withEffects} of spans) {
    const first=start+offset;
    const draft=placePreset(preset,first,base,first+length-1,withEffects);
    if (!draft) return null;
    const {finish,...properties}=draft;
    const profile={...properties,morph:false,linked:false,effects:!!finish,
      basis:draft.orient?base.matrix:undefined};
    const sample=motionSampler(base,profile);
    const appearance=finish && effectSampler(style,finish,profile.at);
    const initial=style;
    const at=index=>{
      const t=index/(length-1),progress=timingAt(profile.guide,t);
      return {pose:sample(t,progress),style:appearance?appearance(progress(''),t,progress):initial,
        endpoint:index===0 || index===length-1};
    };
    const end=at(length-1);
    parts.push({offset,at,profile,end});
    base=end.pose;
    style=end.style;
    if (finish) hasEffects=true;
  }
  const cache=timing.frames>timing.length ? [] : null;
  return {hasEffects,profile:parts.length===1 && !timing.reverse && !cache ? parts[0].profile : null,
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
      const value=local===spans[a].length-1 ? part.end : part.at(local);
      if (cache) cache[index]=value;
      return value;
    }};
}

// Build the whole edit against the unchanged display list. A conflict on
// the last layer must leave the other layers and the undo stack untouched.
export function staggerMotion(plan,{read,original,overwrite,refining,capacity=100000}) {
  if (!plan) return {error:'presetBounds'};
  const {first,last,rows,timing}=plan;
  const {reverse}=timing;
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
      if (frame<start && !reverse && frame<original && source?.[1] && !changedStart && !overwrite) continue;
      if (!prior && --capacity<0) return {error:'staggerLarge'};
      const hold=frame<start || frame>end;
      // Reuse the endpoint across holds without solving the curves or
      // re-encoding the filter stack for every waiting frame.
      if (!hold || (reverse && frame===first)) {
        ({pose,style,endpoint}=sequence.sample(Math.max(0,frame-start)));
        if (!pose.matrix.every(v=>Number.isFinite(v) && Math.abs(v)<16384))
          return {error:'invalidTransform',frame,depth};
      }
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
      if (sequence.hasEffects) edit.effects=style??emptyEffects;
      else if (style && (changedStart || !source?.[1]) && !prior?.effects) edit.effects=style;
      // The WebView host accepts 12 MiB including the rest of the document.
      bytes+=JSON.stringify(edit).length;
      if (bytes>12*1024*1024) return {error:'staggerLarge'};
      edits.push(edit);
    }
  }
  return {edits,last};
}
