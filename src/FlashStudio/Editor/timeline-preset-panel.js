import { loadPresets, storePreset, makePreset, presetName, placePreset } from './timeline-presets.js';
import { importPresetFiles, exportPresetFile } from './timeline-preset-files.js';
import { pathPoint, pathSampler, timingAt } from './timeline-motion.js';

const $=id=>document.getElementById('preset-'+id);
const ns='http://www.w3.org/2000/svg';
function thumbnail(guide) {
  const icon=document.createElementNS(ns,'svg');
  icon.setAttribute('viewBox','0 0 90 44');
  const sample=pathSampler(guide.path);
  const trail=Array.from({length:65},(_,i)=>pathPoint(sample,timingAt(guide,i/64)));
  const xs=trail.map(p=>p[0]),ys=trail.map(p=>p[1]),x=Math.min(...xs),y=Math.min(...ys);
  const w=Math.max(...xs)-x,h=Math.max(...ys)-y;
  const scale=Math.min(74/Math.max(1,w),30/Math.max(1,h));
  const points=trail.map(([u,v])=>[45+(u-x-w/2)*scale,22+(v-y-h/2)*scale]);
  const path=document.createElementNS(ns,'path');
  path.setAttribute('d','M'+points.join('L'));
  path.setAttribute('fill','none');
  path.setAttribute('stroke','currentColor');
  path.setAttribute('stroke-width',1.8);
  icon.append(path);
  for (const n of [0,16,32,48,64]) {
    const dot=document.createElementNS(ns,'circle');
    dot.setAttribute('cx',points[n][0]);dot.setAttribute('cy',points[n][1]);
    dot.setAttribute('r',n%64===0?3.5:2);
    dot.setAttribute('fill',n===64?'#40beae':'currentColor');
    icon.append(dot);
  }
  return icon;
}

export function presetLibrary({labels,start,first,until,existing,locked,read,accept,version}) {
  const dialog=$('dialog'),name=$('name'),list=$('list'),status=$('status');
  let selected,confirm;
  function cancel() {
    confirm=null;$('confirm').hidden=true;$('controls').hidden=false;
    $('apply').disabled=!selected;
    status.textContent='';
  }
  function choose(preset) {
    selected=preset;cancel();
    for (const btn of list.querySelectorAll('button'))
      btn.setAttribute('aria-pressed',btn.dataset.name===preset?.name);
    name.value=preset?.name??'';
    for (const id of ['rename','remove','update','export','export-all']) $(id).disabled=!preset;
    $('fx').disabled=!preset?.finish;
    $('fx').checked=!!preset?.finish;
  }
  function apply() {
    if (!selected || confirm) return;
    const draft=placePreset(selected,first,start,$('fit').checked?until:null,$('fx').checked);
    if (!draft) { status.textContent=labels.presetBounds;return; }
    if (version<8 && draft.finish && (draft.finish.blend>1 || draft.finish.filters!=='AA==')) {
      status.textContent=labels.legacyFx;return;
    }
    accept(draft);
    dialog.close();
  }
  function render(active) {
    list.replaceChildren();
    let items;
    try {items=loadPresets(localStorage);}
    catch {choose(null);status.textContent=labels.presetError;return;}
    if (!items.length) list.textContent=labels.presetEmpty;
    for (const p of items) {
      const row=document.createElement('button');
      row.type='button';row.dataset.name=p.name;
      const title=document.createElement('b'),info=document.createElement('small');
      title.textContent=title.title=p.name;
      info.textContent=[(p.duration+1)+' '+labels.presetFrames,
        labels.presetCurves(1+Object.keys(p.guide.curves??{}).length),
        p.orient?labels.orientPath:'',p.finish?'FX':''].filter(Boolean).join(' · ');
      row.append(thumbnail(p.guide),title,info);
      row.onclick=()=>choose(p);
      row.ondblclick=apply;
      list.append(row);
    }
    choose(items.find(p=>p.name===active)??items[0]);
    list.querySelector('[aria-pressed=true]')?.scrollIntoView({block:'nearest'});
  }
  function save(before,after) {
    cancel();
    try {
      const error=storePreset(localStorage,before,after);
      if (error) {
        status.textContent=({invalid:labels.presetInvalid,duplicate:labels.presetDuplicate,stale:labels.presetStale})[error];
        return;
      }
    } catch {status.textContent=labels.presetError;return;}
    render(after?.name);
    status.textContent=after?labels.presetSaved:labels.presetRemoved;
  }
  function ask(action,next) {
    if (!selected) return;
    confirm=()=>save(selected,next);
    $('controls').hidden=true;$('confirm').hidden=false;$('apply').disabled=true;
    $('confirm').querySelector('b').textContent=action+' « '+selected.name+' » ?';
    $('yes').textContent=action;
    $('no').focus();
  }
  const snapshot=title=>{
    const {profile,finishFx}=read();
    return makePreset(title,first,start,profile,finishFx);
  };
  async function transfer(operation,errorMessage) {
    cancel();
    dialog.inert=true;
    dialog.oncancel=event=>event.preventDefault();
    try { await operation(); }
    catch (error) {
      if (error.name!=='AbortError') status.textContent=error.name==='QuotaExceededError'?labels.presetError:errorMessage;
    } finally { dialog.inert=false;dialog.oncancel=null; }
  }
  async function readFiles() {
    const files=[...$('files').files];
    $('files').value='';
    if (!files.length) return;
    const result=await importPresetFiles(localStorage,files);
    render(result.active);
    status.textContent=labels.presetImported.replace('{added}',result.added).replace('{renamed}',result.renamed);
  }
  function write(all) {
    return transfer(async()=>{
      await exportPresetFile(all?loadPresets(localStorage):[selected]);
      status.textContent=labels.presetExported;
    },labels.presetWriteFailed);
  }
  $('import').onclick=()=>$('files').click();
  $('files').onchange=()=>transfer(readFiles,labels.presetImportFailed);
  $('export').onclick=()=>write(false);
  $('export-all').onclick=()=>write(true);
  name.placeholder=labels.presetName;
  name.oninput=cancel;
  $('fit').checked=existing;
  $('fit').disabled=locked;
  $('form').onsubmit=e=>{e.preventDefault();save(null,snapshot(name.value));};
  $('update').onclick=()=>ask(labels.updatePreset,snapshot(selected.name));
  $('rename').onclick=()=>{
    if (selected.name===presetName(name.value)) {name.focus();name.select();return;}
    save(selected,{...selected,name:presetName(name.value)});
  };
  $('remove').onclick=()=>ask(labels.removePreset,null);
  $('yes').onclick=()=>confirm?.();
  $('no').onclick=cancel;
  $('apply').onclick=apply;
  $('close').onclick=()=>dialog.close();
  dialog.onclose=()=>{
    list.replaceChildren();
    for (const id of ['update','rename','remove','yes','no','apply','close','import','export','export-all']) $(id).onclick=null;
    $('files').onchange=null;
    $('form').onsubmit=name.oninput=dialog.onclose=null;
  };
  dialog.showModal();
  render();
  name.focus();name.select();
}
