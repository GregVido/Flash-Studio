import { identity, emptyEffects, encodeFilters, decodeFilters, newFilter, effectSampler } from './timeline-effects.js';
import { timingAt } from './timeline-motion.js';

const $=id=>document.getElementById('fx-'+id);
const element=(parent,tag,caption,cls)=>{
  const node=document.createElement(tag);
  if (caption) node.textContent=caption;
  if (cls) node.className=cls;
  parent.append(node);
  return node;
};
const options=(node,names,first=0)=>node.replaceChildren(...names.map((name,i)=>new Option(name,first+i)));
const hex=rgba=>'#'+rgba.slice(0,3).map(v=>v.toString(16).padStart(2,'0')).join('');

export const filterNames=fr=>fr ? ['Ombre portée','Flou','Lueur','Biseau','Lueur dégradée','Convolution','Matrice de couleur','Biseau dégradé'] :
    ['Drop shadow','Blur','Glow','Bevel','Gradient glow','Convolution','Color matrix','Gradient bevel'];

export function editEffects({start,context,first,last,suggestion,previous,version,preview,apply,close,tune}) {
  const tr=(fr,en)=>document.documentElement.lang==='fr'?fr:en;
  const families=filterNames(document.documentElement.lang==='fr');
  const dialog=$('dialog'), form=$('form'), end=$('end'), animate=$('animate');
  const from={...emptyEffects,...start};
  let color=from.color.slice(), list=decodeFilters(from.filters), pending=0;
  let preset=4, tint=[255,132,44,255], amount=50, resetAll=false;
  const values=()=>({color:color.slice(),filters:encodeFilters(list),blend:Number($('blend').value)});
  let profile={easing:previous?.easing??'linear',curves:previous?.curves};
  const curve=()=>({...profile,last:end.valueAsNumber,at:$('switch').valueAsNumber/100});
  function syncPreset() {
    const field=$('ease');
    field.querySelector('[value="custom"]')?.remove();
    if (Array.isArray(profile.easing)) field.add(new Option(tr('Personnalisé','Custom'),'custom'));
    field.value=Array.isArray(profile.easing)?'custom':profile.easing;
  }
  $('ease').oninput=()=>{profile.easing=$('ease').value;syncPreset();};
  $('curves').onclick=()=>{
    if (!tune || !form.reportValidity()) return;
    const fx=values(), sample=effectSampler(from,fx,curve().at);
    tune(profile,from,fx,end.valueAsNumber,(t,at)=>preview(sample(at(''),t,at)),next=>{
      if (next) { profile=next;syncPreset(); }
      refresh();
    },first);
  };
  function refresh() {
    if (pending) return;
    pending=requestAnimationFrame(()=>{
      pending=0;
      if (!dialog.open) return;
      const t=Number($('scrub').value)/100, fx=values(), progress=timingAt(profile,t);
      $('position').textContent=tr('Aperçu ','Preview ')+Math.round(t*100)+' %';
      $('approx').hidden=fx.blend!==9;
      preview(animate.checked ? effectSampler(from,fx,curve().at)(progress(''),t,progress) : fx);
    });
  }
  function button(parent,title,call,disabled=false) {
    const node=element(parent,'button',title);
    node.type='button'; node.disabled=disabled; node.onclick=call;
    return node;
  }
  function number(parent,name,value,write,min=-65535,max=65535,step='any') {
    const label=name?element(parent,'label',name):parent;
    const node=element(label,'input');
    Object.assign(node,{type:'number',step,min,max,value:Number(value.toFixed(5)),required:true});
    node.oninput=()=>{
      if (!node.validity.valid) return;
      write(node.valueAsNumber);refresh();
    };
    return node;
  }
  function swatch(parent,name,rgba) {
    const node=element(element(parent,'label',name),'input');
    node.type='color';node.value=hex(rgba);
    node.oninput=()=>{
      rgba.splice(0,3,...node.value.slice(1).match(/../g).map(s=>parseInt(s,16)));
      refresh();
    };
  }
  const percent=(parent,name,n,max,write)=>number(parent,name+' (%)',Math.round(n*10000/max)/100,
    v=>write(Math.round(v*max/100)),0,100);
  function paintColor() {
    const body=$('color');body.replaceChildren();
    $('preset').value=preset;
    if (preset===0) color=identity.slice();
    if (preset===1) percent(body,tr('Opacité','Opacity'),color[3],256,v=>color[3]=v);
    if (preset===2 || preset===3) {
      const row=element(body,'div',null,'fx-grid');
      if (preset===2) swatch(row,tr('Teinte','Tint'),tint);
      const update=()=>{
        for (let i=0;i<3;i++) {
          color[i]=Math.round(256*(1-Math.abs(amount)/100));
          color[i+4]=Math.round((preset===2?tint[i]:255)*Math.max(0,amount)/100);
        }
      };
      number(row,tr('Intensité (%)','Amount (%)'),amount,v=>{amount=v;update();},preset===2?0:-100,100);
      row.addEventListener('input',update);update();
    }
    if (preset===4) {
      const header=element(body,'div',null,'fx-channel');
      for (const name of [tr('Canal','Channel'),'× %',tr('Décalage','Offset')]) element(header,'small',name);
      tr(['Rouge','Vert','Bleu','Alpha'],['Red','Green','Blue','Alpha']).forEach((name,i)=>{
        const row=element(body,'div',null,'fx-channel');
        element(row,'span',name);
        const mul=number(row,'',color[i]*100/256,v=>color[i]=Math.round(v*256/100),-6400,6399.61);
        const add=number(row,'',color[i+4],v=>color[i+4]=v,-16384,16383,1);
        mul.setAttribute('aria-label',name+' %'); add.setAttribute('aria-label',name+' +');
      });
    }
  }
  function paintFilters(open=-1) {
    const body=$('list');body.replaceChildren();
    $('add').disabled=version<8 || list.length>=255;
    list.forEach((f,i)=>{
      const box=element(body,'details');
      box.open=i===open;
      element(box,'summary',(i+1)+' · '+families[f.kind]);
      const tools=element(box,'section',null,'fx-line');
      const move=delta=>{
        list.splice(i,1); list.splice(i+delta,0,f);
        paintFilters(i+delta); refresh();
      };
      button(tools,'↑',()=>move(-1),!i).title=tr('Monter','Move up');
      button(tools,'↓',()=>move(1),i===list.length-1).title=tr('Descendre','Move down');
      button(tools,tr('Retirer','Remove'),()=>{list.splice(i,1);paintFilters();refresh();});
      const grid=element(box,'div',null,'fx-grid');
      const flag=(name,mask)=>{
        const label=element(grid,'label',null,'fx-check'),input=element(label,'input');
        input.type='checkbox';input.checked=!!(f.flags&mask);
        input.onchange=()=>{f.flags^=mask;refresh();};
        element(label,'span',name);
      };
      if (f.color) {
        swatch(grid,f.light?tr('Ombre','Shadow'):tr('Couleur','Color'),f.color);
        percent(grid,'Alpha',f.color[3],255,v=>f.color[3]=v);
      }
      if (f.light) {
        swatch(grid,tr('Lumière','Highlight'),f.light);
        percent(grid,'Alpha',f.light[3],255,v=>f.light[3]=v);
      }
      if (f.kind===5) {
        number(grid,tr('Diviseur','Divisor'),f.divisor,v=>f.divisor=v);
        number(grid,tr('Décalage','Bias'),f.bias,v=>f.bias=v);
        flag(tr('Bords étendus','Clamp edges'),2);flag(tr('Garder alpha','Keep alpha'),1);
      }
      if (f.matrix || f.kernel) {
        const array=f.matrix??f.kernel;
        if (array.length>225 || f.cols>15) {
          element(box,'p',tr('Noyau conservé sans modification.','Kernel kept unchanged.'),'hint');
          return;
        }
        const table=element(box,'div',null,'fx-matrix');
        table.style.gridTemplateColumns='repeat('+(f.cols||5)+', minmax(0,1fr))';
        array.forEach((v,j)=>number(table,'',v,next=>array[j]=next).setAttribute('aria-label',families[f.kind]+' '+(j+1)));
        return;
      }
      for (const axis of ['x','y'])
        number(grid,tr('Flou ','Blur ')+axis.toUpperCase(),f[axis],v=>f[axis]=v,0,255);
      if (f.angle!=null) {
        number(grid,'Angle (°)',f.angle*180/Math.PI,v=>f.angle=v*Math.PI/180);
        number(grid,'Distance',f.distance,v=>f.distance=v,-255,255);
      }
      if (f.strength!=null) number(grid,tr('Intensité (%)','Strength (%)'),100*f.strength,v=>f.strength=v/100,0,25599);
      const mask=f.kind===1?248:f.kind>=3?15:31, shift=f.kind===1?3:0;
      number(grid,'Passes',(f.flags&mask)>>shift,v=>f.flags=(f.flags&~mask)|(v<<shift),0,mask>>shift,1);
      if (f.kind!==1) {
        flag(tr('Intérieur','Inner'),128);
        flag(tr('Découpe','Knockout'),64);
        flag(tr('Afficher la source','Show source'),32);
        if (f.kind>=3) flag(tr('Au-dessus','On top'),16);
      }
      if (f.colors && f.colors.length<=15) {
        f.colors.forEach((c,j)=>{
          const stop=element(box,'div',null,'fx-grid');
          swatch(stop,tr('Couleur ','Color ')+(j+1),c);
          percent(stop,'Alpha',c[3],255,v=>c[3]=v);
          number(stop,'Position',f.ratios[j],v=>f.ratios[j]=v,0,255,1);
          button(stop,tr('Retirer','Remove'),()=>{f.ratios.splice(j,1);f.colors.splice(j,1);paintFilters(i);refresh();},f.colors.length<=2);
        });
        button(box,tr('Ajouter une couleur','Add color'),()=>{
          let j=0;
          for (let k=1;k+1<f.ratios.length;k++)
            if (f.ratios[k+1]-f.ratios[k]>f.ratios[j+1]-f.ratios[j]) j=k;
          f.colors.splice(j+1,0,f.colors[j].slice());
          f.ratios.splice(j+1,0,Math.round((f.ratios[j]+f.ratios[j+1])/2));
          paintFilters(i);refresh();
        },f.colors.length===15 || f.colors.length<2);
      }
    });
  }
  form.reset();
  syncPreset();
  options($('preset'),tr(['Aucun','Alpha','Teinte','Luminosité','Avancé · RGBA'],['None','Alpha','Tint','Brightness','Advanced · RGBA']));
  options($('blend'),tr(['Normal','Calque','Produit','Écran','Éclaircir','Assombrir','Différence','Addition','Soustraction',
    'Inverser','Alpha','Effacer','Incrustation','Lumière crue'],['Normal','Layer','Multiply','Screen','Lighten','Darken',
    'Difference','Add','Subtract','Invert','Alpha','Erase','Overlay','Hard light']),1);
  $('blend').value=from.blend;
  $('blend').disabled=version<8;
  $('legacy').hidden=version>=8;
  $('approx').hidden=from.blend!==9;
  $('context').textContent=context;
  $('error').textContent='';
  $('animate-row').hidden=last<=first;
  end.min=first+1;end.max=last;end.value=suggestion;
  animate.onchange=()=>{
    $('timing').hidden=!animate.checked;
    end.disabled=$('switch').disabled=!animate.checked;
    if (previous && !animate.checked) {
      // Unchecking returns to editing just the current key.
      color=from.color.slice();list=decodeFilters(from.filters);$('blend').value=from.blend;
      preset=4;paintColor();paintFilters();
      profile={easing:'linear'};syncPreset();previous=null;
    }
    $('scrub').value=100;refresh();
  };
  if (previous?.finish) {
    animate.checked=true;
    end.value=previous.last;
    $('switch').value=Math.round(previous.at*100);
    color=previous.finish.color.slice();
    list=decodeFilters(previous.finish.filters);
    $('blend').value=previous.finish.blend;
  }
  animate.onchange();
  $('add').replaceChildren(new Option(tr('+ Ajouter un filtre','+ Add filter'),''),...families.map((name,i)=>new Option(name,i)));
  $('add').onchange=()=>{
    if (!$('add').value || list.length>=255) return;
    list.push(newFilter(Number($('add').value)));$('add').value='';
    paintFilters(list.length-1);refresh();
    $('list').lastElementChild.scrollIntoView({block:'nearest'});
  };
  $('preset').onchange=()=>{preset=Number($('preset').value);amount=preset===3?0:50;paintColor();refresh();};
  $('reset').onclick=()=>{resetAll=true;color=identity.slice();preset=4;list=[];$('blend').value=1;paintColor();paintFilters();refresh();};
  form.oninput=()=>{ $('error').textContent=''; refresh(); };
  form.onsubmit=event=>{
    event.preventDefault();
    if (list.some(f=>f.ratios?.some((v,i)=>i && v<f.ratios[i-1]))) {
      $('error').textContent=tr('Les positions du dégradé doivent être croissantes.','Gradient positions must be in ascending order.');
      return;
    }
    const error=apply(values(),animate.checked ? curve() : null,resetAll);
    if (error) $('error').textContent=error;
    else dialog.close();
  };
  $('cancel').onclick=()=>dialog.close();
  dialog.onclose=()=>{
    cancelAnimationFrame(pending);
    form.onsubmit=form.oninput=null;
    $('curves').onclick=null;
    close();
  };
  paintColor();paintFilters(0);
  dialog.showModal();$('body').scrollTop=0;
}
