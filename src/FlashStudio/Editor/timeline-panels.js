// The WebView shares its pane preferences across documents and themes.
export function initPanels(repaint) {
  const root = document.documentElement;
  for (const [id, variable, pane, min, maximum] of [
    ['side','sidebar','aside',226,()=>innerWidth*.46],
    ['time','timeline','#frame-strip',64,()=>Math.min(innerHeight*.58,innerHeight-350)],
    ['props','properties','#inspector',72,()=>innerHeight*.6]
  ]) {
    const bar = document.getElementById('split-'+id);
    const target = document.querySelector(pane);
    const vertical = id === 'side';
    const measure = () => vertical ? target.offsetWidth : target.offsetHeight;
    const coord = e => vertical ? e.clientX : e.clientY;
    const key = 'swfnova.timeline.'+id;
    const direction = () => root.hasAttribute('data-flip-'+id) ? -1 : 1;
    let drag;
    function set(value) {
      const px = Math.max(min, Math.min(Math.round(value), maximum()));
      if (value) root.style.setProperty('--'+variable, px+'px');
      else root.style.removeProperty('--'+variable);
      target.toggleAttribute('data-resized', !!value);
      bar.setAttribute('aria-valuenow', measure());
      repaint();
    }
    function persist() {
      try { localStorage.setItem(key, parseInt(root.style.getPropertyValue('--'+variable)) || 0); } catch {}
    }
    try { set(Number(localStorage.getItem(key))); } catch {}
    bar.onpointerdown = e => {
      if (e.button) return;
      drag = {pos:coord(e),size:measure()};
      bar.setPointerCapture(e.pointerId);
      bar.classList.add('dragging');
    };
    bar.onpointermove = e => {
      if (drag && bar.hasPointerCapture(e.pointerId)) set(drag.size+direction()*(drag.pos-coord(e)));
    };
    bar.onlostpointercapture = () => {drag=null; bar.classList.remove('dragging'); persist();};
    bar.ondblclick = () => {set(0); persist();};
    bar.onkeydown = e => {
      const delta = vertical ? {ArrowLeft:16,ArrowRight:-16} : {ArrowUp:16,ArrowDown:-16};
      if (!delta[e.key] && e.key !== 'Home') return;
      set(e.key === 'Home' ? 0 : measure()+delta[e.key]*direction());
      persist();
      e.preventDefault();
      e.stopPropagation();
    };
  }
}

// Folder rows and guide rows are authoring aids. Only real display depths
// participate in reordering, even if a folder is collapsed.
export function organizeRows(rows, folders, folded, guides) {
  const visible = [];
  let previous;
  for (const row of rows) {
    const folder = folders.get(row.depth);
    if (folder && previous !== folder) visible.push({kind:'folder', folder, depth:0, keys:[]});
    previous = folder;
    if (folder && folded.has(folder)) continue;
    if (guides.has(row.depth)) visible.push({kind:'guide', owner:row.depth, depth:0, keys:[]});
    visible.push(row);
  }
  return visible;
}

export function physicalDepths(rows) {
  const depths = [...rows].sort((a,b)=>b-a);
  return new Map(rows.map((d,i)=>[d,depths[i]]));
}
