// All geometry is in the edited symbol's twips. Only hit radii and snap
// distances are in screen pixels, independent of the scene's zoom.
export function bounds(rects) {
  let x=Infinity, y=Infinity, right=-Infinity, bottom=-Infinity;
  for (const r of rects) {
    x=Math.min(x,r.x); y=Math.min(y,r.y);
    right=Math.max(right,r.x+r.width); bottom=Math.max(bottom,r.y+r.height);
  }
  return x<=right && y<=bottom ? {x,y,width:right-x,height:bottom-y} : null;
}

export function project(box, m) {
  const {x,y,width:w,height:h}=box;
  return bounds([[x,y],[x+w,y],[x,y+h],[x+w,y+h]].map(([u,v])=>({
    x:m.a*u+m.c*v+m.e, y:m.b*u+m.d*v+m.f, width:0, height:0
  })));
}

export function center(r) {
  return {x:r.x+r.width/2,y:r.y+r.height/2};
}

export function anchors(r,axis) {
  const half=(axis==='x' ? r.width : r.height)/2;
  return [r[axis],r[axis]+half,r[axis]+2*half];
}

// Sort once per gesture. Moving a large selection should not need a scan of
// the whole scene on every pointermove.
export function alignmentIndex(rects,rulers=[]) {
  const index={};
  for (const axis of ['x','y']) {
    index[axis]=rects.flatMap(rect=>anchors(rect,axis).map(value=>({value,rect})));
    for (const line of rulers) if (line.axis===axis) index[axis].push(line);
    index[axis].sort((a,b)=>a.value-b.value);
  }
  return index;
}

export function snap(index,axis,values,limit) {
  const list=index[axis];
  let best;
  for (const v of values) {
    let lo=0, hi=list.length;
    while (lo<hi) {
      const mid=(lo+hi)>>1;
      if (list[mid].value<v) lo=mid+1;
      else hi=mid;
    }
    for (const p of [list[lo],list[lo-1]]) {
      if (!p) continue;
      const delta=p.value-v;
      if (Math.abs(delta)<=limit && (!best || Math.abs(delta)<Math.abs(best.delta)))
        best={...p,delta,axis};
    }
  }
  return best;
}

export const grips = {nw:[0,0],n:[1,0],ne:[2,0],e:[2,1],se:[2,2],s:[1,2],sw:[0,2],w:[0,1]};

export function transformGesture(drag, point, keys) {
  const {box,handle,pivot,start,scale}=drag;
  const lines=[];
  let dx=point.x-start.x, dy=point.y-start.y;
  function align(axis,values) {
    if (!drag.index || keys.altKey) return 0;
    const match=snap(drag.index,axis,values,5/scale[axis]);
    if (match) lines.push(match);
    return match?.delta ?? 0;
  }
  if (handle==='move' || handle==='pivot') {
    const horizontal=Math.abs(dx*scale.x)>=Math.abs(dy*scale.y);
    if (keys.shiftKey && !horizontal) dx=0;
    else dx+=align('x',(handle==='pivot'?[pivot.x]:anchors(box,'x')).map(v=>v+dx));
    if (keys.shiftKey && horizontal) dy=0;
    else dy+=align('y',(handle==='pivot'?[pivot.y]:anchors(box,'y')).map(v=>v+dy));
    return {matrix:[1,0,0,1,dx,dy],lines};
  }

  let {x,y}=pivot, a=1,b=0,c=0,d=1;
  if (handle==='rotate') {
    const angle=Math.atan2(point.y-y,point.x-x)-Math.atan2(start.y-y,start.x-x);
    const t=keys.shiftKey ? Math.round(angle*12/Math.PI)*Math.PI/12 : angle;
    a=d=Math.cos(t); b=Math.sin(t); c=-b;
  } else {
    const [ix,iy]=grips[handle], xs=anchors(box,'x'), ys=anchors(box,'y');
    if (!keys.altKey) { x=xs[2-ix]; y=ys[2-iy]; }
    const w=xs[ix]-x, h=ys[iy]-y;
    if (keys.ctrlKey && (ix===1 || iy===1)) {
      if (ix===1 && h) c=dx/h;
      if (iy===1 && w) b=dy/w;
    } else {
      if (ix!==1 && w) a+=(dx+(keys.shiftKey?0:align('x',[xs[ix]+dx])))/w;
      if (iy!==1 && h) d+=(dy+(keys.shiftKey?0:align('y',[ys[iy]+dy])))/h;
      if (keys.shiftKey) {
        const size=Math.abs(Math.abs(a-1)>Math.abs(d-1) ? a : d);
        a=(a<0?-1:1)*size;
        d=(d<0?-1:1)*size;
      }
    }
  }
  return {matrix:[a,b,c,d,x-a*x-c*y,y-b*x-d*y],lines};
}

export function applyTransform([a,b,c,d,x,y],pose) {
  const [u,v,w,h]=pose.matrix;
  const matrix=[a*u+c*v,b*u+d*v,a*w+c*h,b*w+d*h].map(n=>Math.round(n*65536)/65536);
  const position=[Math.round(a*pose.x+c*pose.y+x), Math.round(b*pose.x+d*pose.y+y)];
  if (matrix.some(n=>!Number.isFinite(n)||n< -16384||n>=16384) ||
      position.some(n=>!Number.isFinite(n)||n< -(2**30)||n>=2**30)) return null;
  return {matrix,x:position[0],y:position[1]};
}
