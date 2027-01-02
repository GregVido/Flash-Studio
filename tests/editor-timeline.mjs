import assert from 'node:assert/strict';
import { keyAt, authoredAt, previewRows, orderedRows, snapshotKey } from '../src/FlashStudio/Editor/timeline-strip.js';
import { keyDestination, angleBetween, rotate, interpolate, ease, pathSampler, splitSegment } from '../src/FlashStudio/Editor/timeline-motion.js';
import { organizeRows, physicalDepths } from '../src/FlashStudio/Editor/timeline-panels.js';
import { validGuide } from '../src/FlashStudio/Editor/timeline-curves.js';
import { timingAt, curveFor, validEase } from '../src/FlashStudio/Editor/timeline-motion.js';
import { insertTimeKey, moveTimeKey } from '../src/FlashStudio/Editor/timeline-timing.js';
import { validProfile, matchesProfile, destinationMatrix, motionSampler, pathHeading } from '../src/FlashStudio/Editor/timeline-profiles.js';
import { loadPresets, storePreset, makePreset, placePreset, validPreset } from '../src/FlashStudio/Editor/timeline-presets.js';
import { importPresetFiles, presetFile } from '../src/FlashStudio/Editor/timeline-preset-files.js';
import { motionSchedule, prepareSequence, staggerMotion } from '../src/FlashStudio/Editor/timeline-stagger.js';
import { clipPlan, clipData, readClip, clipBlocks, editClip, copyBlocks, pastePlan, takeBlocks } from '../src/FlashStudio/Editor/timeline-clips.js';
import { captureSequence, restoreSequence, loadSequences, storeSequence, sequenceStorage,
  sequenceFile, importSequenceFiles } from '../src/FlashStudio/Editor/timeline-sequences.js';
import { selectCells, offsets, retimePlan } from '../src/FlashStudio/Editor/timeline-selection.js';
import { movePoint, splitNear, poseSampler } from '../src/FlashStudio/Editor/timeline-path.js';
import { panelRect } from '../src/FlashStudio/Editor/timeline-docks.js';
import { bounds, center, project, alignmentIndex, snap, applyTransform, transformGesture } from '../src/FlashStudio/Editor/timeline-transform.js';
import { readRulers } from '../src/FlashStudio/Editor/timeline-rulers.js';
import { groupIndex, regroup, remapGroups, retimeGroups, distribute, symbolParts, usedSymbols } from '../src/FlashStudio/Editor/timeline-objects.js';
import { editSpan, inSpan, collectFrames, adjustPose, swapPose, duplicateDefinition } from '../src/FlashStudio/Editor/timeline-batch.js';
import { identity, emptyEffects, encodeFilters, decodeFilters, newFilter, effectSampler, effectsAt } from '../src/FlashStudio/Editor/timeline-effects.js';

{
  const source=[.27,.1,.64,.92];
  const split=insertTimeKey(source,.27);
  const added=insertTimeKey(split.curve,.63);
  assert.ok(validEase(added.curve));
  for (let i=0;i<=100;i++) assert.ok(Math.abs(ease(i/100,source)-ease(i/100,added.curve))<1e-6);
  assert.equal(insertTimeKey(added.curve,.27),undefined);
  const edited=insertTimeKey(added.curve,.48,.9);
  assert.ok(Math.abs(ease(.48,edited.curve)-.9)<1e-8);
  assert.ok(ease(.48,edited.curve)>ease(.63,edited.curve));
  const points=[[0,0],[.1,0],[.3,.25],[.5,.4],[.6,.6],[.7,.8],[1,1]];
  moveTimeKey(points,3,.99,1.3);
  assert.ok(validEase(points.slice(1,-1).flat()));
  moveTimeKey(points,4,0,-.8);
  assert.deepEqual(points[4],[.99,0]);
  assert.ok(!validEase([.5,0,.7,1,.4,.5,.5,.6,.7,.8]));
  assert.ok(!validEase([.3,.4,.6,.7,1]));
  console.log('Piecewise easing, lossless key insertion, changing direction and constrained handles passed.');
}

{
  const path=[[100,200],[200,300],[300,400],[400,500]];
  const guide={path,easing:'smooth',curves:{position:'in','position.y':'out',scale:'in','scale.y':'out',
    rotation:'out',color:'out','color.r':'in','color.r.add':'linear',filters:'in','filters.1-1.y':'out',
    'filters.1-2':'linear','filters.2-1.strength':'out',morph:'out'}};
  assert.ok(validGuide(guide));
  assert.ok(!validGuide({...guide,curves:{scale:'bad'}}));
  assert.ok(!validGuide({...guide,curves:{'color.r':[0,0,1,3]}}));
  assert.ok(!validGuide({...guide,curves:{'__proto__.x':'in'}}));
  assert.equal(curveFor(guide,'position.x'),'in');
  assert.equal(curveFor(guide,'color.r.mult'),'in');
  const at=timingAt(guide,.5);
  assert.equal(at('morph'),.75);
  const flat={x:0,y:0,matrix:[1,0,0,1]};
  const tilt=timingAt({easing:'linear',curves:{'skew.x':'out','skew.y':'in'}},.5);
  const [a,b,c,d]=interpolate(flat,flat,0,.5,'linear',null,tilt,[60,-40]).matrix;
  assert.ok(Math.abs(Math.atan2(c,d)*180/Math.PI-45)<1e-8);
  assert.ok(Math.abs(Math.atan2(b,a)*180/Math.PI+10)<1e-8);
  assert.deepEqual(interpolate(flat,flat,0,1,'linear',null,null,[0,0]),flat);
  const finishFx={color:[0,0,256,128,100,0,0,0],blend:4,filters:encodeFilters([newFilter(1),newFilter(2),newFilter(1)])};
  const sample=effectSampler(null,finishFx,.6), mid=sample(at(''),.5,at);
  assert.deepEqual(mid.color,[192,64,256,160,50,0,0,0]);
  assert.equal(mid.blend,1);
  const [blur,glow,other]=decodeFilters(mid.filters);
  assert.deepEqual([blur.x,blur.y,glow.strength,other.x,other.y],[1.5,4.5,.75,3,3]);
  const start={x:100,y:200,matrix:[1,0,0,1]};
  const end={x:400,y:500,matrix:destinationMatrix(start,null,180,0,2,3,false)};
  const pathAt=pathSampler(path), marker=poseSampler(guide);
  const samples=Array.from({length:5},(_,i)=>{
    const t=i/4, progress=timingAt(guide,t);
    const pose=interpolate(start,end,180,t,guide.easing,pathAt,progress);
    assert.deepEqual([pose.x,pose.y],marker(t));
    return {...pose,character:32,effects:sample(progress(''),t,progress)};
  });
  const pose=samples[2];
  assert.deepEqual([pose.x,pose.y],[175,425]);
  assert.ok(Math.abs(Math.atan2(pose.matrix[1],pose.matrix[0])-Math.PI*.75)<1e-6);
  assert.ok(Math.abs(Math.hypot(...pose.matrix.slice(0,2))-1.25)<1e-6);
  assert.ok(Math.abs(Math.hypot(...pose.matrix.slice(2))-2.5)<1e-6);
  const profile={guide,last:6,end:null,at:.6,rotation:180,turn:0,scale:2,scaleY:3,target:start.matrix,morph:false,effects:true};
  assert.ok(validProfile(profile));
  assert.ok(!validProfile({...profile,at:-1}));
  assert.ok(matchesProfile(profile,2,n=>samples[n-2]));
  assert.ok(matchesProfile({...guide,at:.6,last:6},2,n=>samples[n-2]));
  for (const change of [{character:3},{x:999},{matrix:start.matrix},{effects:emptyEffects}])
    assert.ok(!matchesProfile(profile,2,n=>n===4?{...pose,...change}:samples[n-2]));
  console.log('Independent motion, color and repeated filter channels, path and profile checks passed.');
}

{
  const start={x:100,y:200,matrix:[0,2,-3,0]};
  const guide={path:[[100,200],[400,500],[700,800],[1000,1100]],easing:'linear',
    curves:{'position.x':'in','position.y':'out'}};
  const profile={guide,last:6,end:null,at:.5,rotation:0,turn:0,scale:1.5,scaleY:2,target:start.matrix,
    skew:[0,0],orient:true,offset:15,basis:start.matrix,morph:false,effects:true};
  const sample=motionSampler(start,profile);
  const poses=Array.from({length:5},(_,i)=>({...sample(i/4),character:12}));
  for (const [i,angle] of [[0,105],[2,60],[4,15]]) {
    const [a,b,c,d]=poses[i].matrix;
    assert.ok(Math.abs(Math.atan2(b,a)*180/Math.PI-angle)<.01);
    assert.ok(Math.abs(Math.hypot(a,b)-(2+i/4))<1e-6);
    assert.ok(Math.abs(Math.hypot(c,d)-(3+i*3/4))<1e-6);
  }
  assert.ok(matchesProfile(profile,2,n=>poses[n-2]));
  assert.ok(!matchesProfile({...profile,offset:0},2,n=>poses[n-2]));
  assert.ok(!validProfile({...profile,basis:[]}));
  assert.deepEqual(motionSampler(start,{...profile,orient:false})(0).matrix,start.matrix);
  const still={path:Array(4).fill([100,200]),easing:'linear'};
  assert.deepEqual(motionSampler(start,{...profile,guide:still})(0).matrix,start.matrix);
  const line=pathSampler([[0,0],[20,0],[40,0],[60,0]]);
  const reverse={easing:[.25,1,.75,0,.8,0,.85,0,.9,1]};
  assert.ok(validEase(reverse.easing));
  assert.equal(Math.abs(pathHeading(line,reverse,.75)),180);
  assert.equal(pathHeading(line,{easing:[.1,0,.2,0,.4,0,.6,.3,.8,.9]},.1),0);

  const fx={...emptyEffects,blend:4,filters:encodeFilters([newFilter(1)])};
  const preset=makePreset('  Envol  ',2,{...start,character:12,depth:5},profile,fx);
  const other={x:-400,y:355,matrix:[-2,0,.5,1.5],character:50};
  const copy=placePreset(preset,100,other);
  assert.equal(copy.last,104);
  assert.deepEqual(copy.guide.path[0],[-400,355]);
  assert.deepEqual(copy.guide.path.at(-1),[500,1255]);
  assert.deepEqual(copy.target,other.matrix);
  assert.deepEqual(copy.finish,fx);
  assert.equal(copy.offset,15);
  assert.ok(!('character' in copy || 'depth' in copy));
  copy.guide.curves['position.x']='linear';
  copy.finish.color[0]=0;
  assert.equal(preset.guide.curves['position.x'],'in');
  assert.equal(preset.finish.color[0],256);
  const fitted=placePreset(preset,100,other,110,false);
  assert.equal(fitted.last,110);
  assert.equal(fitted.finish,null);
  const imported=makePreset('Spin',2,start,{...profile,end:6,target:[-4,0,-1,-3],turn:90},fx);
  assert.deepEqual(placePreset(imported,8,other).target,[-0,-4,-4/3,1]);
  assert.equal(placePreset(preset,65533,other),null);
  assert.equal(placePreset(preset,100,other,100),null);
  assert.ok(!validPreset({...preset,offset:361}));
  assert.ok(!validPreset({...preset,finish:{...fx,filters:'broken'}}));
  const storage=new Map();
  storage.getItem=storage.get;
  storage.setItem=storage.set;
  assert.equal(storePreset(storage,null,preset),null);
  const [saved]=loadPresets(storage);
  assert.equal(saved.name,'Envol');
  assert.equal(storePreset(storage,null,{...saved,name:'envol'}),'duplicate');
  assert.equal(storePreset(storage,saved,{...saved,name:'Loop'}),null);
  assert.equal(storePreset(storage,saved,null),'stale');
  assert.equal(storePreset(storage,loadPresets(storage)[0],null),null);
  assert.deepEqual(loadPresets(storage),[]);
  const file=items=>new Blob([presetFile(items)]);
  const archive=file([preset,imported]);
  assert.deepEqual(await importPresetFiles(storage,[archive]),{added:2,renamed:0,active:'Envol'});
  const [restored]=loadPresets(storage);
  assert.deepEqual(placePreset(restored,100,other),placePreset(preset,100,other));
  const variant=file([{...preset,name:'ENVOL',offset:-90}]);
  assert.deepEqual(await importPresetFiles(storage,[archive,variant]),{added:1,renamed:1,active:'Envol'});
  assert.equal((await importPresetFiles(storage,[variant])).added,0);
  const before=loadPresets(storage);
  assert.equal(before.find(p=>p.name==='ENVOL (2)').offset,-90);
  const more=file([{...preset,name:'Loop'}]);
  for (const invalid of ['{}','{',presetFile([preset]).replace('"version":1','"version":2'),
    presetFile([preset]).replace('"duration":4','"duration":0'),presetFile([preset]).replace('"offset":15','"offset":900')]) {
    await assert.rejects(importPresetFiles(storage,[more,new Blob([invalid])]));
    assert.deepEqual(loadPresets(storage),before);
  }
  await assert.rejects(importPresetFiles(storage,[{size:1024**3}]),RangeError);
  await assert.rejects(importPresetFiles({getItem:()=>null,setItem:()=>{throw new Error('quota');}},[archive]),/quota/);
  assert.equal(presetFile([{...preset,depth:25,name:'Test',character:122}]).includes('"depth"'),false);
  console.log('Motion file round trip, version checks, atomic imports, duplicate and conflict handling passed.');
  console.log('Reusable presets, independent axes, heading, rest, reversal and local library checks passed.');
}

{
  const first={depth:8,character:10,x:250,y:200,matrix:[1,0,0,1],name:'Right'};
  const second={depth:6,character:11,x:50,y:400,matrix:[0,-2,1,0],name:'Left'};
  const items=[first,second];
  const guide={path:[[250,200],[350,200],[450,200],[550,200]],easing:'linear'};
  const preset=makePreset('Slide',1,first,{guide,last:5,rotation:0,turn:0,scale:2,scaleY:1,
    at:.5,effects:true,orient:false,offset:0},{...emptyEffects,color:[256,256,256,128,0,0,0,0]});
  const slide=length=>[{preset,length,withEffects:true}];
  for (const [order,leading] of Object.entries({layers:8,reverse:6,right:6,left:8,down:8,up:6})) {
    const plan=motionSchedule(items,2,slide(5),8,order);
    assert.equal(plan.rows[0].item.depth,leading);
    assert.deepEqual(plan.rows.map(r=>[r.start,r.end]),[[2,6],[10,14]]);
  }
  assert.equal(motionSchedule(items,65532,slide(3),2,'layers'),null);
  assert.equal(motionSchedule(items,1,slide(4),1.5,'layers'),null);
  assert.equal(motionSchedule(items,1,slide(4),-1,'layers'),null);
  const plan=motionSchedule(items,2,slide(5),8,'layers');
  const read=(depth,n)=>({source:n<=8?[1,depth===8?10:11]:undefined});
  const result=staggerMotion(plan,{read,original:8});
  const get=(depth,n)=>result.edits.find(e=>e.depth===depth && e.frame===n);
  assert.equal(result.last,14);
  assert.equal(get(6,7),undefined);
  assert.equal(get(6,8).hold,true);
  assert.equal(get(6,9).name,'Left');
  assert.equal(get(6,9).x,50);
  assert.equal(get(6,12).x,200);
  assert.equal(get(6,12).effects.color[3],192);
  assert.deepEqual(get(6,14).matrix,[0,-4,1,0]);
  assert.equal(get(8,14).x,550);
  assert.equal(get(8,14).effects.color[3],128);
  for (const {item,start} of plan.rows)
    assert.ok(matchesProfile(get(item.depth,start).tween,start,n=>get(item.depth,n)));
  const simultaneous=motionSchedule(items,2,[{preset,length:3,withEffects:false}],0,'layers');
  const both=staggerMotion(simultaneous,{read,original:8});
  assert.ok(both.edits.every(e=>!e.effects && !e.hold && e.spanStart===2));
  assert.equal(staggerMotion(plan,{read,original:8,capacity:4}).error,'staggerLarge');
  for (const obstacle of [{source:[4,0]},{prior:{remove:true}},{source:[4,99]},{prior:{target:42}}]) {
    const conflict=staggerMotion(plan,{original:8,overwrite:true,
      read:(d,n)=>d===6&&n===4?obstacle:read(d,n)});
    assert.deepEqual(conflict,{error:'limit',frame:4,depth:6});
  }
  const options={original:8,read:(d,n)=>d===6&&n===4?{source:[4,11]}:read(d,n)};
  assert.equal(staggerMotion(plan,options).error,'limit');
  assert.ok(staggerMotion(plan,{...options,overwrite:true}).edits.length);
  const shifted=staggerMotion(plan,{original:8,read:(d,n)=>
    d===6&&n===2?{...read(d,n),prior:{x:50,y:400}}:read(d,n)});
  assert.equal(shifted.edits.find(e=>e.depth===6 && e.frame===7).x,50);
  console.log('Staggered starts, layer and spatial order, holds, extension, conflicts and independent poses passed.');

  const animated={...preset,orient:true,offset:30,rotation:90,
    guide:{path:[[0,0],[110,200],[230,300],[300,100]],easing:'in'},
    finish:{...preset.finish,blend:4,filters:encodeFilters([newFilter(1)])}};
  const steps=[{preset:animated,length:5,withEffects:true}];
  const playback=(mode,cycles,reverse=false)=>motionSchedule([first],2,steps,0,'layers',{mode,cycles,reverse});
  const play=plan=>staggerMotion(plan,{read,original:8}).edits;
  const values=rows=>rows.map(({x,y,matrix,effects})=>({x,y,matrix,effects}));
  const forward=values(play(playback('once',1))),reverse=forward.slice().reverse();
  assert.deepEqual(values(play(playback('once',1,true))),reverse);
  assert.deepEqual(values(play(playback('loop',3))),[...forward,...forward,...forward]);
  const bounce=play(playback('pingpong',2,true));
  assert.deepEqual(values(bounce),[reverse[0],...reverse.slice(1),...forward.slice(1),...reverse.slice(1),...forward.slice(1)]);
  assert.deepEqual(bounce.filter(e=>e.endpoint).map(e=>e.frame),[2,6,10,14,18]);
  assert.ok(bounce.every(e=>!e.tween && !e.hold));
  const delayed=play(motionSchedule(items,2,steps,4,'layers',{mode:'loop',cycles:2,reverse:true}));
  const other=delayed.filter(e=>e.depth===6);
  assert.deepEqual(values(other.slice(0,4)),Array(4).fill(values(other)[4]));
  assert.ok(other.slice(0,4).every(e=>e.hold && !e.endpoint && e.effects.blend===4));
  for (const bad of [0,1.5,NaN,Infinity,8192]) assert.equal(playback('pingpong',bad),null);
  assert.equal(playback('unknown',1),null);
  assert.equal(motionSchedule(items,65526,steps,1,'layers',{mode:'pingpong'}).last,65535);
  assert.equal(motionSchedule(items,65527,steps,1,'layers',{mode:'pingpong'}),null);
  console.log('Reverse, looping and ping-pong match the exact transforms and FX of the original motion.');

  const rise={...preset,name:'Rise',scale:.5,scaleY:2,rotation:90,
    guide:{path:[[0,0],[0,-100],[0,-200],[0,-300]],easing:'linear'}};
  const chain=[...steps,{preset:rise,length:3,withEffects:false},...slide(4)];
  const queue=(controls,targets=[first])=>motionSchedule(targets,2,chain,2,'layers',controls);
  const compiled=play(queue());
  assert.deepEqual(compiled.filter(e=>e.endpoint).map(e=>[e.frame,e.x,e.y]),
    [[2,250,200],[6,550,300],[8,550,0],[11,850,0]]);
  assert.deepEqual(values(compiled.slice(0,5)),forward);
  assert.deepEqual(compiled[6].effects,compiled[4].effects);
  assert.deepEqual(compiled[6].matrix,rotate(compiled[4].matrix.map((v,i)=>v*(i<2 ? .5 : 2)),90));
  assert.deepEqual(values(play(queue({reverse:true}))),values(compiled).reverse());
  const chained=play(queue({mode:'pingpong',cycles:2},items));
  const left=chained.filter(e=>e.depth===6 && !e.hold);
  assert.equal(left.length,37);
  assert.deepEqual(values(left.slice(0,1)),values(left.slice(-1)));
  assert.deepEqual([left[9].x,left[9].y],[650,200]);
  // An obstacle in the last step of the last pass must reject the entire batch.
  const late=staggerMotion(queue({mode:'loop',cycles:2},items),{original:8,overwrite:true,
    read:(d,n)=>d===6 && n===23 ? {prior:{remove:true}} : read(d,n)});
  assert.deepEqual(late,{error:'limit',frame:23,depth:6});
  assert.equal(motionSchedule(items,1,[],0,'layers'),null);
  assert.equal(motionSchedule(items,1,[...steps,...slide(1)],0,'layers'),null);
  const big={...preset,scale:100};
  const tooBig=motionSchedule([first],2,Array(3).fill({preset:big,length:3}),0,'layers');
  assert.equal(staggerMotion(tooBig,{read,original:8}).error,'invalidTransform');
  assert.equal(staggerMotion(motionSchedule([first],2,[...steps,{preset:null,length:2}],0,'layers'),
    {read,original:8}).error,'presetBounds');
  console.log('Chained poses, FX carry, shared keys, staggered returns and late conflicts passed.');

  const build=(parts,global)=>motionSchedule([first],2,parts,0,'layers',global);
  const invert={...steps[0],reverse:true};
  assert.deepEqual(values(play(build([invert]))),reverse);
  assert.deepEqual(values(play(build([...steps,invert]))),[...forward,...reverse.slice(1)]);
  const collapsed={...steps[0],preset:{...animated,scale:0}};
  const restore=play(build([collapsed,{...collapsed,reverse:true}]));
  assert.deepEqual(values(restore.slice(0,5)),values(restore.slice(4)).reverse());
  const local=[...slide(5),{preset:rise,length:3,reverse:true,mode:'pingpong',cycles:2},
    {...slide(3)[0],mode:'loop',cycles:2,withEffects:false}];
  const samples=play(build(local));
  assert.deepEqual(samples.filter(e=>e.endpoint).map(e=>[e.frame,e.x,e.y]),
    [[2,250,200],[6,550,200],[8,550,500],[10,550,200],[12,550,500],[14,550,200],
      [16,850,200],[17,550,200],[19,850,200]]);
  assert.deepEqual(values(samples.slice(4,7)),values(samples.slice(6,9)).reverse());
  assert.deepEqual(values(samples.slice(4,5)),values(samples.slice(12,13)));
  assert.deepEqual(values(play(build(local,{reverse:true,mode:'pingpong'}))),
    [...values(samples).reverse(),...values(samples.slice(1))]);
  assert.equal(build([...steps,{...invert,mode:'loop',cycles:65535}]),null);
  assert.equal(build([...steps,{...invert,mode:'loop',cycles:0}]),null);
  console.log('Independent step reversal, collapsed transforms, nested loops and local playback bounds passed.');

  const scrubPlan=build(local,{mode:'pingpong',cycles:2,reverse:true});
  const preview=prepareSequence(first,2,scrubPlan), saved=play(scrubPlan);
  assert.ok(preview.maxScale>=2);
  const lines=preview.traces();
  assert.equal(lines.length,3);
  assert.deepEqual(lines[0].at(-1),lines[1].at(-1));
  assert.deepEqual(lines[1].at(-1),lines[2][0]);
  // Seek across returns in arbitrary order, then compare every frame.
  for (const n of [12,0,6,saved.length-1,12,...saved.keys()]) {
    const {pose,style,endpoint,step}=preview.sample(n);
    assert.deepEqual([pose.x,pose.y,pose.matrix,style,endpoint],
      [saved[n].x,saved[n].y,saved[n].matrix,saved[n].effects,saved[n].endpoint]);
    assert.ok(step>=0 && step<local.length);
  }
  assert.equal(preview.sample(0).step,2);
  assert.equal(preview.sample(17).step,0);
  console.log('Scrubbing and automatic preview match all written transforms, FX and turnarounds.');

  const timed=[{...steps[0],pause:3},{...invert,length:3,pause:1}];
  const pausedPlan=build(timed);
  assert.deepEqual(pausedPlan.spans.map(p=>p.offset),[0,7]);
  const held=play(pausedPlan);
  assert.deepEqual(held.filter(e=>e.hold).map(e=>e.frame),[7,8,9,12]);
  assert.deepEqual(held.filter(e=>e.endpoint).map(e=>e.frame),[2,6,11]);
  assert.deepEqual(values(held.slice(5,8)),Array(3).fill(forward.at(-1)));
  assert.deepEqual(values(held.slice(-2)),[forward[0],forward[0]]);
  assert.deepEqual(values(play(build(timed,{reverse:true}))),values(held).reverse());
  assert.deepEqual(values(play(build(timed,{mode:'pingpong'}))),[...values(held),...values(held).reverse().slice(1)]);
  assert.equal(play(build([{...steps[0],pause:4}]))[0].tween,undefined);
  for (const pause of [-1,.5,Infinity,NaN,65530]) assert.equal(build([{...steps[0],pause}]),null);
  assert.equal(build([{...steps[0],pause:65529}]).last,65535);
  const nested=play(build([{...steps[0],mode:'loop',cycles:2,pause:2},invert]));
  assert.deepEqual(nested.filter(e=>e.hold).map(e=>e.frame),[12,13]);
  console.log('Step pauses retain the complete pose across reversed, repeated and nested motion.');

  const memory=new Map();
  const storage={getItem:k=>memory.get(k),setItem:(k,v)=>memory.set(k,v)};
  const settings={mode:'pingpong',cycles:2,reverse:true};
  const draft={steps:[{...collapsed,mode:'once',cycles:2,reverse:false,pause:3},
    {...collapsed,mode:'loop',cycles:2,reverse:true,pause:1}],playback:settings,
    gap:4,order:'left',overwrite:true,first:18};
  const blueprint=captureSequence('  Retour  ',draft);
  assert.equal(blueprint.name,'Retour');
  assert.equal(blueprint.motions.length,1);
  assert.ok(!('overwrite' in blueprint) && !('first' in blueprint));
  assert.equal(storeSequence(storage,null,blueprint),null);
  assert.deepEqual([...memory.keys()],[sequenceStorage]);
  assert.equal(storeSequence(storage,null,{...blueprint,name:'RETOUR'}),'duplicate');
  const reopened=loadSequences(storage)[0],copy=restoreSequence(reopened);
  assert.equal(copy.steps[0].preset,copy.steps[1].preset);
  const animate=({steps,playback,gap,order})=>play(motionSchedule(items,2,steps,gap,order,playback));
  assert.deepEqual(animate(copy),animate(draft));
  copy.steps[0].preset.guide.path[1][0]+=100;
  assert.deepEqual(loadSequences(storage)[0],reopened);
  assert.equal(storeSequence(storage,reopened,{...reopened,name:'Reprise'}),null);
  assert.equal(storeSequence(storage,reopened,null),'stale');
  assert.throws(()=>storeSequence({...storage,setItem:()=>{throw Error('quota');}},null,blueprint),/quota/);
  assert.equal(loadSequences(storage)[0].name,'Reprise');
  assert.equal(storeSequence(storage,loadSequences(storage)[0],null),null);
  assert.deepEqual(loadSequences(storage),[]);
  console.log('Reusable sequences retain shared motions, timing and layer order across library changes.');

  const file=entries=>new Blob([sequenceFile(entries)]);
  const batch=file([blueprint,{...blueprint,name:'Autre'}]);
  assert.deepEqual(await importSequenceFiles(storage,[batch,batch]),{added:2,renamed:0,active:'Retour'});
  const imported=loadSequences(storage).find(s=>s.name==='Retour');
  assert.deepEqual(animate(restoreSequence(imported)),animate(draft));
  const conflictFile=file([{...blueprint,gap:12}]);
  assert.deepEqual(await importSequenceFiles(storage,[conflictFile]),{added:1,renamed:1,active:'Retour (2)'});
  assert.equal((await importSequenceFiles(storage,[conflictFile])).added,0);
  assert.equal(loadSequences(storage).find(s=>s.name==='Retour (2)').gap,12);
  const unchanged=memory.get(sequenceStorage);
  const incoming=file([{...blueprint,name:'Unrelated'}]);
  for (const corrupt of [
    entry=>entry.steps[0].motion=entry.motions.length,
    entry=>entry.steps[0].length=65536,
    entry=>entry.steps[0].pause=-1,
    entry=>entry.steps[0].reverse=1,
    entry=>entry.steps[0].withEffects='yes',
    entry=>entry.steps[0].mode='unknown',
    entry=>entry.order='random',
    entry=>entry.gap=1.5,
    entry=>entry.playback.cycles=0,
    entry=>entry.motions[0].guide.path[0][0]=42,
    entry=>entry.motions[0].finish.filters='???',
    entry=>entry.motions=[]
  ]) {
    const data=JSON.parse(sequenceFile([blueprint]));
    corrupt(data.presets[0]);
    await assert.rejects(importSequenceFiles(storage,[incoming,new Blob([JSON.stringify(data)])]));
    assert.equal(memory.get(sequenceStorage),unchanged);
  }
  for (const bad of [presetFile([animated]),sequenceFile([blueprint]).replace('"version":1','"version":2'),
    '{',new Uint8Array([0xff])]) await assert.rejects(importSequenceFiles(storage,[incoming,new Blob([bad])]));
  await assert.rejects(importSequenceFiles(storage,[{size:1024**3}]),RangeError);
  await assert.rejects(importSequenceFiles({...storage,setItem:()=>{throw Error('quota');}},[incoming]),/quota/);
  assert.equal(memory.get(sequenceStorage),unchanged);
  const sanitized=sequenceFile([{...blueprint,depth:9,overwrite:true,
    steps:blueprint.steps.map(s=>({...s,sourceFrame:4,character:86}))}]);
  assert.doesNotMatch(sanitized,/"(depth|overwrite|sourceFrame|character)"/);
  console.log('Portable sequence libraries, isolated imports, malformed data, conflicts and quota checks passed.');
  {
    const forwardStep={...slide(5)[0],mode:'once',cycles:1,reverse:false,pause:3};
    const clip={item:first,start:2,first:2,last:11,draft:{steps:[forwardStep,{...forwardStep,length:3,pause:0}],
      playback:{mode:'once',cycles:1,reverse:false},gap:0,order:'layers'}};
    const blocks=clipBlocks(clip,1,11);
    assert.deepEqual(blocks.map(b=>[b.from,b.to,b.pause]),[[2,6,false],[6,9,true],[9,11,false]]);
    const resize=editClip(clip,blocks[0],'resize',4);
    assert.equal(clipPlan(resize).rows[0].end,15);
    assert.equal(clipPlan(editClip(clip,blocks[1],'resize',-7)).rows[0].end,8);
    assert.equal(clipPlan(editClip(clip,blocks[1],'shift',2)).rows[0].start,4);
    assert.equal(editClip(clip,blocks[1],'resize',65535),null);
    assert.deepEqual(editClip(clip,blocks[1],'move',4).draft.steps.map(s=>s.pause),[0,3]);
    assert.deepEqual(editClip(clip,blocks[0],'move',6).draft.steps.map(s=>s.length),[3,5]);
    const loop={...clip,draft:{...clip.draft,playback:settings}};
    const all=copyBlocks(loop,new Set([1,0]));
    assert.deepEqual(all.draft.playback,settings);
    assert.deepEqual(all.draft.steps.map(s=>s.length),[5,3]);
    assert.equal(all.draft.steps[0].preset,all.draft.steps[1].preset);
    assert.notEqual(all.draft.steps[0].preset,forwardStep.preset);
    assert.equal(pastePlan(all,7,65535,null),null);
    const single=copyBlocks(clip,new Set([0]));
    const source={original:11,read:(_,n)=>({source:[1,10,0,'Right',[1,0,0,1,250,200]],
      prior:{frame:n,depth:8,x:n*25,y:0,motion:true,hold:false,spanStart:2,effects:emptyEffects}})};
    const part=takeBlocks(clip,new Set([0]),source);
    assert.equal(part.remaining.draft.steps.length,1);
    assert.equal(part.edits.length,10);
    assert.ok(part.edits.at(-1).hold);
    const taken=takeBlocks(clip,new Set([0,1]),source);
    assert.ok(taken.edits.every(e=>e.reset));
    assert.equal(taken.remaining,undefined);
    const baked=takeBlocks(clip,new Set([0,1]),{original:11,read:(_,n)=>({
      source:[n,10,0,'Right',[1,0,0,1,n*30,40]]})});
    assert.ok(baked.edits.every(e=>e.x===250 && e.y===200 && !e.motion && !e.tween));
    assert.equal(clip.draft.steps.length,2);
    const intoBlank=pastePlan(single,7,22,null);
    const blank=staggerMotion(intoBlank,{original:1,read:()=>({})});
    assert.equal(blank.last,29);
    assert.ok(blank.edits.every(e=>e.depth===7 && e.character===first.character && !e.name));
    const target={...first,x:-200,name:'Other',character:9};
    const onto=pastePlan(single,5,4,target);
    const moved=staggerMotion(onto,{original:18,read:()=>({source:[1,9]})});
    assert.equal(moved.edits[0].x,target.x);
    assert.equal(moved.edits.at(-1).x-blank.edits.at(-1).x,target.x-first.x);
    assert.equal(moved.edits.filter(e=>e.hold).length,3);
    assert.equal(staggerMotion(onto,{original:18,read:(_,n)=>({source:[n===7?7:1,9]})}).error,'limit');
    const back=clipBlocks(loop,1,39);
    assert.equal(back.length,12);
    assert.equal(back[0].back,true);
    assert.equal(editClip(loop,back[0],'resize',-1).draft.steps[0].length,6);
    const row=JSON.parse(JSON.stringify(clipData(resize,8)));
    const poses=play(clipPlan(resize));
    const read=(d,n)=>({character:first.character,...poses[n-2]});
    assert.ok(readClip(row,15,read));
    assert.ok(!readClip(row,15,(d,n)=>({...read(d,n),x:0})));
    assert.ok(!readClip(row,14,read));
    const conflict=staggerMotion(clipPlan(resize),{retime:true,original:15,refining:n=>n<=clip.last,
      read:(d,n)=>({source:[n===13?13:1,first.character]})});
    assert.equal(conflict.frame,13);
    console.log('Direct motion and pause retiming, mirrored handles, stale metadata and key conflicts passed.');
  }
}

{
  const filters=Array.from({length:8},(_,kind)=>newFilter(kind));
  const wire=encodeFilters(filters), decoded=decodeFilters(wire);
  assert.equal(encodeFilters(decoded),wire);
  assert.deepEqual(decoded.map(f=>f.kind),[0,1,2,3,4,5,6,7]);
  // A real SWF FILTERLIST has UI8 count, UI8 kind, two 16.16 fixed radii
  // and a five-bit quality field for BlurFilter.
  const blur=Buffer.from([1,1,0,0,6,0,0,0,3,0,16]).toString('base64');
  assert.deepEqual(decodeFilters(blur),[{kind:1,x:6,y:3,flags:16}]);
  assert.throws(()=>decodeFilters('AQE='),RangeError);
  assert.throws(()=>decodeFilters('AQk='),RangeError);
  const finish={color:[0,256,256,128,255,0,0,0],blend:4,filters:blur};
  const sample=effectSampler(null,finish,0.6);
  assert.deepEqual(sample(0),emptyEffects);
  assert.deepEqual(sample(1),finish);
  const half=sample(.5);
  assert.deepEqual(half.color,[128,256,256,192,128,0,0,0]);
  assert.equal(half.blend,1);
  assert.equal(sample(.25,.6).blend,4);
  assert.deepEqual(decodeFilters(half.filters),[{kind:1,x:3,y:1.5,flags:16}]);
  const drop=effectSampler({color:identity,filters:wire},emptyEffects)(.5);
  assert.equal(decodeFilters(drop.filters)[0].strength,.5);
  const source=[1,4,0,'clip',[1,0,0,1,0,0],0,0,finish];
  assert.equal(effectsAt(source),finish);
  assert.ok(!effectsAt(source,{character:8}));
  const pose=snapshotKey(1,source);
  assert.equal(swapPose({frame:1,depth:1,pose},8,true).effects,finish);
  assert.equal(symbolParts([pose],{x:0,y:0,width:1,height:1},0,false).instances[0].effects,finish);
  assert.equal(snapshotKey(1,source,{effects:emptyEffects}).effects,emptyEffects);
  console.log('Eight SWF filter formats, color interpolation, blend timing and appearance transfer passed.');
}

{
  const pose={character:7,matrix:[-1,0,0.25,2],x:15,y:60,name:'orb',sourceFrame:1,sourceDepth:2};
  const cells=new Map([['9:2',{depth:2,frame:9}],['4:2',{depth:2,frame:4}],['7:5',{depth:5,frame:7}]]);
  const span=editSpan(1,20,cells);
  assert.equal(span.first,4);
  assert.equal(span.last,9);
  assert.ok(inSpan(span,2,9) && !inSpan(span,2,5) && !inSpan(span,5,9));
  const read=(d,n)=>n===6 ? null : {...pose,x:n*25};
  const blocked=d=>d===5;
  assert.deepEqual(collectFrames(span,[],read,blocked).map(t=>t.frame),[9,4]);
  const targets=collectFrames(editSpan(7,4),[2,5],read,blocked);
  assert.deepEqual(targets.map(t=>t.frame),[4,5,7]);
  assert.deepEqual(targets.map(t=>adjustPose(t.pose,60,0,1,1,0).x),[160,185,235]);
  assert.equal(collectFrames(span,[],read,blocked,1),null);
  assert.equal(collectFrames(editSpan(1,65535),[2,3],read,blocked),null);
  assert.deepEqual(adjustPose(pose,40,-10,2,0.5,90),{x:55,y:50,matrix:[-0,-2,-1,.125]});
  assert.equal(adjustPose(pose,2**30,0,1,1,0),null);
  const swap=swapPose(targets[0],8,true,{motion:true,tween:{end:7}});
  assert.equal(swap.name,pose.name);
  assert.equal(swap.character,8);
  assert.equal(swap.x,100);
  assert.deepEqual(swap.matrix,pose.matrix);
  assert.notEqual(swap.matrix,pose.matrix);
  assert.equal(swap.sourceDepth,2);
  assert.equal(swap.sourceFrame,1);
  assert.equal(swap.tween.end,7);
  assert.ok(swap.replace && swap.motion);
  const clip={type:'MovieClip',character:7};
  const staged={instances:[{character:11,frame:2,depth:1}]};
  const copy=duplicateDefinition(12,'Copy',clip,null,staged);
  assert.equal(copy.copyOf,7);
  const second=duplicateDefinition(13,'Second',{...clip,character:12},copy,{instances:[]});
  assert.deepEqual(second.snapshots,[staged,{instances:[]}]);
  assert.equal(copy.snapshots.length,1);
  const parts={id:11,source:0,instances:[pose]};
  const draft=duplicateDefinition(14,'Parts',clip,parts);
  assert.deepEqual(draft.instances,[pose]);
  assert.ok(!draft.copyOf);
  const library=new Map([[11,parts],[12,copy],[13,second]]);
  assert.deepEqual(usedSymbols(library,[13],[]).map(d=>d.id),[11,13]);
  console.log('Sparse edits, relative poses, symbol swaps and independent duplication snapshots passed.');
}

{
  const pair=regroup([], [7,3]);
  const nested=regroup(pair,[3,7,9]);
  assert.deepEqual(groupIndex(nested).get(3),[7,3,9]);
  assert.equal(regroup(nested,[7,3,9]),null);
  assert.equal(regroup(nested,[7,4]),null);
  assert.equal(regroup(nested,[9],true),null);
  assert.deepEqual(regroup(nested,[7,3,9],true),pair);
  assert.deepEqual(regroup(pair,[7,3],true),[]);
  const moved=retimeGroups(new Map([[1,nested],[2,pair]]),[1,2].flatMap(from=>
    [7,3].map(depth=>({depth,from,to:from+1}))));
  assert.deepEqual(moved.get(1),[]);
  assert.deepEqual(moved.get(2),pair);
  assert.deepEqual(moved.get(3),pair);
  assert.deepEqual(remapGroups(nested,d=>d===3?null:d+10),[[17,19]]);
  assert.deepEqual(remapGroups([[1,2,2,0],[1,3],[4,5]],d=>d),[[1,2],[4,5]]);
  const plan=distribute([7,5,3],[3,7],8);
  assert.deepEqual(plan.order,[9,7,5,8,3]);
  assert.deepEqual([...plan.destinations],[[7,9],[3,8]]);
  const remap=physicalDepths(plan.order);
  assert.ok(remap.get(9)>remap.get(5) && remap.get(5)>remap.get(8));
  assert.equal(distribute([1,2],[1,2],65535),null);
  assert.equal(distribute([1],[2],2),null);

  const poses=[{character:4,x:-200,y:40,matrix:[0,-1,-1,.25],name:'front',sourceFrame:7,sourceDepth:12},
    {character:3,x:25,y:37,matrix:[1,0,0,1],ratio:0}];
  const box={x:-250,y:-30,width:400,height:120};
  for (let r=0;r<9;++r) {
    const {x,y,instances}=symbolParts(poses,box,r,false);
    assert.equal(x,[-250,-50,150][r%3]);
    assert.equal(y,[-30,30,90][Math.floor(r/3)]);
    assert.deepEqual(instances.map(i=>i.depth),[1,2]);
    assert.equal(instances[1].sourceFrame,7);
    assert.equal(instances[1].sourceDepth,12);
    assert.equal(instances[1].name,'front');
    assert.equal(instances[0].ratio,0);
    for (const [j,p] of poses.entries()) {
      const local=instances[1-j];
      assert.equal(local.x+x,p.x);
      assert.equal(local.y+y,p.y);
      assert.deepEqual(local.matrix,p.matrix);
    }
  }
  assert.ok(!('name' in symbolParts(poses,box,4,true).instances[1]));
  const library=new Map([[5,{id:5,source:0,instances:poses}],[6,{id:6,source:0,instances:[{character:5}]}],
    [7,{id:7,source:6,instances:[]}]]);
  assert.deepEqual(usedSymbols(library,[],[]),[]);
  assert.deepEqual(usedSymbols(library,[7],[]).map(d=>d.id),[5,6,7]);
  assert.deepEqual(usedSymbols(library,[],[{scope:0,instances:[{character:6}]}]).map(d=>d.id),[5,6]);
  console.log('Nested groups, layer distribution, symbol registration and draft dependencies passed.');
}

{
  const box=bounds([{x:0,y:0,width:20,height:30},{x:80,y:30,width:20,height:20}]);
  assert.deepEqual(center(box),{x:50,y:25});
  assert.deepEqual(project(box,{a:0,b:2,c:-1,d:0,e:70,f:9}),{x:20,y:9,width:50,height:200});
  const drag={box,pivot:center(box),start:{x:100,y:50},handle:'se',scale:{x:1,y:1}};
  const resize=(keys={})=>transformGesture(drag,{x:200,y:70},keys).matrix;
  assert.deepEqual(resize(),[2,0,0,1.4,0,0]);
  assert.deepEqual(resize({shiftKey:true}),[2,0,0,2,0,0]);
  assert.deepEqual(resize({altKey:true}),[3,0,0,1.8,-100,-20]);
  const pose={matrix:[0,1,-1,.5],x:20,y:35};
  assert.deepEqual(applyTransform(resize({shiftKey:true}),pose),{matrix:[0,2,-2,1],x:40,y:70});
  const turn=transformGesture({...drag,handle:'rotate',start:{x:80,y:25}},{x:51,y:55},{shiftKey:true});
  const rotated=applyTransform(turn.matrix,pose);
  assert.equal(rotated.x,40);
  assert.equal(rotated.y,-5);
  assert.equal(rotated.matrix[0],-1);
  const shear=transformGesture({...drag,handle:'e'},{x:100,y:80},{ctrlKey:true});
  assert.equal(shear.matrix[1],.3);
  assert.equal(applyTransform([20000,0,0,1,1,2],pose),null);
  const index=alignmentIndex([{x:200,y:90,width:45,height:10}]);
  assert.equal(snap(index,'x',[223],1).delta,-.5);
  const guides=readRulers([{axis:'x',value:820},null,{axis:'z',value:200},{axis:'x',value:Infinity}]);
  assert.deepEqual(guides,[{axis:'x',value:820}]);
  const fixed=alignmentIndex([],guides);
  assert.equal(snap(fixed,'x',[822],3).delta,-2);
  assert.equal(snap(fixed,'y',[822],3),undefined);
  const move={...drag,index,handle:'move'};
  const near=transformGesture(move,{x:196,y:89},{});
  assert.deepEqual(near.matrix.slice(4),[100,40]);
  assert.equal(near.lines.length,2);
  assert.deepEqual(transformGesture(move,{x:196,y:89},{altKey:true}).matrix.slice(4),[96,39]);
  assert.deepEqual(transformGesture({...move,scale:{x:2,y:1}},{x:196,y:89},{}).matrix.slice(4),[96,40]);
  console.log('Free transforms, projections, constrained motion and alignment guides passed.');
}

const keys = [[2, 42, 0, 'orbit'], [8, 0, 0], [30, 7, 1, 'mask'], [65535, 7, 2]];
assert.equal(keyAt([], 1), undefined);
assert.equal(keyAt(keys, 1), undefined);
assert.equal(keyAt(keys, 2), keys[0]);
assert.equal(keyAt(keys, 7), keys[0]);
assert.equal(keyAt(keys, 8), keys[1]);
assert.equal(keyAt(keys, 65534), keys[2]);
assert.equal(keyAt(keys, 65535), keys[3]);

const source = [
  { kind: 'labels', depth: 0, keys: [[2, 0, 0, 'start']] },
  { kind: 'layer', depth: 5, keys },
  { kind: 'layer', depth: 1, keys: [[1, 21, 0]] }
];
const edits = new Map([
  ['3:5', { frame: 3, depth: 5, remove: true }],
  ['4:12', { frame: 4, depth: 12, character: 25 }]
]);
const sounds = new Map([[0, { frame: 3, character: 30 }], [1, { frame: 3, character: 31 }]]);
const view = previewRows(source, edits, sounds);
assert.deepEqual(view.rows.map(row => row.depth), [0, 0, 12, 5, 1]);
assert.deepEqual(view.changed, new Set([3, 4]));
assert.deepEqual(view.cues.get(3), ['#30', '#31']);
assert.equal(keyAt(view.rows[3].keys, 4), keys[0]);
assert.equal(previewRows(view.rows, edits, sounds).rows.filter(row => row.kind === 'sound').length, 1);
assert.deepEqual(previewRows(source, new Map(), new Map()).rows, source);
assert.equal(source.length, 3);
const layout = new Map([
  ['0:1', { depth: 1, from: 0, to: 0 }],
  ['2:5', { depth: 5, from: 2, to: 5 }]
]);
const edited = previewRows(source, new Map(), new Map(), layout, new Map([[6, true]]));
assert.deepEqual(edited.rows.map(row => row.depth), [0, 6, 5]);
assert.equal(edited.rows[2].keys[0][0], 5);
assert.equal(edited.rows[2].keys[0].sourceFrame, 2);
const original = [3, 42, 0, 'orbit', [1, 0, .5, 1, 7, 9], 0, 16384];
const snapshot = snapshotKey(5, original, { y: 0 });
assert.deepEqual(snapshot, { character: 42, keyframe: true, matrix: [1, 0, .5, 1], x: 7, y: 0,
  name: 'orbit', sourceFrame: 3, sourceDepth: 5, ratio: 16384 });
assert.deepEqual(snapshotKey(9, keys[2], snapshot), snapshot);
assert.equal(snapshotKey(9, keys[2], { character: 13 }).name, undefined);
assert.equal(snapshotKey(5, original, {}, true).name, undefined);
assert.equal(snapshotKey(5, original, { remove: true }), null);
assert.equal(snapshotKey(5, keys[1]), null);
assert.equal(snapshotKey(5, original, { character: 42, target: 7, ratio: 0 }).ratio, 0);
assert.deepEqual(orderedRows(view.rows.slice(), [1, 5]).map(row => row.depth), [0, 0, 12, 1, 5]);
assert.deepEqual(orderedRows(view.rows.slice(), [1, 12, 5]).map(row => row.depth), [0, 0, 1, 12, 5]);
assert.equal(Math.round(ease(0.5, 'smooth') * 65535), 32768);
assert.equal(ease(0.25, 'in'), 0.0625);
assert.equal(ease(0.25, 'out'), 0.4375);
assert.equal(keys[0][0], 2);
assert.equal(keyDestination(keys, 2, 7), true);
assert.equal(keyDestination(keys, 2, 8), false);
assert.equal(keyDestination(keys, 30, 6), false);
assert.equal(authoredAt([[2, 10]], 6, 5), undefined);
assert.equal(authoredAt([[2, 10], [8, 24]], 6, 5)[1], 10);
assert.equal(authoredAt([[2, 10], [8, 24]], 8, 5)[1], 24);
const start = { x: 0, y: -100, matrix: [1, 0, 0, 1] };
const end = { x: 200, y: 100, matrix: [-1, 0, 0, -1] };
const halfway = interpolate(start, end, 180, 0.5, 'linear');
assert.equal(halfway.x, 100);
assert.equal(halfway.y, 0);
assert.ok(Math.abs(halfway.matrix[1] - 1) < 1e-8);
assert.ok(Math.abs(halfway.matrix[2] + 1) < 1e-8);
assert.equal(interpolate(start, end, 180, 0.5, 'in').x, 50);
assert.equal(interpolate(start, end, 180, 0.5, 'out').x, 150);
assert.equal(interpolate(start, end, 180, 1, 'smooth'), end);
const skewed = [1, .2, .5, -2];
assert.ok(Math.abs(angleBetween(rotate(skewed, 175), rotate(skewed, -175)) - 10) < 1e-8);
assert.deepEqual(rotate(skewed, 0, 2), [2, .4, 1, -4]);
const arc = [[0,0], [0,-100], [100,-100], [100,0]];
const along = pathSampler(arc);
const subdivided = pathSampler(splitSegment(arc, 0));
for (let n = 0; n <= 100; ++n) {
  const [x,y] = along(n/100), [u,v] = subdivided(n/100);
  assert.ok(Math.hypot(x-u,y-v) < .03);
}
assert.deepEqual(along(0), arc[0]);
assert.deepEqual(along(1), arc[3]);
assert.deepEqual(pathSampler(Array(4).fill([17, 25]))(.4), [17, 25]);
const curve = [.5,0,.5,1];
const pose = interpolate(start, end, 180, .5, curve, along);
assert.deepEqual([pose.x,pose.y], [50,-75]);
assert.ok(ease(.25, curve) < .25 && ease(.75, curve) > .75);
assert.equal(ease(0, curve), 0);
assert.equal(ease(1, curve), 1);
assert.ok(validGuide({path:arc, easing:curve}));
assert.ok(!validGuide({path:arc.slice(1), easing:curve}));
assert.ok(!validGuide({path:arc, easing:[0,1,1,NaN]}));
const folders = new Map([[5,'Art'],[1,'Art']]);
const tracks = folded => organizeRows(source, folders, folded, new Map([[1,{}]])).map(row=>row.kind);
assert.deepEqual(tracks(new Set()), ['labels','folder','layer','guide','layer']);
assert.deepEqual(tracks(new Set(['Art'])), ['labels','folder']);
assert.deepEqual([...physicalDepths([1,5,3])], [[1,5],[5,3],[3,1]]);
console.log('Folder projection, depth remapping, guide subdivision and custom easing passed.');
const split = splitNear(arc, 50, -75);
assert.equal(split.index,3);
assert.equal(split.path.length,7);
const resampled = poseSampler({path:split.path, easing:curve});
const initial = poseSampler({path:arc, easing:curve});
for (let i=0; i<=20; ++i) assert.deepEqual(resampled(i/20), initial(i/20));
const bent = movePoint(splitSegment(arc,0),3,5,20,false);
assert.deepEqual(bent.slice(2,5),[[30,-55],[55,-55],[80,-55]]);
assert.deepEqual(movePoint(bent,2,0,10,true)[4],[80,-65]);
assert.deepEqual(bent[4],[80,-55]);
assert.deepEqual(panelRect({left:-50,top:650,width:480,height:180},
  {left:0,top:58,width:1000,height:600},true),{left:0,top:478,width:480,height:180});
const one = {depth:5,frame:2}, other = {depth:1,frame:4};
const rectangle = selectCells([],one,other,[5,1],true,false);
assert.equal(rectangle.size,6);
const sparse = selectCells(new Map([['2:5',one]]),one,other,[5,1],false,true);
assert.deepEqual(offsets([...sparse.values()],[5,1]).map(({row,offset})=>[row,offset]),[[0,0],[1,2]]);
assert.equal(selectCells(sparse,one,other,[5,1],false,true).size,1);
const rows = [{depth:5,keys:[[2],[3],[7]]},{depth:1,keys:[[4]]}];
const plan = (set,delta,lock=()=>false)=>retimePlan(rows,new Map(),set,delta,10,lock);
assert.equal(plan(sparse,1),null); // May not jump over the unselected key on frame 3.
assert.equal(plan(rectangle,1,d=>d===1),null);
assert.equal(plan(rectangle,-2),null);
assert.deepEqual(plan(rectangle,1).map(({depth,from,to})=>[depth,from,to]),[[5,2,3],[5,3,4],[1,4,5]]);
assert.equal(plan(rectangle,4),null);
console.log('On-stage path edits, floating panel geometry and multi-layer selection passed.');
console.log('Retiming, layer changes, tween rotations and easing passed.');
console.log('Timeline keys, held and removed frames, depth ordering and sound cues passed.');
