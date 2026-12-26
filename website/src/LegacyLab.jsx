import React from 'react'
import {ArrowDownToLine, ArrowUpRight, ChevronDown, Play} from 'lucide-react'
import results from '../../benchmarks/avm1/results.json'
import './legacy.css'

const extra = Object.keys(results.additional).length
const gaps = Object.keys(results.differences)
const properties = Object.keys(results.descriptors)
const services = results.browserServices
const observed = results.initialMatches + extra + properties.length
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
    [observed-services.length,'Standard'],
    [services.length,fr?'Mode web':'Web mode'],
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
        <div className="legacyCount"><b>{fr?'Types et présence':'Types and presence'}</b><strong>{observed} / {total}</strong></div>
        <div aria-hidden="true" className="legacyBar">{legend.map(([n,label])=><i key={label} hidden={!n} style={{flex:n}}/>)}</div>
        <div className="legacyLegend">{legend.map(([n,label])=><span key={label}><i/>{n} {label}</span>)}</div>
        <p className="legacyHint">{fr
          ? `Les ${total} entrées concordent en type ou en présence. Le mode web ajoute des fonctions à ${services.length} d’entre elles. Les deux exports passent aussi ${results.browserChecks.length} tests dans le navigateur, sans code à écrire dans la page.`
          : `All ${total} entries match by type or presence. Web mode adds functionality to ${services.length} of them. Both exports also pass ${results.browserChecks.length} browser checks without custom page code.`}</p>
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
      <summary><ChevronDown size={18}/>{fr?'Ce que vérifie le catalogue':'What the catalogue checks'}<span>AVM1</span></summary>
      <div>
        <div><h4>{fr?'Mode web facultatif':'Optional web mode'}</h4>
          <p>{fr?'Flash Player laisse ces services inactifs dans nos essais. Active ':'Flash Player leaves these services idle in our tests. Set '}<code>avm1.browserServices</code>{fr?' dans network.json pour utiliser les fonctions du navigateur. Tu peux par exemple créer une diapositive PowerPoint à partir d’une image PNG ou JPEG.':' to true in network.json to use browser features. For example, you can turn a PNG or JPEG into a PowerPoint slide.'}</p>
          <ul>{services.map(name=><li key={name}><code>{name}</code></li>)}</ul>
        </div>
        <div><h4>{fr?'Requêtes de MovieClip':'MovieClip requests'}</h4>
          <p>{fr?'Le moteur reconnaît directement GET et POST, même en minuscules. Le banc compare les requêtes locales et le rappel onData avec Flash Player.':'The runtime recognizes GET and POST directly, even in lowercase. The lab compares local requests and the onData callback with Flash Player.'}</p>
          <h4>{fr?'Propriétés présentes mais illisibles au départ':'Properties that initially read as undefined'}</h4>
          <ul>{properties.map(name=><li key={name}><code>{name}</code></li>)}</ul>
          <p>{fr?'Le banc vérifie leur présence avant toute écriture, puis compare les effets d’une affectation et d’une suppression avec Flash Player. Une concordance de type ne garantit pas tous les usages.':'The lab checks ownership before any write, then compares assignment and deletion with Flash Player. A matching type alone cannot verify every use.'}</p>
          {gaps.length>0 && <><h4>{fr?'Écarts de type':'Type differences'}</h4>
            <ul>{gaps.map(name=><li key={name}><code>{name}</code></li>)}</ul></>}
          {results.unresolved.length>0 && <><h4>{fr?'Indéterminés':'Inconclusive'}</h4>
            <ul>{results.unresolved.map(name=><li key={name}><code>{name}</code></li>)}</ul></>}
          <a className="more" href={repo+'/tree/main/benchmarks/avm1'}>{fr?'Protocole et résultats':'Method and results'} <ArrowUpRight size={16}/></a>
        </div>
      </div>
    </details>
  </div></section>
}
