import React from 'react'
import {ArrowUpRight, Bot, FileLock2, MemoryStick, ScanSearch, Terminal} from 'lucide-react'
import tourFr from '../../docs/media/studio-guide-fr.png?inline'
import tourEn from '../../docs/media/studio-guide.png?inline'
import './release.css'

export const version='1.3.0'
const project='https://github.com/GregVido/Flash-Studio'
const copy={
  fr:{
    notes:'Notes de version', title:'Nouveautés', preview:'Voir le robot en action',
    guide:'Visite guidée', flight:'Le robot décolle, se tourne et pointe le prochain outil. Les bulles apparaissent à son arrivée. La visite respecte le réglage des animations de Windows.',
    search:'Recherche et renommage', symbols:'Recherchez du texte dans les scripts AS2 et AS3 de tous les SWF ouverts. En AS3, retrouvez les références avec Maj + F12 et renommez un symbole dans le SWF actif avec F2.',
    wasm:'Mémoire WebAssembly', buffers:'Les filtres réutilisent de petits blocs de mémoire. Les objets ActionScript créent leurs méthodes liées à la première utilisation.',
    tour:'Le studio en neuf étapes', alt:'Visite de Flash Studio, de la bibliothèque de ressources à la scène.',
    steps:'Ouvrez Visite guidée sur l’accueil ou dans Paramètres. Suivez le robot dans deux exemples intégrés. Utilisez les flèches pour changer d’étape et Échap pour revenir à votre projet.',
    files:'À l’ouverture, vous pouvez mémoriser votre choix pour un fichier ou un dossier. La case est décochée par défaut.',
    cli:'En mode automatisé, FlashTool ouvre les fichiers en lecture seule. Utilisez --owner uniquement pour vos propres SWF.',
    license:'Le logiciel est sous licence GPL-3.0 uniquement. Vos SWF conservent leurs licences.'
  },
  en:{
    notes:'Release notes', title:'What’s new', preview:'Watch the robot in action',
    guide:'Guided tour', flight:'The robot lifts off, turns and points to the next tool. Speech bubbles appear as it lands. The tour respects your Windows animation settings.',
    search:'Search and rename', symbols:'Search AS2 and AS3 scripts across open SWFs. In AS3, press Shift + F12 to find references and F2 to rename a symbol in the active movie.',
    wasm:'WebAssembly memory', buffers:'Filters reuse small blocks of memory. ActionScript objects now bind methods on first use.',
    tour:'The studio in nine steps', alt:'Flash Studio guided tour from the asset library to the stage.',
    steps:'Choose Guided tour on the home screen or in Settings. Follow the robot through two built-in examples. Use the arrow keys to change steps and Esc to return to your project.',
    files:'When opening a file or folder, you can ask Flash Studio to remember your choice. The box is unchecked by default.',
    cli:'Automated FlashTool commands default to read-only. Use --owner only for files you own.',
    license:'The software is licensed under GPL-3.0 only. Your SWFs keep their own licenses.'
  }
}

export default function Release({lang}){
  const t=copy[lang]
  return <section id="release" className="wrap release">
    <div className="sectionTop">
      <h2>{t.title} <span>{version}</span></h2>
      <a className="source" href={project+'/releases/tag/'+version}>{t.notes}<ArrowUpRight size={16}/></a>
    </div>
    <div className="releaseGrid">
      <article><Bot/><h3>{t.guide}</h3><p>{t.flight}</p></article>
      <article><ScanSearch/><h3>{t.search}</h3><p>{t.symbols}</p></article>
      <article><MemoryStick/><h3>{t.wasm}</h3><p>{t.buffers}</p></article>
    </div>
    <details onToggle={event=>{
      if(!event.currentTarget.open) event.currentTarget.querySelector('video').pause()
    }}>
      <summary>{t.preview}</summary>
      <div className="studioTour">
        <video key={lang} src={'./tour-'+lang+'.mp4'} poster={lang==='fr'?tourFr:tourEn}
          aria-label={t.alt} controls muted playsInline preload="none" width="1300" height="820"/>
        <div>
          <h3>{t.tour}</h3>
          <p>{t.steps}</p>
          <p><FileLock2 size={20}/>{t.files}</p>
          <p><Terminal size={20}/>{t.cli}</p>
        </div>
      </div>
    </details>
    <p className="license"><a href={project+'/blob/main/LICENSE'}>GPL-3.0-only <ArrowUpRight size={16}/></a> {t.license}</p>
  </section>
}
