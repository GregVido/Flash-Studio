import { presetName } from './timeline-presets.js';
import { sequenceTiming } from './timeline-stagger.js';
import { captureSequence, loadSequences, restoreSequence, storeSequence,
  exportSequenceFile, importSequenceFiles } from './timeline-sequences.js';

const $=id=>document.getElementById('sequence-'+id);

export function sequenceLibrary({labels,draft,apply,active,remember,saving,importing}) {
  const dialog=$('dialog'),list=$('list'),name=$('name'),status=$('status');
  let selected,confirm;
  const message=(text,error=false)=>{
    status.classList.toggle('error',error);
    status.textContent=text;
  };
  function cancel() {
    confirm=null;
    $('actions').hidden=false;
    $('confirm').hidden=true;
    $('load').disabled=!selected;
    message('');
  }
  function select(entry) {
    selected=entry;
    cancel();
    for (const row of list.children) row.setAttribute('aria-pressed',row.dataset.name===entry?.name);
    name.value=entry?.name??'';
    $('export-all').disabled=$('export').disabled=$('rename').disabled=$('remove').disabled=!entry;
    $('update').disabled=!draft || !entry;
  }
  function load() {
    if (!selected || confirm) return;
    apply(selected.name,restoreSequence(selected));
    dialog.close();
  }
  function render(activeName) {
    list.replaceChildren();
    let entries;
    try { entries=loadSequences(localStorage); }
    catch {select(null);message(labels.presetError,true);return;}
    if (!entries.length) list.textContent=labels.noSequences;
    for (const entry of entries) {
      const {steps,motions,playback}=entry;
      const row=document.createElement('button'),title=document.createElement('b');
      const detail=document.createElement('small'),duration=document.createElement('span');
      row.dataset.name=title.title=title.textContent=entry.name;
      detail.title=detail.textContent=steps.slice(0,6).map(s=>motions[s.motion].name+(s.pause?' Ⅱ '+s.pause:'')).join(' → ')+
        (steps.length>6?' → …':'');
      duration.textContent=sequenceTiming(steps,playback).timing.frames+' '+labels.presetFrames;
      row.append(title,detail,duration);
      row.onclick=()=>select(entry);
      row.ondblclick=load;
      list.append(row);
    }
    select(entries.find(s=>s.name===activeName)??entries[0]);
    list.querySelector('[aria-pressed=true]')?.scrollIntoView({block:'nearest'});
  }
  function save(before,create,snapshot=false) {
    cancel();
    let next;
    try {next=create();}
    catch {message(labels.presetInvalid,true);return;}
    try {
      const error=storeSequence(localStorage,before,next);
      if (error) {
        message(error==='duplicate'?labels.presetDuplicate:labels.presetStale,true);
        return;
      }
    } catch {message(labels.presetError,true);return;}
    remember(next?.name,snapshot,before?.name);
    render(next?.name);
    message(next?labels.sequenceSaved:labels.presetRemoved);
  }
  function ask(action,create,snapshot=false) {
    confirm=()=>save(selected,create,snapshot);
    $('actions').hidden=$('load').disabled=true;
    $('confirm').hidden=false;
    $('confirm').querySelector('b').textContent=action+' « '+selected.name+' » ?';
    $('yes').textContent=action;
    $('no').focus();
  }
  name.placeholder=labels.sequenceName;
  name.oninput=cancel;
  $('save').disabled=!draft;
  $('form').onsubmit=e=>{
    e.preventDefault();
    if (draft && !confirm) save(null,()=>captureSequence(name.value,draft),true);
  };
  $('rename').onclick=()=>{
    if (!presetName(name.value) || presetName(name.value)===selected.name) {name.focus();name.select();return;}
    save(selected,()=>({...selected,name:presetName(name.value)}));
  };
  $('update').onclick=()=>ask(labels.updatePreset,()=>captureSequence(selected.name,draft),true);
  $('remove').onclick=()=>ask(labels.removePreset,()=>null);
  async function transfer(operation,failure) {
    cancel();
    dialog.inert=true;
    dialog.oncancel=e=>e.preventDefault();
    try { await operation(); }
    catch (error) {
      if (error.name!=='AbortError') message(error.name==='QuotaExceededError'?labels.presetError:failure,true);
    } finally { dialog.inert=false;dialog.oncancel=null; }
  }
  $('import').onclick=()=>$('files').click();
  $('files').onchange=()=>{
    const files=[...$('files').files];
    $('files').value='';
    if (files.length) transfer(async()=>{
      const result=await importSequenceFiles(localStorage,files);
      render(result.active);
      message(labels.presetImported.replace('{added}',result.added).replace('{renamed}',result.renamed));
    },labels.invalidSequenceFile);
  };
  const write=all=>transfer(async()=>{
    await exportSequenceFile(all?loadSequences(localStorage):[selected]);
    message(labels.presetExported);
  },labels.presetWriteFailed);
  $('export').onclick=()=>write(false);
  $('export-all').onclick=()=>write(true);
  $('yes').onclick=()=>confirm?.();
  $('no').onclick=cancel;
  $('load').onclick=load;
  $('close').onclick=()=>dialog.close();
  dialog.onclose=()=>{
    list.replaceChildren();
    for (const id of ['update','rename','remove','yes','no','load','close','import','export','export-all']) $(id).onclick=null;
    $('files').onchange=null;
    $('form').onsubmit=name.oninput=dialog.onclose=null;
  };
  dialog.showModal();
  render(active);
  if (saving) {name.value='';name.focus();}
  else list.querySelector('[aria-pressed=true]')?.focus();
  if (importing) $('files').click();
}
