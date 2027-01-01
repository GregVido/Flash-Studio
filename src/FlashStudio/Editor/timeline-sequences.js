import { presetName, storeNamedPreset } from './timeline-presets.js';
import { portable as portableMotion, importLibraryFiles, libraryFile, writeLibraryFile } from './timeline-preset-files.js';
import { sequenceTiming } from './timeline-stagger.js';

export const sequenceStorage='swfnova.timeline.motion-sequences.v1';
const format='swfnova.motion-sequences';

function requireValid(value) {
  if (!value) throw new TypeError('Invalid motion sequence');
}

function controls({mode,cycles,reverse}) {
  requireValid(['once','loop','pingpong'].includes(mode) && typeof reverse==='boolean' &&
    Number.isInteger(cycles) && cycles>=1 && cycles<=32767);
  return {mode,cycles,reverse};
}

// Embed immutable, relative motions, never references to local library names,
// document IDs, absolute frame numbers or permission to replace existing keys.
export function portableSequence({name,motions,steps,playback,gap,order}) {
  requireValid(typeof name==='string' && name.length && name.length<=64 &&
    name===presetName(name) && !/[\u0000-\u001f]/.test(name));
  requireValid(Array.isArray(steps) && steps.length>0 && steps.length<=65534 &&
    Array.isArray(motions) && motions.length>0 && motions.length<=steps.length);
  requireValid(Number.isInteger(gap) && gap>=0 && gap<=65533 &&
    ['layers','reverse','right','left','down','up'].includes(order));
  const library=motions.map(portableMotion),used=new Set();
  const rows=steps.map(step=>{
    const {motion,length,pause,withEffects}=step;
    requireValid(Number.isInteger(motion) && motion>=0 && motion<library.length &&
      Number.isInteger(pause) && pause>=0 && typeof withEffects==='boolean' &&
      (!withEffects || library[motion].finish));
    used.add(motion);
    return {motion,length,pause,withEffects,...controls(step)};
  });
  const settings=controls(playback);
  requireValid(used.size===library.length && sequenceTiming(rows,settings));
  return {name,motions:library,steps:rows,playback:settings,gap,order};
}

export function captureSequence(name,{steps,playback,gap,order}) {
  const motions=[],indices=new Map();
  const rows=steps.map(({preset,...step})=>{
    if (!indices.has(preset)) {
      indices.set(preset,motions.length);
      motions.push(preset);
    }
    return {...step,motion:indices.get(preset)};
  });
  return structuredClone(portableSequence({name:presetName(name),motions,steps:rows,playback,gap,order}));
}

export function restoreSequence(entry) {
  const {motions,steps,playback,gap,order}=structuredClone(portableSequence(entry));
  // Repeated steps need the same motion object to retrace non-invertible poses.
  return {steps:steps.map(({motion,...step})=>({...step,preset:motions[motion]})),playback,gap,order};
}

export function loadSequences(storage) {
  const raw=storage.getItem(sequenceStorage);
  if (!raw) return [];
  const entries=JSON.parse(raw).map(portableSequence);
  requireValid(new Set(entries.map(s=>s.name.toLowerCase())).size===entries.length);
  return entries.sort((a,b)=>a.name.localeCompare(b.name,undefined,{numeric:true}));
}

export function storeSequence(storage,previous,next) {
  const entries=loadSequences(storage);
  return storeNamedPreset(storage,sequenceStorage,entries,previous,next && portableSequence(next));
}

export const sequenceFile=entries=>libraryFile(format,entries,portableSequence);
export const exportSequenceFile=entries=>writeLibraryFile(entries,sequenceFile(entries),'.sequence.json');
export const importSequenceFiles=(storage,files)=>importLibraryFiles(storage,files,
  {format,key:sequenceStorage,normalize:portableSequence,load:loadSequences});
