import { motionSchedule, prepareSequence, sequenceTiming, staggerMotion } from './timeline-stagger.js';
import { captureSequence, restoreSequence } from './timeline-sequences.js';
import { emptyEffects } from './timeline-effects.js';
import { validPreset } from './timeline-presets.js';

// Copy authored steps, not rendered keys or duplicate passes of a loop.
// Clone in one pass so adjacent steps can still share a reversible preset.
export function copyBlocks({item,draft},indices) {
  const steps=draft.steps.filter((_,i)=>indices.has(i));
  if (!steps.length) return;
  const {character,x,y,matrix,effects}=item;
  return structuredClone({seed:{character,x,y,matrix,effects},
    draft:{steps,playback:draft.playback,gap:0,order:'layers'}});
}

export function pastePlan({seed,draft},depth,frame,target) {
  const {character,x,y,matrix,effects,name}=target??seed;
  return motionSchedule([{depth,character,x,y,matrix,effects,name}],frame,draft.steps,0,'layers',draft.playback);
}

// Removing a motion must also work on reopened SWFs: their keys already
// contain the animated poses. Restore the original placement, not a blank.
export function takeBlocks(clip, indices, context) {
  const {item,first,last,draft}=clip;
  const steps=draft.steps.filter((_,i)=>!indices.has(i));
  if (steps.length) {
    const remaining={...clip,draft:{...draft,steps}};
    const result=staggerMotion(clipPlan(remaining),{...context,retime:true,refining:()=>true});
    return {...result,remaining};
  }
  const {depth,character,x,y,matrix,effects,name}=item, edits=[];
  for (let frame=first;frame<=last;frame++) {
    const {prior,source}=context.read(depth,frame);
    const edit={...prior,depth,frame,x,y,matrix};
    for (const k of ['motion','hold','endpoint','tween','effectTween','spanStart']) delete edit[k];
    if (!source?.[1]) {
      edit.character=character;
      if (name) edit.name=name;
    }
    if (effects || source?.[7]) edit.effects=effects??emptyEffects;
    else delete edit.effects;
    // Drop redundant generated edits so untouched holds remain available.
    const base=source?.[4];
    const unchanged=base && x===base[4] && y===base[5] && matrix.every((v,i)=>v===base[i]) &&
      Object.keys(edit).every(k=>['depth','frame','x','y','matrix'].includes(k));
    edits.push(unchanged?{depth,frame,reset:true}:edit);
  }
  return {edits};
}

// An occurrence owns its playback independently, even after a staggered batch.
// Keep the original basis: reversing, orienting or collapsing an axis can make
// the authored start pose impossible to recover from the first rendered key.
export function clipPlan(clip) {
  const {item,start,draft,first,last}=clip;
  if (!Number.isInteger(start) || start<first) return null;
  const plan=motionSchedule([item],start,draft.steps,0,'layers',draft.playback);
  if (!plan) return null;
  plan.first=first;
  plan.last=Math.max(last,plan.last);
  return plan;
}

export function clipData({item,start,first,last,draft},depth) {
  const {x,y,matrix,character,effects}=item;
  return {depth,first,last,start,x,y,matrix,character,effects,
    sequence:captureSequence('Motion',draft)};
}

export function readClip(row,count,read) {
  try {
    const {depth,character,x,y,matrix,effects,start,first,last,sequence}=row;
    if (![depth,character,start,first,last,x,y].every(Number.isInteger) ||
        first<1 || start<first || last<start || last>count || !Array.isArray(matrix) ||
        matrix.length!==4 || !matrix.every(v=>Number.isFinite(v) && Math.abs(v)<16384)) return;
    const draft=restoreSequence(sequence);
    if (effects && !validPreset({...draft.steps[0].preset,finish:effects})) return;
    const seed=read(depth,start);
    if (!seed || seed.character!==character) return;
    const item={depth,character,x,y,matrix,effects,name:seed.name};
    const clip={item,start,first,last,draft};
    const plan=clipPlan(clip);
    if (!plan || plan.last!==last) return;
    const curve=prepareSequence(item,start,plan);
    // Sidecar data can outlive a file replacement. Never use stale metadata
    // as permission to overwrite the actual SWF's placements or effects.
    for (let n=first;n<=last;n++) {
      const actual=read(depth,n);
      const {pose,style}=curve.sample(Math.max(0,Math.min(plan.timing.frames-1,n-start)));
      if (actual?.character!==character || actual.x!==pose.x || actual.y!==pose.y ||
          pose.matrix.some((v,i)=>Math.abs(v-actual.matrix[i])>1/65536)) return;
      const a={...emptyEffects,...style},b={...emptyEffects,...actual.effects};
      if (a.blend!==b.blend || a.filters!==b.filters || a.color.some((v,i)=>v!==b.color[i])) return;
    }
    return clip;
  } catch { return undefined; }
}

// Intervals run from key centre to key centre. Ping-pong turns share a key,
// while a simple repeat has a one-frame jump between cycles. Only materialize
// the portion of a long repeat that intersects the strip's viewport.
const clocks=new WeakMap();
export function clipBlocks({draft,start},left,right) {
  if (!clocks.has(draft)) clocks.set(draft,sequenceTiming(draft.steps,draft.playback));
  const {spans,timing}=clocks.get(draft);
  const turn=timing.length-1, ping=draft.playback.mode==='pingpong';
  const stride=ping?turn:timing.length, blocks=[];
  const block=(i,pause,offset,width,origin,back)=>{
    const from=origin+(back?turn-offset-width:offset),to=from+width;
    if (width && from<=right && to>=left) blocks.push({i,pause,from,to,back,origin});
  };
  for (let pass=Math.max(0,Math.floor((left-start)/stride));;pass++) {
    const origin=start+pass*stride;
    if (origin>right || origin>=start+timing.frames-1) break;
    const back=timing.reverse!==!!(ping && pass%2);
    for (let i=0;i<spans.length;i++) {
      const {clock,pause,offset}=spans[i];
      block(i,false,offset,clock.frames-1,origin,back);
      block(i,true,offset+clock.frames-1,pause,origin,back);
    }
  }
  return blocks;
}

export function editClip(clip,block,action,delta) {
  if (!Number.isInteger(delta) || !delta) return clip;
  const {i,pause,back,from,to,origin}=block;
  const steps=clip.draft.steps.map(s=>({...s})), step=steps[i];
  const {spans,timing}=sequenceTiming(steps,clip.draft.playback);
  let start=clip.start;
  if (action==='shift' || (action==='move' && !pause && steps.length===1)) {
    start+=delta;
  } else if (action==='resize') {
    const change=back?-delta:delta;
    if (pause) step.pause=Math.max(0,step.pause+change);
    else {
      const factor=step.mode==='once'?1:step.cycles*(step.mode==='pingpong'?2:1);
      step.length=Math.max(2,step.length+Math.round(change/factor));
    }
  } else {
    const centre=(from+to)/2+delta-origin;
    const position=back?timing.length-1-centre:centre;
    if (pause) {
      // Pauses live on joins. Moving to a join with a pause combines them.
      const distance=s=>Math.abs(s.offset+s.clock.frames-1+s.pause/2-position);
      const target=spans.reduce((best,s,k)=>distance(s)<distance(spans[best])?k:best,i);
      if (target===i) return clip;
      steps[target].pause+=step.pause;
      step.pause=0;
    } else {
      const mid=s=>s.offset+(s.clock.frames-1)/2;
      let target=i;
      while (target+1<steps.length && position>=mid(spans[target+1])) target++;
      while (target && position<=mid(spans[target-1])) target--;
      if (target===i) return clip;
      steps.splice(target,0,steps.splice(i,1)[0]);
    }
  }
  const next={...clip,start,first:Math.min(start,clip.first),draft:{...clip.draft,steps}};
  const plan=clipPlan(next);
  return plan && {...next,last:plan.last};
}
