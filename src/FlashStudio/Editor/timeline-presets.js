import { validProfile } from './timeline-profiles.js';
import { decodeFilters, emptyEffects } from './timeline-effects.js';

export const presetStorage='swfnova.timeline.motion-presets.v1';
export const presetName=value=>value.trim().normalize('NFC');
const validName=name=>typeof name==='string' && name.length>0 && name.length<=64 && name===presetName(name);
const sameName=(a,b)=>a.toLowerCase()===b.toLowerCase();

// Express the change of each local axis as a complex multiplier. This also
// captures shear and reflection when a tween ends on an imported SWF key.
function axisChange([x,y],[u,v]) {
  const size=x*x+y*y;
  if (!size) return [1,0];
  return [(x*u+y*v)/size,(x*v-y*u)/size];
}
function transfer([a,b,c,d],[x,y,u,v]) {
  return [a*x-b*y,a*y+b*x,c*u-d*v,c*v+d*u];
}

// Attach the end of a backwards path to an existing pose. Compute one
// complex multiplier per axis so reflections and shear are preserved.
export function attachEnd(from,to) {
  if ((!from[0] && !from[1]) || (!from[2] && !from[3])) return null;
  const change=[...axisChange(from,to),...axisChange(from.slice(2),to.slice(2))];
  return matrix=>transfer(matrix,change);
}

export function makePreset(name,first,start,profile,finishFx) {
  const {guide,last,rotation,scale,scaleY,skew,orient,offset,effects,at,target}=profile;
  const path=guide.path.map(([x,y])=>[x-start.x,y-start.y]);
  const factor=last===profile.end ?
    [...axisChange(start.matrix,target),...axisChange(start.matrix.slice(2),target.slice(2))] : [1,0,1,0];
  // Never retain an instance ID, library symbol, absolute depth or frame.
  return structuredClone({name:presetName(name),duration:last-first,
    guide:{path,easing:guide.easing,curves:guide.curves},factor,turn:last===profile.end?profile.turn:0,
    rotation,scale,scaleY,skew,orient,offset,at,
    finish:effects ? {...emptyEffects,...finishFx} : null});
}

export function validPreset(p) {
  if (!p || !validName(p.name) || !Number.isInteger(p.duration) || p.duration<1 || p.duration>65534 ||
      !p.guide || !validProfile({...p,last:p.duration+1,morph:false,effects:!!p.finish,
        target:p.factor,basis:[1,0,0,1],end:null}) ||
      p.guide.path[0][0]!==0 || p.guide.path[0][1]!==0 ||
      !Number.isFinite(p.offset) || Math.abs(p.offset)>360) return false;
  if (!p.finish) return true;
  const {color,filters,blend}=p.finish;
  if (!Number.isInteger(blend) || blend<1 || blend>14 || !Array.isArray(color) || color.length!==8 ||
      !color.every(n=>Number.isInteger(n) && n>=-16384 && n<=16383) || typeof filters!=='string' || filters.length>1400000)
    return false;
  try { decodeFilters(filters); } catch { return false; }
  return true;
}

export function placePreset(p,first,start,until,withEffects=true) {
  const last=until??first+p.duration;
  if (!validPreset(p) || !Number.isInteger(last) || last<=first || last>65535) return null;
  const guide=structuredClone(p.guide);
  guide.path=guide.path.map(([x,y])=>[start.x+x,start.y+y]);
  const target=transfer(start.matrix,p.factor);
  if (!target.every(v=>Number.isFinite(v) && Math.abs(v)<16384) ||
      guide.path.some(point=>point.some(v=>v < -1073741824 || v > 1073741823))) return null;
  return {last,end:last,guide,target,turn:p.turn,rotation:p.rotation,scale:p.scale,scaleY:p.scaleY,
    skew:p.skew?.slice()??[0,0],orient:p.orient,offset:p.offset,at:p.at,
    finish:withEffects?structuredClone(p.finish):null};
}

export function loadPresets(storage) {
  const text=storage.getItem(presetStorage);
  if (!text) return [];
  const rows=JSON.parse(text);
  if (!Array.isArray(rows) || !rows.every(validPreset)) throw new Error('Invalid motion library');
  return rows.sort((a,b)=>a.name.localeCompare(b.name,undefined,{numeric:true}));
}

// Re-read before writing so two open documents cannot overwrite each other's
// libraries. A failed quota check leaves both the stored and displayed list intact.
export function storePreset(storage,previous,next) {
  const items=loadPresets(storage);
  if (next && !validPreset(next)) return 'invalid';
  return storeNamedPreset(storage,presetStorage,items,previous,next);
}

export function storeNamedPreset(storage,key,items,previous,next) {
  const index=previous ? items.findIndex(p=>p.name===previous.name) : -1;
  if (previous && (index<0 || JSON.stringify(items[index])!==JSON.stringify(previous))) return 'stale';
  if (next && items.some((p,i)=>i!==index && sameName(p.name,next.name))) return 'duplicate';
  if (previous) items.splice(index,1);
  if (next) items.push(next);
  storage.setItem(key,JSON.stringify(items));
  return null;
}
