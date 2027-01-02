import { loadPresets, storePreset, makePreset, presetName, placePreset } from './timeline-presets.js';
import { importPresetFiles, exportPresetFile } from './timeline-preset-files.js';
import { sequencePanel } from './timeline-sequence-panel.js';
import { sequenceLibrary } from './timeline-sequence-library.js';
import { captureSequence, exportSequenceFile } from './timeline-sequences.js';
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

export function presetLibrary({labels,start,first,until,existing,locked,read,accept,version,items,currentPreset,preview,initial,step=0}) {
  const dialog=$('dialog'),name=$('name'),list=$('list'),status=$('status');
  let selected,confirm;
  const sequence=items && sequencePanel({labels,items,first,select,preview});
  let loaded,sourceName;
  const presets=new WeakMap();
  for (const id of ['library','store','import-sequence','export-sequence']) $(id).hidden=!sequence;
  $('import').textContent=sequence?labels.importStep:labels.importMotions;
  $('export').textContent=sequence?labels.exportStep:labels.exportMotion;
  if (sequence) {
    $('preview').after($('import'));
    const open=(saving,importing=false)=>{
      sequence.pause();
      sequenceLibrary({labels,saving,importing,active:loaded,draft:$('store').disabled?null:sequence.draft(),
        remember:(title,snapshot,before)=>{
          loaded=title;
          if (snapshot || sourceName===before) sourceName=title;
        },
        apply:(title,data)=>{
          sourceName=loaded=title;
          render(null,data);
          status.textContent=labels.sequenceLoaded+' · '+title;
        }});
    };
    $('library').onclick=()=>open(false);
    $('store').onclick=()=>open(true);
    $('import-sequence').onclick=()=>open(false,true);
    $('export-sequence').onclick=()=>transfer(async()=>{
      const current=captureSequence(sourceName??labels.sequenceTitle,sequence.draft());
      await exportSequenceFile([current]);
      status.textContent=labels.presetExported;
    },labels.presetWriteFailed);
  }
  const single=items?.length===1;
  dialog.classList.toggle('multi',!!sequence);
  dialog.classList.toggle('single',single);
  $('title').textContent=single?labels.sequenceTitle:sequence?labels.staggerTitle:labels.presets;
  $('hint').textContent=sequence?labels.sequenceHint+(single?'':' '+labels.staggerHint):labels.presetHint;
  $('apply').textContent=single?labels.applySequence:sequence?labels.staggerApply(items.length):labels.usePreset;
  for (const id of ['form','rename','remove','update']) $(id).hidden=!!sequence;
  $('fit').parentElement.hidden=!!sequence;
  $('preview').hidden=!sequence;
  $('track').hidden=$('sequence').hidden=!sequence;

  function cancel() {
    confirm=null;$('confirm').hidden=true;$('controls').hidden=false;
    $('apply').disabled=!selected;
    status.textContent='';
    status.classList.remove('error');
  }
  function select(preset) {
    selected=preset;cancel();
    for (const btn of list.querySelectorAll('button[data-name]'))
      btn.setAttribute('aria-pressed',presets.get(btn)===preset);
    name.value=preset?.name??'';
    for (const id of ['rename','remove','update','export','export-all']) $(id).disabled=!preset;
    $('fx').disabled=!preset?.finish;
    $('fx').checked=!!preset?.finish;
  }
  const choose=sequence?.choose??select;
  function apply() {
    if (!selected || confirm) return;
    const withEffects=$('fx').checked;
    const plan=sequence?.schedule();
    status.classList.add('error');
    if (sequence && !plan) {status.textContent=labels.presetBounds;return;}
    const steps=plan?.spans??[{preset:selected,withEffects}];
    if (version<8 && steps.some(({preset:{finish:fx},withEffects})=>
        withEffects && fx && (fx.blend>1 || fx.filters!=='AA=='))) {
      status.textContent=labels.legacyFx;return;
    }
    if (sequence) {
      const issue=accept(plan,$('overwrite').checked,sequence.draft());
      if (issue) { status.textContent=issue;return; }
    } else {
      const draft=placePreset(selected,first,start,$('fit').checked?until:null,withEffects);
      if (!draft) { status.textContent=labels.presetBounds;return; }
      accept(draft);
    }
    dialog.close();
  }
  function render(active,data) {
    list.replaceChildren();
    let items;
    try {items=loadPresets(localStorage);}
    catch {
      if (!data) { choose(null);status.textContent=labels.presetError;return; }
      items=[];
    }
    $('export-all').hidden=!!sequence;
    if (currentPreset) items.unshift(currentPreset);
    // Keep saved snapshots usable even if their original library entries
    // were renamed, changed or deleted. Do not write them to that library.
    const embedded=new Set();
    if (sequence) {
      const known=new Map(items.map(p=>[JSON.stringify(p),p])),resolved=new Map();
      for (const step of (data??sequence.draft()).steps) {
        const {preset}=step;
        if (!resolved.has(preset)) {
          const match=known.get(JSON.stringify(preset));
          resolved.set(preset,match??preset);
          if (!match) {
            embedded.add(preset);
            items.push(preset);
          }
        }
        step.preset=resolved.get(preset);
      }
    }
    if (!items.length) list.textContent=sequence?labels.staggerEmpty:labels.presetEmpty;
    for (const p of items) {
      const row=document.createElement('button');
      presets.set(row,p);
      row.type='button';row.dataset.name=p.name;
      row.toggleAttribute('data-current',p===currentPreset);
      const title=document.createElement('b'),info=document.createElement('small');
      title.textContent=title.title=p.name;
      info.textContent=[embedded.has(p)?labels.sequenceTitle:'',(p.duration+1)+' '+labels.presetFrames,
        labels.presetCurves(1+Object.keys(p.guide.curves??{}).length),
        p.orient?labels.orientPath:'',p.finish?'FX':''].filter(Boolean).join(' · ');
      row.append(thumbnail(p.guide),title,info);
      row.onclick=()=>choose(p);
      if (!sequence) row.ondblclick=apply;
      list.append(sequence?sequence.entry(p,row):row);
    }
    if (data) sequence.restore(data,data===initial?step:0);
    else choose(items.find(p=>p!==currentPreset && p.name===active)??items[0],!!active);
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
    sequence?.refresh();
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
    for (const id of ['update','rename','remove','yes','no','apply','close','import','export','export-all','store','library']) $(id).onclick=null;
    $('files').onchange=null;
    $('export-sequence').onclick=$('import-sequence').onclick=null;
    $('files').after($('import'));
    sequence?.close();
    $('form').onsubmit=name.oninput=dialog.onclose=null;
  };
  dialog.showModal();
  render(null,initial);
  if (single) $('mode').focus();
  else if (sequence) { $('gap').focus();$('gap').select(); }
  else { name.focus();name.select(); }
}
