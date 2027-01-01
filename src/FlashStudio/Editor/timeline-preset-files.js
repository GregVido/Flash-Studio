import { loadPresets, presetStorage, validPreset } from './timeline-presets.js';

const format='swfnova.motion-presets';
const version=1;
// This also bounds the memory used by a batch of files before touching storage.
const maxBytes=16*1024*1024;

// Keep the portable schema separate from the editor's undo and document data.
export function portable(p) {
  if (!validPreset(p) || typeof p.orient!=='boolean' || /[\u0000-\u001f]/.test(p.name) ||
      (p.finish!==null && (!p.finish || !p.finish.filters))) throw new TypeError('Invalid motion');
  const {name,duration,factor,rotation,turn,scale,scaleY,skew,orient,offset,at,finish}=p;
  const {path,easing,curves}=p.guide;
  return {name,duration,guide:{path,easing,curves},factor,turn,rotation,scale,scaleY,
    skew,orient,offset,at,finish:finish && {color:finish.color,filters:finish.filters,blend:finish.blend}};
}

export function libraryFile(format,items,normalize) {
  if (!items.length) throw new TypeError('Empty motion library');
  const text=JSON.stringify({format,version,presets:items.map(normalize)})+'\n';
  if (new TextEncoder().encode(text).length>maxBytes) throw new RangeError('Motion files too large');
  return text;
}

export const presetFile=items=>libraryFile(format,items,portable);

function parseFile(text,format,normalize) {
  const data=JSON.parse(text.replace(/^\uFEFF/,''));
  if (data?.format!==format || data.version!==version || !Array.isArray(data.presets) || !data.presets.length)
    throw new TypeError('Unsupported motion file');
  return data.presets.map(normalize);
}

// One atomic storage write after validating the entire selection. Keep the
// original when a name collides, and ignore identical copies on reimport.
export async function importLibraryFiles(storage,files,{format,key,normalize,load}) {
  if (!files.length || files.reduce((sum,f)=>sum+f.size,0)>maxBytes) throw new RangeError('Motion files too large');
  const incoming=[];
  for (const file of files) {
    const text=new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer());
    for (const entry of parseFile(text,format,normalize)) incoming.push(entry);
  }
  const items=load(storage);
  const used=new Map(items.map(p=>[p.name.toLowerCase(),p]));
  const copies=new Set(),numbers=new Map();
  let added=0,renamed=0,active;
  for (const p of incoming) {
    const root=p.name.toLowerCase();
    const signature=JSON.stringify({...p,name:root});
    if (copies.has(signature)) continue;
    let name=p.name, number=numbers.get(root)??1;
    while (used.has(name.toLowerCase())) {
      const previous=used.get(name.toLowerCase());
      if (JSON.stringify({...normalize(previous),name})===JSON.stringify({...p,name})) {
        name=previous.name;
        break;
      }
      const suffix=' ('+(++number)+')';
      name=p.name.slice(0,64-suffix.length).replace(/[\uD800-\uDBFF]$/,'').trimEnd()+suffix;
    }
    if (!used.has(name.toLowerCase())) {
      if (name!==p.name) renamed++;
      const next={...p,name};
      items.push(next);
      used.set(name.toLowerCase(),next);
      added++;
    }
    active??=name;
    numbers.set(root,number);
    copies.add(signature);
  }
  if (added) storage.setItem(key,JSON.stringify(items));
  return {added,renamed,active};
}

export const importPresetFiles=(storage,files)=>importLibraryFiles(storage,files,
  {format,key:presetStorage,normalize:portable,load:loadPresets});

export const exportPresetFile=items=>writeLibraryFile(items,presetFile(items),'.motion.json');

export async function writeLibraryFile(items,data,suffix) {
  const title=items.length===1 ? items[0].name.replace(/[<>:"/\\|?*]/g,'-') : 'SWF Nova';
  const suggestedName=title+suffix;
  const handle=await window.showSaveFilePicker({suggestedName,
    types:[{description:'SWF Nova',accept:{'application/json':['.json']}}]});
  const stream=await handle.createWritable();
  try {
    await stream.write(data);
    await stream.close();
  } catch (error) {
    await stream.abort().catch(()=>{});
    throw error;
  }
}
