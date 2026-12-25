import React from 'react'
import {ArrowDownToLine, ArrowUpRight, ChevronDown, Play} from 'lucide-react'
import results from '../../benchmarks/avm1/results.json'
import './legacy.css'

const extra = Object.keys(results.additional).length
const gaps = Object.keys(results.differences)
const observed = results.initialMatches + extra
const total = results.members
const versions = results.versions.join(' · ')

export default function LegacyLab({lang,launch,repo}){
  const fr = lang==='fr'
  const metrics = [
    [results.scenarios,fr?'Tests fonctionnels':'Functional tests'],
    [results.actions,fr?'Instructions émises':'Actions emitted'],
    [results.versionChecks,fr?'Tests multiversions':'Version checks']
  ]
  const legend = [
    [observed,fr?'Concordances':'Matches'],
    [gaps.length,fr?'Écarts':'Differences'],
    [results.unresolved.length,fr?'Indéterminés':'Inconclusive']
  ]
  return <section id="avm1" className="legacyLab"><div className="wrap">
    <div className="eyebrow"><span>03A</span> / ACTIONSCRIPT 2</div>
    <div className="sectionTop">
      <h2>AVM1 Lab<span>.</span></h2>
      <a className="source" href="./AvmLab.swf" download><ArrowDownToLine size={17}/>AvmLab.swf</a>
    </div>
    <div className="legacyGrid">
      <div className="legacyReadings">
        <h3>{fr?'Un même SWF, trois moteurs.':'One SWF, three runtimes.'}</h3>
        <p>{fr?'Les deux exports reproduisent les résultats des tests fonctionnels de Flash Player. Relance le banc d’essai dans ton navigateur.':'Both exports match Flash Player on the functional tests. Run the same suite in your browser.'}</p>
        <dl>{metrics.map(([value,title])=><div key={title}><dt>{title}</dt><dd>{value}</dd></div>)}</dl>
        <div className="legacyVersions">SWF &nbsp; {versions}</div>
        <div className="legacyCount"><b>{fr?'Catalogue API':'API catalogue'}</b><strong>{observed} / {total}</strong></div>
        <div aria-hidden="true" className="legacyBar">{legend.map(([n,label])=><i key={label} style={{flex:n}}/>)}</div>
        <div className="legacyLegend">{legend.map(([n,label])=><span key={label}><i/>{n} {label}</span>)}</div>
        <p className="legacyHint">{fr
          ? `${results.initialMatches} types concordent au démarrage. Les essais sur d’autres versions et objets initialisés confirment ${extra} lectures de plus. Un type identique ne garantit pas tous les comportements.`
          : `${results.initialMatches} types match at startup. Other SWF versions and initialized objects confirm ${extra} more readings. Matching types do not guarantee identical behaviour.`}</p>
      </div>
      <div className="legacyPreview">
        <img src="./avm1-lab.png" width="960" height="540" loading="lazy" alt={fr?'Résultats du banc AVM1 dans le navigateur':'AVM1 benchmark running in the browser'}/>
        <div className="legacyControls">
          {['LegacyWasm','LegacyJS'].map((id,i)=><button type="button" className={i?'source':'launch'} key={id}
            onClick={()=>launch(id)}><Play size={16} fill="currentColor"/>{fr?'Lancer':'Run'} {i?'JavaScript':'WebAssembly'}</button>)}
        </div>
        <p>{fr?'Touches 1 à 4 pour changer de vue, flèches pour tourner les pages.':'Use keys 1–4 to switch views and the arrow keys to turn pages.'}</p>
      </div>
    </div>
    <details className="legacyIssues">
      <summary><ChevronDown size={18}/>{fr?'Voir les écarts et les lectures indéterminées':'Inspect differences and inconclusive readings'}<span>{gaps.length+results.unresolved.length}</span></summary>
      <div>
        <div><h4>{fr?'Écarts de type':'Type differences'}</h4>
          <ul>{gaps.map(name=><li key={name}><code>{name}</code></li>)}</ul>
        </div>
        <div><h4>{fr?'Indéterminés dans les trois moteurs':'Inconclusive in all three runtimes'}</h4>
          <ul>{results.unresolved.map(name=><li key={name}><code>{name}</code></li>)}</ul>
          <p>{fr?'Ces lectures renvoient toujours undefined, même après les essais complémentaires.':'These readings still return undefined after the additional checks.'}</p>
          <a className="more" href={repo+'/tree/main/benchmarks/avm1'}>{fr?'Protocole et résultats':'Method and results'} <ArrowUpRight size={16}/></a>
        </div>
      </div>
    </details>
  </div></section>
}
