import React from 'react'
import {ArrowUpRight, Code2, FileLock2, Layers, Orbit, Terminal} from 'lucide-react'
import {version} from '../package.json'
import tourFr from '../../docs/media/studio-guide-fr.png?inline'
import tourEn from '../../docs/media/studio-guide.png?inline'
import './release.css'

export {version}
const project='https://github.com/GregVido/Flash-Studio'
const copy={
  fr:{
    notes:'Notes de version', title:'Nouveautés', preview:'Voir le robot en action',
    exportTitle:'Export FLA', exportText:'Ouvrez votre SWF dans Adobe Animate sous forme de projet éditable. Retrouvez les scènes, les calques, les symboles et les médias intégrés.',
    scriptTitle:'Sources ActionScript', scriptText:'Retrouvez les classes AS3 dans leurs dossiers. Les identifiants reconstruits restent cohérents entre les scripts et la bibliothèque.',
    studioTitle:'SWF Nova', studioText:'Repérez les outils actifs grâce aux accents orange. Le robot vous guide de la première ouverture à l’export dans la nouvelle interface.',
    tour:'Le studio en neuf étapes', alt:'Visite de SWF Nova, de la bibliothèque de ressources à la scène.',
    steps:'Ouvrez Visite guidée sur l’accueil ou dans Paramètres. Suivez le robot dans deux exemples intégrés. Utilisez les flèches pour changer d’étape et Échap pour revenir à votre projet.',
    files:'À l’ouverture, vous pouvez mémoriser votre choix pour un fichier ou un dossier. La case est décochée par défaut.',
    cli:'En mode automatisé, FlashTool ouvre les fichiers en lecture seule. Utilisez --owner uniquement pour vos propres SWF.',
    license:'Le logiciel est sous licence GPL-3.0 uniquement. Vos SWF conservent leurs licences.'
  },
  en:{
    notes:'Release notes', title:'What’s new', preview:'Watch the robot in action',
    exportTitle:'FLA export', exportText:'Open your SWF as an editable Adobe Animate project with scenes, layers, library symbols and embedded media.',
    scriptTitle:'ActionScript sources', scriptText:'Find AS3 classes in their package folders. Recovered names stay consistent across scripts and library symbols.',
    studioTitle:'SWF Nova', studioText:'Orange accents highlight active tools. Follow the robot through the new interface from opening your first file to exporting it.',
    tour:'The studio in nine steps', alt:'SWF Nova guided tour from the asset library to the stage.',
    steps:'Choose Guided tour on the home screen or in Settings. Follow the robot through two built-in examples. Use the arrow keys to change steps and Esc to return to your project.',
    files:'When opening a file or folder, you can ask SWF Nova to remember your choice. The box is unchecked by default.',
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
      <article><Layers/><h3>{t.exportTitle}</h3><p>{t.exportText}</p></article>
      <article><Code2/><h3>{t.scriptTitle}</h3><p>{t.scriptText}</p></article>
      <article><Orbit/><h3>{t.studioTitle}</h3><p>{t.studioText}</p></article>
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
