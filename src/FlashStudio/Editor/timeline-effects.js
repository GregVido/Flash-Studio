// Wire format matches a PlaceObject3 FILTERLIST. Keep filters opaque in the
// timeline history until a property is edited, including unknown flag bits.
export const identity = [256,256,256,256,0,0,0,0];
export const emptyEffects = {color:identity,blend:1,filters:'AA=='};
export const unitMatrix = [1,0,0,0,0, 0,1,0,0,0, 0,0,1,0,0, 0,0,0,1,0];
const clamp=(n,min,max)=>Math.max(min,Math.min(max,n));
export function newFilter(kind) {
  if (kind===6) return {kind,matrix:unitMatrix.slice()};
  if (kind===5) return {kind,cols:3,rows:3,divisor:1,bias:0,kernel:[0,-1,0,-1,5,-1,0,-1,0],color:[0,0,0,0],flags:3};
  const f={kind,x:6,y:6,flags:kind===1?8:kind===3?161:33};
  if (kind!==1) f.strength=1;
  if (kind===0 || kind===3 || kind===2) f.color=kind===2?[255,129,43,255]:[0,0,0,180];
  if (kind===3) f.light=[255,255,255,230];
  if (kind===4 || kind===7) {
    f.colors=[[255,245,200,255],[255,130,30,130],[136,28,8,0]];
    f.ratios=[0,128,255];
  }
  if (![1,2].includes(kind)) Object.assign(f,{angle:Math.PI/4,distance:5});
  return f;
}

export function decodeFilters(value) {
  if (!value || value==='AA==') return [];
  const bytes=Uint8Array.from(atob(value),v=>v.charCodeAt(0));
  const data=new DataView(bytes.buffer);
  let i=0;
  const byte=()=>data.getUint8(i++);
  const fixed=()=>{const v=data.getInt32(i,true);i+=4;return v/65536;};
  const strength=()=>{const v=data.getUint16(i,true);i+=2;return v/256;};
  const scalar=()=>{const v=data.getFloat32(i,true);i+=4;return v;};
  const rgba=()=>[byte(),byte(),byte(),byte()];
  const items=Array.from({length:byte()},()=>{
    const kind=byte(), f={kind};
    if (kind>7) throw new RangeError('FILTER');
    if (kind===6) return {kind,matrix:Array.from({length:20},scalar)};
    if (kind===5) {
      const cols=byte(),rows=byte(),divisor=scalar(),bias=scalar();
      return {kind,cols,rows,divisor,bias,kernel:Array.from({length:cols*rows},scalar),color:rgba(),flags:byte()};
    }
    if (kind===4 || kind===7) {
      const length=byte();
      f.colors=Array.from({length},rgba);
      f.ratios=Array.from({length},byte);
    } else if (kind!==1) f.color=rgba();
    if (kind===3) f.light=rgba();
    f.x=fixed(); f.y=fixed();
    if (kind!==1 && kind!==2) { f.angle=fixed(); f.distance=fixed(); }
    if (kind!==1) f.strength=strength();
    f.flags=byte();
    return f;
  });
  if (bytes.length!==i) throw new RangeError('FILTERLIST');
  return items;
}

export function encodeFilters(list) {
  if (!list.length) return 'AA==';
  if (list.length>255) throw new RangeError('FILTERLIST');
  const bytes=[list.length], bits=new DataView(new ArrayBuffer(4));
  const word=n=>bytes.push(n&255,n>>>8&255);
  const fixed=n=>{const v=clamp(Math.round(n*65536),-2147483648,2147483647);word(v);word(v>>>16);};
  const scalar=n=>{bits.setFloat32(0,n,true);bytes.push(...new Uint8Array(bits.buffer));};
  for (const f of list) {
    bytes.push(f.kind);
    if (f.kind===6) { f.matrix.forEach(scalar); continue; }
    if (f.kind===5) {
      bytes.push(f.cols,f.rows);scalar(f.divisor);scalar(f.bias);
      f.kernel.forEach(scalar);bytes.push(...f.color,f.flags);continue;
    }
    if (f.colors) {
      bytes.push(f.colors.length);
      for (const c of f.colors) bytes.push(...c);
      bytes.push(...f.ratios);
    } else if (f.color) bytes.push(...f.color);
    if (f.light) bytes.push(...f.light);
    fixed(f.x);fixed(f.y);
    if (f.angle!=null) {fixed(f.angle);fixed(f.distance);}
    if (f.strength!=null) word(clamp(Math.round(f.strength*256),0,65535));
    bytes.push(f.flags);
  }
  let raw='';
  for (let i=0;i<bytes.length;i+=8192) raw+=String.fromCharCode(...bytes.slice(i,i+8192));
  return btoa(raw);
}

function neutral(f) {
  if (f.kind===6) return {kind:6,matrix:unitMatrix};
  if (f.kind===5) {
    const kernel=f.kernel.map(()=>0);
    kernel[Math.floor(f.rows/2)*f.cols+Math.floor(f.cols/2)]=f.divisor||1;
    return {...f,bias:0,kernel};
  }
  if (f.kind===1) return {...f,x:0,y:0};
  return {...f,strength:0};
}
const mix=(a,b,t)=>a+(b-a)*t;
const channels=(a,b,t)=>a.map((v,i)=>Math.round(mix(v,b[i],t)));
export const filterFields=['x','y','strength','distance','bias','divisor','angle','color','light','colors','ratios','matrix','kernel'];
const rgba=['r','g','b','a'];
const colorKeys=['mult','add'].flatMap(field=>rgba.map(c=>'color.'+c+'.'+field));

function mixFilter({x:a,y:b,id},amount,switched,progress) {
  const at=k=>progress ? progress(id+'.'+k) : amount;
  const f={...(switched?b:a)};
  for (const key of ['x','y','strength','distance','bias','divisor'])
    if (a[key]!=null) f[key]=mix(a[key],b[key],at(key));
  if (a.angle!=null) {
    const turn=b.angle-a.angle;
    f.angle=a.angle+Math.atan2(Math.sin(turn),Math.cos(turn))*at('angle');
  }
  if (a.color) f.color=channels(a.color,b.color,at('color'));
  if (a.light) f.light=channels(a.light,b.light,at('light'));
  if (a.colors) {
    f.colors=a.colors.map((c,i)=>channels(c,b.colors[i],at('colors')));
    f.ratios=channels(a.ratios,b.ratios,at('ratios'));
  }
  for (const key of ['matrix','kernel'])
    if (a[key]) {
      const t=at(key);
      f[key]=a[key].map((v,i)=>mix(v,b[key][i],t));
    }
  return f;
}

// Match ordered filters by family. A new shadow fades in from zero strength,
// a disappearing blur shrinks to zero. Discrete properties switch in time.
export function filterPairs(start,end) {
  const left=decodeFilters(start?.filters),right=decodeFilters(end?.filters);
  const pairs=right.map((y,index)=>{
    const i=left.findIndex(x=>x && x.kind===y.kind && x.cols===y.cols && x.rows===y.rows &&
      x.colors?.length===y.colors?.length);
    if (i<0) return {x:neutral(y),y,before:left.length+index};
    const x=left[i];left[i]=null;
    return {x,y,before:i};
  });
  left.forEach((x,i)=>{if(x) pairs.push({x,y:neutral(x),before:i});});
  // Bind by filter family and ordinal, independent of the order in which
  // the two stacks are painted on either side of the blend switch.
  const counts=Array(8).fill(0);
  for (const pair of pairs) pair.id='filters.'+pair.x.kind+'-'+(++counts[pair.x.kind]);
  return pairs;
}

export function effectSampler(start,end,at=1) {
  const a={...emptyEffects,...start}, b={...emptyEffects,...end};
  const same=a.filters===b.filters;
  const pairs=same?[]:filterPairs(a,b);
  const first=pairs.slice().sort((x,y)=>x.before-y.before);
  return (amount,time=amount,progress)=>{
    if (time<=0) return a;
    if (time>=1) return b;
    const t=clamp(amount,0,1), switched=time>=at;
    const filters=same || pairs.length>255 ? (switched?b:a).filters :
      encodeFilters((switched?pairs:first).map(pair=>mixFilter(pair,t,switched,progress)));
    const color=progress ? a.color.map((v,i)=>Math.round(mix(v,b.color[i],progress(colorKeys[i])))) :
      channels(a.color,b.color,t);
    return {color,blend:(switched?b:a).blend,filters};
  };
}

export function effectsAt(source,edit) {
  return edit?.effects ?? (edit?.character ? null : source?.[7]);
}
