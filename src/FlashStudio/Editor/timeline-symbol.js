import { symbolParts } from './timeline-objects.js';

// Keep the selection frozen while the modal is open. Do not mutate the
// library or the undo stack until the native writer accepts the definition.
export function symbolDialog({labels, poses, stage, measure, frame, names, submit}) {
  const dialog=document.getElementById('symbol-dialog');
  const form=document.getElementById('symbol-form');
  const field=document.getElementById('definition-name');
  const grid=document.getElementById('registration-grid');
  const warning=document.getElementById('definition-warning');
  const taken=new Set(names.map(s=>s.trim().toLowerCase()));
  let suffix=1;
  while (taken.has('movieclip '+suffix)) ++suffix;
  form.reset();
  field.value='MovieClip '+suffix;
  warning.textContent='';
  const incompatible=poses.some(p=>p.target || p.ratio!=null);
  const buttons=form.querySelector('input[value="button"]');
  buttons.disabled=incompatible;
  const note=()=>{
    document.getElementById('definition-note').textContent =
      buttons.checked ? labels.buttonNote : incompatible ? labels.buttonMorph : labels.clipNote;
  };
  form.onchange=note;
  note();
  document.getElementById('parts-count').textContent=labels.parts(poses.length,frame);
  grid.replaceChildren();
  let selected=4;
  // A placement may still be waiting for its SVG. Measure the actual
  // selection as images arrive, then read the box once more at commit.
  const readOrigin=()=>{
    const {x,y}=symbolParts([],measure(),selected,false);
    document.getElementById('origin-readout').textContent='X '+x/20+'   ·   Y '+y/20+' px';
  };
  const previews=new MutationObserver(readOrigin);
  previews.observe(stage,{childList:true,subtree:true});
  for (let index=0;index<9;++index) {
    const point=document.createElement('button');
    point.type='button';
    point.title=point.ariaLabel=(index%3)*50+'% × '+Math.floor(index/3)*50+'%';
    point.onclick=()=>{
      selected=index;
      for (const cell of grid.children) cell.setAttribute('aria-pressed',cell===point);
      readOrigin();
    };
    grid.append(point);
  }
  grid.children[selected].click();
  document.getElementById('cancel-symbol').onclick=()=>dialog.close();
  field.oninput=()=>{warning.textContent='';};
  form.onsubmit=event=>{
    event.preventDefault();
    const name=field.value.trim();
    if (!name || taken.has(name.toLowerCase()) || /[\x00-\x1f]/.test(name)) {
      warning.textContent=labels.symbolConflict;
      field.focus();
      return;
    }
    const button=buttons.checked;
    dialog.close();
    submit(name,button,symbolParts(poses,measure(),selected,button));
  };
  dialog.onclose=()=>{
    previews.disconnect();
    form.onsubmit=form.onchange=field.oninput=null;
    grid.replaceChildren();
    dialog.onclose=null;
  };
  dialog.showModal();
  field.select();
}
