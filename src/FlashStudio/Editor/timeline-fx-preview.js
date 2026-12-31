import {decodeFilters, identity} from './timeline-effects.js';

const modes=['','','','multiply','screen','lighten','darken','difference','plus-lighter',
  'difference','difference','','','overlay','hard-light'];
let serial=0;
function element(parent,tag,attributes) {
  const node=document.createElementNS('http://www.w3.org/2000/svg',tag);
  for (const [k,v] of Object.entries(attributes)) node.setAttribute(k,v);
  parent.append(node);
  return node;
}
function matrix(fx,values) {
  return element(fx,'feColorMatrix',{type:'matrix',values:values.map((v,i)=>i%5===4?v/255:v).join(' ')});
}
function stack(fx,list) {
  let index=0;
  for (const f of list) {
    const orig='base'+index++;
    if (f.kind===6) {matrix(fx,f.matrix);continue;}
    if (f.kind===5) {
      if (f.cols && f.rows && f.cols*f.rows<=225)
        element(fx,'feConvolveMatrix',{order:f.cols+' '+f.rows,kernelMatrix:f.kernel.slice().reverse().join(' '),
          divisor:f.divisor||1,bias:f.bias/255,edgeMode:f.flags&2?'duplicate':'none',preserveAlpha:!!(f.flags&1)});
      continue;
    }
    const bevel=[3,7].includes(f.kind), inner=!!(f.flags&128), knockout=!!(f.flags&64);
    const passes=f.kind===1?f.flags>>3:f.flags&(f.kind>2?15:31);
    const radius=10*Math.sqrt(Math.max(1,passes)/3);
    const blur={stdDeviation:Math.max(0,f.x*radius)+' '+Math.max(0,f.y*radius)};
    if (f.kind===1) {element(fx,'feGaussianBlur',blur);continue;}
    const dx=Math.cos(f.angle||0)*(f.distance||0)*20,dy=Math.sin(f.angle||0)*(f.distance||0)*20;
    element(fx,'feOffset',{dx:0,dy:0,result:orig});
    element(fx,'feGaussianBlur',{...blur,result:'soft'});
    const shade=(sign,color,output)=>{
      element(fx,'feOffset',{in:'soft',dx:sign*dx,dy:sign*dy,result:'offset'});
      if (bevel) {
        element(fx,'feOffset',{in:'soft',dx:-sign*dx,dy:-sign*dy});
        element(fx,'feComposite',{in2:'offset',operator:'out'});
      } else if (inner) element(fx,'feComposite',{in:orig,in2:'offset',operator:'out'});
      const transfer=element(fx,'feComponentTransfer',{});
      const colors=f.colors?.length ? f.colors : null;
      for (let k=0;k<4;k++) {
        const strength=k===3?f.strength:1;
        if (colors) {
          const values=Array.from({length:64},(_,i)=>{
            const ratio=255*(bevel ? .5-sign*i/126 : 1-i/63);
            let j=0;
            while (j+1<colors.length && f.ratios[j+1]<ratio) ++j;
            const a=colors[j][k], b=colors[j+1]?.[k]??a;
            const t=Math.max(0,Math.min(1,(ratio-f.ratios[j])/(f.ratios[j+1]-f.ratios[j]||1)));
            return k===3 && !i ? 0 : (a+(b-a)*t)*strength/255;
          });
          element(transfer,'feFunc'+'RGBA'[k],{type:'table',tableValues:values.join(' ')});
        } else {
          const value=(color?.[k]??0)*strength/255;
          element(transfer,'feFunc'+'RGBA'[k],{type:'linear',slope:k===3?value:0,intercept:k===3?0:value});
        }
      }
      if (bevel && !(f.flags&16)) element(fx,'feComposite',{in2:orig,operator:inner?'in':'out'});
      if (!bevel && !inner && knockout) element(fx,'feComposite',{in2:orig,operator:'out'});
      fx.lastElementChild.setAttribute('result',output);
    };
    shade(1,bevel?f.light:f.color,'shade');
    if (bevel) shade(-1,f.color,'dark');
    const merge=element(fx,'feMerge',{});
    const add=name=>element(merge,'feMergeNode',{in:name});
    const source=!knockout && (f.flags&32);
    if (source && (inner||bevel)) add(orig);
    add('shade');
    if (bevel) add('dark');
    if (source && !inner && !bevel) add(orig);
  }
}

// Place the SVG filter outside the transformed group. Flash blur distances
// use stage pixels, independent of the occurrence's own scale and rotation.
export function paint(wrapper,effect) {
  wrapper.querySelector(':scope > [data-fx-defs]')?.remove();
  wrapper.removeAttribute('filter');
  wrapper.style.mixBlendMode='';
  wrapper.style.isolation='';
  if (!effect) return;
  const {color=identity,blend,filters}=effect;
  wrapper.style.mixBlendMode=modes[blend]||'';
  if (blend===2) wrapper.style.isolation='isolate';
  const tinted=color.some((v,i)=>v!==identity[i]);
  if (!tinted && blend!==10 && (!filters || filters==='AA==')) return;
  const defs=element(wrapper,'defs',{'data-fx-defs':''});
  const id='instance-fx-'+ ++serial;
  const fx=element(defs,'filter',{id,x:'-150%',y:'-150%',width:'400%',height:'400%','color-interpolation-filters':'sRGB'});
  if (tinted) {
    const values=Array(20).fill(0);
    for(let i=0;i<4;i++){ values[i*6]=color[i]/256;values[i*5+4]=color[4+i]; }
    matrix(fx,values);
  }
  stack(fx,decodeFilters(filters));
  if (blend===10) matrix(fx,[0,0,0,0,255,0,0,0,0,255,0,0,0,0,255,0,0,0,1,0]);
  if (fx.children.length) wrapper.setAttribute('filter','url(#'+id+')');
}

// The same wrapper survives continuous slider updates. Reuse unchanged
// filters and unwind only composite groups belonging to this frame.
const cleanup=new WeakMap(), painted=new WeakMap();
export function previewEffects(root,layers,read) {
  const prior=cleanup.get(root);
  if (prior) {
    for (const node of prior.reverse()) {
      if (node.localName==='defs') node.remove();
      else node.replaceWith(...node.children);
    }
    cleanup.delete(root);
  }
  const blends=new Map();
  for (const [depth,wrapper] of layers) {
    const fx=read(depth);
    if (!fx && !painted.has(wrapper)) continue;
    if (painted.get(wrapper)!==fx) {
      paint(wrapper,fx);
      if (fx) painted.set(wrapper,fx);
      else painted.delete(wrapper);
    }
    wrapper.removeAttribute('opacity');
    if ([9,11,12].includes(fx?.blend)) blends.set(wrapper,fx.blend);
  }
  if (!blends.size) return;
  const nodes=[];
  cleanup.set(root,nodes);
  for (const wrapper of [...root.children]) {
    const mode=blends.get(wrapper);
    if (!mode) continue;
    const group=element(root,'g',{});
    nodes.push(group);
    root.insertBefore(group,wrapper);
    let backdrop=group;
    if (mode===9) {
      // For an opaque backdrop, D - S = 1 - min(1, (1 - D) + S).
      group.style.filter='invert(1)';
      backdrop=element(group,'g',{});
      backdrop.style.filter='invert(1)';
      nodes.push(backdrop);
    }
    for (const child of [...root.children]) {
      if (child===group) break;
      if ((child.localName==='g'||child.localName==='rect') && !child.hasAttribute('data-ghosts')) backdrop.append(child);
    }
    if (mode===9) {
      wrapper.style.mixBlendMode='plus-lighter';
      group.append(wrapper);
      continue;
    }
    const id='blend-'+ ++serial;
    const defs=element(root,'defs',{});
    nodes.push(defs);
    const mask=element(defs,'mask',{id,'mask-type':mode===11?'alpha':'luminance',x:'-150%',y:'-150%',width:'400%',height:'400%'});
    if (mode===12) element(mask,'rect',{x:-1e8,y:-1e8,width:2e8,height:2e8,fill:'white'});
    const content=wrapper.firstElementChild;
    if (!content.id) content.id=id+'-source';
    const source=element(mask,'use',{href:'#'+content.id});
    const filter=wrapper.getAttribute('filter')||'';
    source.style.filter=filter+(mode===12?' brightness(0)':'');
    wrapper.setAttribute('opacity',0);
    group.setAttribute('mask','url(#'+id+')');
  }
}
