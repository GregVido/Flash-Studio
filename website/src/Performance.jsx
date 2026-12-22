import React, {useState} from 'react'
import {ArrowUpRight, Cpu, Activity, MemoryStick, Layers3, ChevronDown} from 'lucide-react'
import data from './performance.json'
import './performance.css'

const engines = [['flash','Flash Player'],['wasm','WebAssembly'],['js','JavaScript']]
const source = 'https://github.com/GregVido/Flash-Studio/tree/main/benchmarks/performance'
const views = [
  [Cpu, 'Exécution', 'Execution', ['orbit','perlin']],
  [Activity, 'Animation', 'Animation', ['rate','p95']],
  [MemoryStick, 'Mémoire', 'Memory', ['heapPeak','heapAfter']],
  [Layers3, 'Allocations', 'Allocation', ['heapTime','atlasTime']]
]

const metrics = {
  orbit:['OrbitMath','Calculs de gravité','Gravity calculations','4 194 304 appels par série','4,194,304 calls per batch'],
  perlin:['PerlinField','Bruit de Perlin','Perlin noise','1 024 × 576 pixels · 5 octaves RVB','1,024 × 576 pixels · 5 RGB octaves'],
  rate:['VectorFlow','Cadence du script','Script frame rate','3 072 sprites · cible de 60 i/s','3,072 sprites · target of 60 fps'],
  p95:['VectorFlow','Intervalle au 95ᵉ percentile','95th percentile interval','Sur 120 intervalles entre deux images','Across 120 frame intervals'],
  heapPeak:['HeapArena','Pic de mémoire privée','Peak private memory','16 tableaux de 8 Mio · une écriture par page','16 × 8 MiB buffers · one write per page'],
  heapAfter:['HeapArena','Après libération','After release','Environ 1 s après ByteArray.clear()','About 1 s after ByteArray.clear()'],
  heapTime:['HeapArena','Données binaires','Binary buffers','128 Mio · allocation, écriture et lecture','128 MiB · allocate, write and read'],
  atlasTime:['AtlasMemory','Textures RGBA','RGBA textures','32 images de 1 024 × 1 024 pixels · deux remplissages','32 bitmaps at 1,024 × 1,024 · two fills each']
}
const notes = [
  ['Après un échauffement, chaque lancement chronomètre sept séries. Les calculs incluent le coût des appels entre fonctions.', 'After a warm-up, each launch times seven batches. The math test includes the cost of function calls.'],
  ['Le test mesure les événements ENTER_FRAME. Le P95 indique le délai sous lequel tombent 95 % des intervalles. La fréquence réelle de l’écran peut différer.', 'This test measures ENTER_FRAME events. P95 is the interval that 95% of samples fall at or below. Screen refresh can differ.'],
  ['Le trait blanc marque le niveau de mémoire privée avant le test. Une valeur négative signifie que les processus ont aussi libéré de la mémoire utilisée avant les allocations. Le navigateur consomme davantage au repos.', 'The white line marks private memory before the test. A negative change means the processes also released memory used before the allocation. The browser has a higher idle baseline.'],
  ['Chaque lancement chronomètre une allocation complète. Les textures occupent 128 Mio de pixels avant toute optimisation du moteur.', 'Each launch times a full batch of allocations. The bitmaps represent 128 MiB of pixels before any runtime optimizations.']
]

function middle(values){
  const sorted = [...values].sort((a,b)=>a-b)
  return (sorted[Math.floor(sorted.length/2)] + sorted[Math.ceil(sorted.length/2)-1])/2
}

function Chart({id,fr,details}){
  const [movie,titleFR,titleEN,subFR,subEN]=metrics[id]
  const higher=id==='rate'
  const memory=id==='heapPeak'||id==='heapAfter'
  const unit=higher?(fr?'i/s':'fps'):memory?(fr?'Mio':'MiB'):'ms'
  const digits=memory||higher?1:0
  const fmt=new Intl.NumberFormat(fr?'fr-FR':'en-US',{minimumFractionDigits:digits,maximumFractionDigits:digits})
  const rows=engines.map(([key,name])=>({key,name,values:data.values[id][key],value:middle(data.values[id][key])}))
  const numbers=rows.map(({value})=>value)
  const low=Math.min(0,...numbers)
  const scale=100/(Math.max(0,...numbers)-low||1)
  return <article className="perfCard">
    <div className="perfCap">
      <a href={source+'/'+movie+'.as'}>{movie}.as <ArrowUpRight size={14}/></a>
      <span>{id==='heapAfter'?(fr?'Δ au repos':'Δ vs idle'):higher?(fr?'↑ Plus élevé':'↑ Higher'):(fr?'↓ Plus bas':'↓ Lower')}</span>
    </div>
    <h3>{fr?titleFR:titleEN}</h3>
    <p>{fr?subFR:subEN}</p>
    {rows.map(({key,name,values,value},i)=><div className={'perfRow '+key} key={key}>
      <div><span>{name}</span><b>{fmt.format(value)} <small>{unit}</small></b></div>
      <div className="track" aria-hidden="true">
        <i style={{left:(Math.min(0,value)-low)*scale+'%',width:Math.abs(value)*scale+'%',transformOrigin:value<0?'right':'left',animationDelay:i*65+'ms'}}/>
        {memory&&<span className="zero" style={{left:-low*scale+'%'}}/>}
      </div>
      {details&&<div className="samples">{values.map((v,j)=><span key={j}>{fmt.format(v)} {unit}</span>)}</div>}
      {details&&memory&&<small className="idle">{fr?'Au repos, médiane de ':'Median idle baseline of '}{fmt.format(middle(data.values.heapBaseline[key]))} {unit}</small>}
    </div>)}
  </article>
}

export default function Performance({lang}){
  const [active,select]=useState(0)
  const [details,expand]=useState(false)
  const fr=lang==='fr'
  const cpu=data.cpu.replace(/\((R|TM)\)/g,'')
  const date=new Intl.DateTimeFormat(fr?'fr-FR':'en-GB',{day:'numeric',month:'short',year:'numeric',timeZone:'UTC'}).format(new Date(data.date))
  return <section className="perf" id="performance"><div className="wrap">
    <div className="eyebrow"><span>04</span> / {fr?'PERFORMANCES':'PERFORMANCE'}</div>
    <div className="sectionTop">
      <h2>{fr?'Trois moteurs, cinq SWF':'Three runtimes, five SWFs'}<span>.</span></h2>
      <a className="source" href={source}>{fr?'Sources et protocole':'Source and protocol'}<ArrowUpRight size={17}/></a>
    </div>
    <p className="perfIntro">{fr?
      'Chaque test part du même fichier Flash, exécuté dans Flash Player puis comparé aux deux exports HTML5 de Flash Studio.':
      'Each test starts with one Flash movie. Compare the original in Flash Player with both HTML5 exports from Flash Studio.'}</p>
    <div className="perfControls">
      <div className="perfTabs" role="group" aria-label={fr?'Mesure':'Metric'}>
        {views.map(([Icon,f,e],i)=><button type="button" key={e} onClick={()=>select(i)} aria-pressed={i===active}>
          <Icon size={16}/>{fr?f:e}
        </button>)}
      </div>
      <button type="button" className="perfMore" aria-expanded={details} aria-controls="perfCharts" onClick={()=>expand(!details)}>
        {details?(fr?'Masquer les séries':'Hide runs'):(fr?'Voir les séries':'Show runs')}<ChevronDown size={17}/>
      </button>
    </div>
    <div className="perfGrid" id="perfCharts" aria-live="polite">
      {views[active][3].map(id=><Chart key={id} id={id} fr={fr} details={details}/>)}
    </div>
    <div className="perfInfo">
      <div>
        <strong>{fr?'Médiane sur '+data.rounds+' lancements par moteur et par test':'Median of '+data.rounds+' launches per runtime and workload'}</strong>
        <p>{notes[active][fr?0:1]}</p>
        {details&&<p>{fr?'Séries affichées de gauche à droite, dans l’ordre des lancements.':'Individual runs are shown from left to right in launch order.'}</p>}
      </div>
      <div className="perfHost">
        <strong>{cpu} · {data.ramGiB} {fr?'Gio':'GiB'}</strong>
        <p>Windows 11 · Flash Player {data.player.replaceAll(',','.')} · {data.hosts.js.split('.')[0]}<br/>{date} · <a href={source+'/results.json'}>{fr?'Données brutes':'Raw data'} <ArrowUpRight size={14}/></a></p>
      </div>
    </div>
  </div></section>
}
