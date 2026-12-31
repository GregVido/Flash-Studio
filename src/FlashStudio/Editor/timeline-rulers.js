// Construction guides are local to a timeline. Their position is independent
// of both the occurrence used to enter that timeline and the current zoom.
export function readRulers(entries) {
  if (!Array.isArray(entries)) return [];
  return entries.slice(0,128).filter(r=>r && (r.axis==='x'||r.axis==='y') &&
    Number.isInteger(r.value) && r.value>=-(2**30) && r.value<2**30);
}

export function paintRulers(plane, stage, rulers, preview, svg) {
  plane.querySelector(':scope > [data-rulers]')?.remove();
  if (!rulers?.size || !plane.isConnected) return;
  const matrix=plane.getScreenCTM(), screen=stage.getBoundingClientRect();
  const group=svg('g',{'data-rulers':'',stroke:'#28bdd8','stroke-width':1});
  for (const [id,entry] of rulers) {
    const active=preview?.ruler===id;
    const {axis,value}=active && preview.next ? preview.next : entry;
    const vertical=axis==='x';
    // Draw in CSS pixels, even if a parent clip is rotated, flipped or skewed.
    const origin=new DOMPoint(vertical?value:0,vertical?0:value).matrixTransform(matrix);
    const dx=vertical?matrix.c:matrix.a, dy=vertical?matrix.d:matrix.b;
    const length=Math.hypot(dx,dy);
    if (!length) continue;
    const vx=dx/length,vy=dy/length;
    const distance=(screen.left+screen.width/2-origin.x)*vx+(screen.top+screen.height/2-origin.y)*vy;
    const extent=Math.hypot(screen.width,screen.height);
    const coords={x1:origin.x+(distance-extent)*vx,y1:origin.y+(distance-extent)*vy,
      x2:origin.x+(distance+extent)*vx,y2:origin.y+(distance+extent)*vy};
    const hit=svg('line',{...coords,'data-ruler':id,stroke:'transparent','stroke-width':7,
      cursor:Math.abs(vy)>Math.abs(vx)?'ew-resize':'ns-resize'});
    const caption=svg('title');
    caption.textContent=axis.toUpperCase()+' = '+value/20+' px';
    hit.append(caption);
    group.append(hit,svg('line',{...coords,'pointer-events':'none','stroke-dasharray':active?'none':'6 3'}));
  }
  // WebView2 returns an SVGMatrix here. Its default string representation
  // is not an SVG transform and would apply the parent's rotation twice.
  const {a,b,c,d,e,f}=matrix.inverse();
  group.setAttribute('transform','matrix('+[a,b,c,d,e,f].join(' ')+')');
  plane.insertBefore(group,plane.querySelector(':scope > [data-selection]'));
}
