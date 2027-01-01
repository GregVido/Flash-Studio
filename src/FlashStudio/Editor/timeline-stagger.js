import { placePreset } from './timeline-presets.js';
import { motionSampler } from './timeline-profiles.js';
import { timingAt } from './timeline-motion.js';
import { effectSampler } from './timeline-effects.js';

// Items arrive in visible layer order. A stable sort preserves this order for
// equal registration coordinates. Length includes both endpoint frames.
export function motionSchedule(items,first,length,gap,order) {
  const last=first+length-1+gap*(items.length-1);
  if (!items.length || ![first,length,gap].every(Number.isInteger) || first<1 ||
      length<2 || gap<0 || last>65535) return null;
  const sorted=items.slice();
  if (order==='reverse') sorted.reverse();
  const axis={right:'x',left:'x',down:'y',up:'y'}[order];
  if (axis) {
    const sign=order==='left'||order==='up'?-1:1;
    sorted.sort((a,b)=>sign*(a[axis]-b[axis]));
  }
  const rows=sorted.map((item,i)=>{
    const start=first+i*gap;
    return {item,start,end:start+length-1};
  });
  return {first,last,rows};
}

// Build the whole edit against the unchanged display list. A conflict on
// the last layer must leave the other layers and the undo stack untouched.
export function staggerMotion(plan,preset,{read,original,withEffects,overwrite,capacity=100000}) {
  if (!plan) return {error:'presetBounds'};
  const {first,last,rows}=plan;
  if (rows.reduce((count,row)=>count+last-row.start+1,0)>100000) return {error:'staggerLarge'};
  const edits=[];
  let bytes=0;
  for (const {item,start,end} of rows) {
    const {depth,character,x,y,matrix,name,effects}=item;
    const base={x,y,matrix};
    const draft=placePreset(preset,start,base,end,withEffects);
    if (!draft) return {error:'presetBounds',depth};
    const {finish,...properties}=draft;
    const profile={...properties,last:end,morph:false,linked:false,effects:!!finish,
      basis:draft.orient?matrix:undefined};
    const sample=motionSampler(base,profile);
    const appearance=finish && effectSampler(effects,finish,profile.at);
    const changedStart=!!read(depth,first).prior;
    let pose=base,style=effects;
    for (let frame=first;frame<=last;frame++) {
      const {source,prior}=read(depth,frame);
      const occupant=prior?.character??source?.[1];
      const key=source?.[0]===frame;
      if (prior?.remove || prior?.target || (occupant && occupant!==character) ||
          (key && !source[1] && !prior?.character) || (frame>first && !overwrite && (key || prior)))
        return {error:'limit',frame,depth};
      // Existing, unmodified holds already play correctly before takeoff.
      // Keep the original last frame for native timeline extension.
      if (frame<start && frame<original && source?.[1] && !changedStart && !overwrite) continue;
      if (!prior && --capacity<0) return {error:'staggerLarge'};
      const hold=frame<start || frame>end;
      // Reuse the endpoint across holds without solving the curves or
      // re-encoding the filter stack for every waiting frame.
      if (!hold) {
        const t=(frame-start)/(end-start);
        const progress=timingAt(profile.guide,t);
        pose=sample(t,progress);
        if (!pose.matrix.every(v=>Number.isFinite(v) && Math.abs(v)<16384))
          return {error:'invalidTransform',frame,depth};
        if (appearance) style=appearance(progress(''),t,progress);
      }
      const edit={...prior,depth,frame,...pose,motion:true,hold,endpoint:frame===start||frame===end};
      delete edit.effectTween;
      delete edit.tween;
      delete edit.spanStart;
      if (!hold) edit.spanStart=start;
      if (frame===start) edit.tween=profile;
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
