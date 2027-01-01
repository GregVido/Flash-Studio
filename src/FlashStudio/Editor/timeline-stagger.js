import { placePreset } from './timeline-presets.js';
import { motionSampler } from './timeline-profiles.js';
import { timingAt } from './timeline-motion.js';
import { effectSampler } from './timeline-effects.js';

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
// equal registration coordinates. Length includes both endpoint frames.
export function motionSchedule(items,first,length,gap,order,playback) {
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
  return {first,last,rows,timing};
}

// Build the whole edit against the unchanged display list. A conflict on
// the last layer must leave the other layers and the undo stack untouched.
export function staggerMotion(plan,preset,{read,original,withEffects,overwrite,refining,capacity=100000}) {
  if (!plan) return {error:'presetBounds'};
  const {first,last,rows,timing}=plan;
  const {length,reverse}=timing;
  if (rows.reduce((count,row)=>count+last-(reverse?first:row.start)+1,0)>100000) return {error:'staggerLarge'};
  const edits=[];
  let bytes=0;
  for (const {item,start,end} of rows) {
    const {depth,character,x,y,matrix,name,effects}=item;
    const base={x,y,matrix};
    const draft=placePreset(preset,start,base,start+length-1,withEffects);
    if (!draft) return {error:'presetBounds',depth};
    const {finish,...properties}=draft;
    const profile={...properties,morph:false,linked:false,effects:!!finish,
      basis:draft.orient?matrix:undefined};
    const sample=motionSampler(base,profile);
    const appearance=finish && effectSampler(effects,finish,profile.at);
    const changedStart=!!read(depth,first).prior;
    const cache=timing.frames>length ? [] : null;
    let pose=base,style=effects;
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
      const index=timing.index(Math.max(0,Math.min(frame-start,end-start)));
      if (!hold || (reverse && frame===first)) {
        if (cache?.[index]) ({pose,style}=cache[index]);
        else {
          const t=index/(length-1);
          const progress=timingAt(profile.guide,t);
          pose=sample(t,progress);
          if (appearance) style=appearance(progress(''),t,progress);
          if (cache) cache[index]={pose,style};
        }
        if (!pose.matrix.every(v=>Number.isFinite(v) && Math.abs(v)<16384))
          return {error:'invalidTransform',frame,depth};
      }
      const edit={...prior,depth,frame,...pose,motion:true,hold,endpoint:!hold && (index===0 || index===length-1)};
      delete edit.effectTween;
      delete edit.tween;
      delete edit.spanStart;
      // Only attach a curve to the exact forward span it describes.
      if (!hold && !reverse && !cache) {
        edit.spanStart=start;
        if (frame===start) edit.tween=profile;
      }
      if (!source?.[1]) {
        edit.character=character;
        if (name) edit.name=name;
      }
      if (appearance || (style && (changedStart || !source?.[1]) && !prior?.effects)) edit.effects=style;
      // The WebView host accepts 12 MiB including the rest of the document.
      bytes+=JSON.stringify(edit).length;
      if (bytes>12*1024*1024) return {error:'staggerLarge'};
      edits.push(edit);
    }
  }
  return {edits,last};
}
