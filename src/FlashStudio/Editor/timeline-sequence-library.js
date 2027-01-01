import { presetName } from './timeline-presets.js';
import { sequenceTiming } from './timeline-stagger.js';
import { captureSequence, loadSequences, restoreSequence, storeSequence } from './timeline-sequences.js';

const $=id=>document.getElementById('sequence-'+id);

export function sequenceLibrary({labels,draft,apply,active,remember,saving}) {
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
    $('rename').disabled=$('remove').disabled=!entry;
    $('update').disabled=!draft || !entry;
  }
  function load() {
    if (!selected || confirm) return;
    apply(selected.name,restoreSequence(selected));
    dialog.close();
  }
  function render(title) {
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
      detail.title=detail.textContent=steps.map(s=>motions[s.motion].name+(s.pause?' Ⅱ '+s.pause:'')).join(' → ');
      duration.textContent=sequenceTiming(steps,playback).timing.frames+' '+labels.presetFrames;
      row.append(title,detail,duration);
      row.onclick=()=>select(entry);
      row.ondblclick=load;
      list.append(row);
    }
    select(entries.find(s=>s.name===title)??entries[0]);
    list.querySelector('[aria-pressed=true]')?.scrollIntoView({block:'nearest'});
  }
  function save(before,create) {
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
    remember(next?.name);
    render(next?.name);
    message(next?labels.sequenceSaved:labels.presetRemoved);
  }
  function ask(action,create) {
    confirm=()=>save(selected,create);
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
    if (draft && !confirm) save(null,()=>captureSequence(name.value,draft));
  };
  $('rename').onclick=()=>{
    if (!presetName(name.value) || presetName(name.value)===selected.name) {name.focus();name.select();return;}
    save(selected,()=>({...selected,name:presetName(name.value)}));
  };
  $('update').onclick=()=>ask(labels.updatePreset,()=>captureSequence(selected.name,draft));
  $('remove').onclick=()=>ask(labels.removePreset,()=>null);
  $('yes').onclick=()=>confirm?.();
  $('no').onclick=cancel;
  $('load').onclick=load;
  $('close').onclick=()=>dialog.close();
  dialog.onclose=()=>{
    list.replaceChildren();
    for (const id of ['update','rename','remove','yes','no','load','close']) $(id).onclick=null;
    $('form').onsubmit=name.oninput=dialog.onclose=null;
  };
  dialog.showModal();
  render(active);
  if (saving) {name.value='';name.focus();}
  else list.querySelector('[aria-pressed=true]')?.focus();
}
