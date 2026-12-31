import { cellId } from './timeline-selection.js';
import { applyTransform } from './timeline-transform.js';

// A sparse timeline selection retains holes and row boundaries. A numeric
// range follows the current stage selection and includes held frames.
export function editSpan(first,last,cells) {
  if (cells?.size>1) {
    first=Infinity; last=0;
    for (const {frame} of cells.values()) {
      first=Math.min(first,frame);
      last=Math.max(last,frame);
    }
    return {first,last,cells};
  }
  return {first:Math.min(first,last),last:Math.max(first,last)};
}

export function inSpan(span,depth,frame) {
  return frame>=span.first && frame<=span.last &&
    (!span.cells || span.cells.has(cellId(depth,frame)));
}

// Resolve against an immutable view of the timeline before writing anything.
// Skipping a blank cell must never manufacture a placement.
export function collectFrames(span,depths,read,blocked,limit=100000) {
  const result=[];
  const append=(depth,frame)=>{
    if (blocked(depth)) return true;
    const pose=read(depth,frame);
    if (!pose) return true;
    result.push({depth,frame,pose});
    return result.length<=limit;
  };
  if (span.cells) {
    for (const {depth,frame} of span.cells.values())
      if (!append(depth,frame)) return null;
  } else {
    if (depths.length*(span.last-span.first+1)>limit) return null;
    for (const depth of depths)
      for (let frame=span.first;frame<=span.last;++frame)
        if (!append(depth,frame)) return null;
  }
  return result;
}

// Scale the local axes and rotate around each pose's own registration
// point. Keep skew and reflection, even with zero initial scale.
export function adjustPose(pose,dx,dy,sx,sy,degrees) {
  const radians=degrees*Math.PI/180, cos=Math.cos(radians), sin=Math.sin(radians);
  const [a,b,c,d]=pose.matrix;
  return applyTransform([cos,sin,-sin,cos,pose.x+dx,pose.y+dy],
    {matrix:[a*sx,b*sx,c*sy,d*sy],x:0,y:0});
}

export function swapPose({frame,depth,pose},character,occupied,previous,morph=false) {
  const edit={frame,depth,character,replace:occupied,keyframe:true,swap:true,
    matrix:pose.matrix.slice(),x:pose.x,y:pose.y};
  if (pose.name) edit.name=pose.name;
  if (pose.effects) edit.effects=pose.effects;
  if (pose.sourceFrame) Object.assign(edit,{sourceFrame:pose.sourceFrame,sourceDepth:pose.sourceDepth});
  if (morph && pose.ratio!=null) edit.ratio=pose.ratio;
  // A swap ends an incompatible shape tween but keeps motion keys and
  // guide handles on ordinary animated placements.
  if (previous?.motion && !previous.target) {
    Object.assign(edit,{motion:true,endpoint:previous.endpoint,spanStart:previous.spanStart});
    if (previous.tween) edit.tween=previous.tween;
  }
  return edit;
}

// F8 symbols are built from their parts. Native symbols have a byte-for-byte
// base copy. Both can have any number of subsequently edited generations.
export function duplicateDefinition(id,name,source,base,pending) {
  const clip=source.type==='MovieClip' || source.type==='DefineSprite';
  const button=source.type.startsWith('DefineButton');
  const snapshots=[...base?.snapshots??[]];
  if (pending && (clip || button)) snapshots.push(pending);
  const origin=base && !base.copyOf ?
    {source:base.source,instances:base.instances} : {copyOf:source.character,instances:[]};
  return {id,name,frame:1,button,...origin,snapshots,
    meta:{type:source.type,category:source.category,editable:source.editable,text:source.text}};
}
