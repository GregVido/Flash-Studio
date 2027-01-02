import { motionSchedule, sequenceTiming } from './timeline-stagger.js';
import { sequencePreview } from './timeline-sequence-preview.js';

const $=id=>document.getElementById('preset-'+id);

function command(icon,label,action,disabled=false) {
  const button=document.createElement('button');
  button.type='button';
  button.textContent=icon;
  button.title=button.ariaLabel=label;
  button.onclick=action;
  button.disabled=disabled;
  return button;
}

// Only the order and playback settings are mutable. A step keeps its own
// duration and FX switch, even for several uses of the same preset.
export function sequencePanel({labels,items,first,select,preview}) {
  const steps=[],single=items.length===1;
  const player=sequencePreview(labels,preview,single);
  let active=0,cycles=2;
  $('gap').parentElement.hidden=$('order').parentElement.hidden=single;
  $('gap').value=single?0:2;
  $('order').value='layers';
  $('mode').value='once';
  $('cycles').value=1;
  $('cycles').disabled=true;
  $('reverse').checked=$('overwrite').checked=false;
  $('detail').append($('fx').parentElement);
  $('step-mode').replaceChildren(...Array.from($('mode').options,o=>o.cloneNode(true)));

  const draft=()=>({steps,gap:$('gap').valueAsNumber,order:$('order').value,
    playback:{mode:$('mode').value,cycles:$('cycles').valueAsNumber,reverse:$('reverse').checked}});
  const schedule=()=>{
    const {gap,order,playback}=draft();
    return motionSchedule(items,first,steps,gap,order,playback);
  };
  function refresh() {
    const once=$('mode').value==='once';
    if (once!==$('cycles').disabled) {
      if (once) cycles=$('cycles').valueAsNumber||2;
      $('cycles').value=once?1:cycles;
      $('cycles').disabled=once;
    }
    $('bars').replaceChildren();
    $('status').textContent='';
    $('status').classList.remove('error');
    const plan=schedule();
    player.update(plan);
    $('export-sequence').disabled=$('store').disabled=!plan && !(sequenceTiming(steps,draft().playback) && $('gap').validity.valid);
    $('apply').disabled=!plan;
    $('summary').textContent=plan?labels.staggerRange(first,plan.last):steps.length?labels.presetBounds:'';
    const ranges=$('steps').querySelectorAll('small');
    for (const [i,range] of ranges.entries()) {
      const span=plan?.spans[i];
      const offset=span && (plan.timing.reverse ? plan.timing.length-span.offset-span.clock.frames : span.offset);
      const frames=span ? (first+offset)+' → '+(first+offset+span.clock.frames-1) : '—';
      const {mode,cycles,withEffects,reverse,pause}=steps[i];
      const playback=mode==='once'?'':(mode==='loop'?'↻':'⇄')+' × '+(cycles||'—');
      range.textContent=[reverse?'←':'',playback,withEffects?'FX':'',frames,pause?'Ⅱ '+pause:''].filter(Boolean).join(' · ');
    }
    if (!plan || single) return;
    const span=plan.last-first+1;
    for (const {item,start,end} of plan.rows) {
      const row=document.createElement('li'),title=document.createElement('span');
      const bar=document.createElement('i'),range=document.createElement('b');
      title.textContent=title.title=item.depth+' · '+item.label;
      range.textContent=start+' → '+end;
      bar.style.setProperty('--start',(start-first)*100/span+'%');
      bar.style.setProperty('--length',(end-start+1)*100/span+'%');
      row.append(title,bar,range);
      $('bars').append(row);
    }
  }

  function focusStep(index) {
    active=index;
    const step=steps[index];
    select(step?.preset);
    $('length').disabled=!step;
    $('length').value=Number.isInteger(step?.length)?step.length:'';
    $('pause').disabled=!step;
    $('pause').value=Number.isInteger(step?.pause)?step.pause:'';
    $('fx').checked=!!step?.withEffects;
    $('local').hidden=!step || (steps.length===1 && !step.reverse && step.mode==='once');
    $('step-reverse').checked=!!step?.reverse;
    $('step-mode').value=step?.mode??'once';
    $('step-cycles').disabled=$('step-mode').value==='once';
    $('step-cycles').value=$('step-cycles').disabled?1:step.cycles||'';
    for (const [i,row] of Array.from($('steps').children).entries())
      row.firstElementChild.setAttribute('aria-pressed',i===active);
    $('steps').children[active]?.scrollIntoView({block:'nearest'});
    refresh();
  }
  function move(from,to) {
    steps.splice(to,0,steps.splice(from,1)[0]);
    render(to);
  }
  function render(index) {
    const list=$('steps');
    list.replaceChildren();
    steps.forEach((step,i)=>{
      const row=document.createElement('li'),title=(i+1)+' · '+step.preset.name;
      const button=command('',title,()=>focusStep(i));
      const text=document.createElement('b');
      text.textContent=title;
      button.append(text,document.createElement('small'));
      row.append(button,
        command('↑',labels.upStep,()=>move(i,i-1),i===0),
        command('↓',labels.downStep,()=>move(i,i+1),i===steps.length-1),
        command('⧉',labels.copyStep,()=>{steps.splice(i+1,0,{...step});render(i+1);}),
        command('×',labels.dropStep,()=>{steps.splice(i,1);render(Math.min(i,steps.length-1));},steps.length===1));
      list.append(row);
    });
    focusStep(index);
  }
  function choose(preset,append=false) {
    if (!preset) { render(active);return; }
    if (!append && preset===steps[active]?.preset) return;
    const index=append?steps.length:active;
    steps[index]={mode:'once',cycles:2,reverse:false,preset,length:preset.duration+1,
      pause:steps[index]?.pause??0,withEffects:!!preset.finish};
    render(index);
  }
  $('detail').oninput=event=>{
    const step=steps[active];
    if (!step) return;
    step.length=$('length').valueAsNumber;
    step.pause=$('pause').valueAsNumber;
    step.withEffects=$('fx').checked;
    step.reverse=$('step-reverse').checked;
    step.mode=$('step-mode').value;
    if (event.target===$('step-cycles')) step.cycles=$('step-cycles').valueAsNumber;
    if (event.target===$('step-mode')) {
      $('step-cycles').disabled=step.mode==='once';
      $('step-cycles').value=step.mode==='once'?1:step.cycles||'';
    }
    refresh();
  };
  $('sequence').oninput=refresh;
  return {choose,schedule,refresh,draft,pause:player.pause,
    restore(data,index=0) {
      steps.length=0;
      for (const step of data.steps) steps.push(step);
      $('gap').value=data.gap;
      $('order').value=data.order;
      $('mode').value=data.playback.mode;
      $('reverse').checked=data.playback.reverse;
      cycles=data.playback.mode==='once'?2:data.playback.cycles;
      $('cycles').disabled=data.playback.mode==='once';
      $('cycles').value=$('cycles').disabled?1:cycles;
      $('overwrite').checked=false;
      render(index);
    },
    entry(preset,button) {
      const pair=document.createElement('article');
      pair.append(button,command('+',labels.addStep+' · '+preset.name,()=>choose(preset,true)));
      return pair;
    },
    close() {
      player.close();
      $('detail').oninput=$('sequence').oninput=null;
      $('steps').replaceChildren();
      $('bars').replaceChildren();
      $('options').append($('fx').parentElement);
    }};
}
