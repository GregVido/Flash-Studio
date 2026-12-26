import React from 'react'
import {ArrowUpRight, Code2, FileLock2, MousePointer2, FlaskConical, Terminal} from 'lucide-react'
import tourFr from '../../docs/media/studio-guide-fr.png?inline'
import tourEn from '../../docs/media/studio-guide.png?inline'
import './release.css'

export const version='1.4.0'
const project='https://github.com/GregVido/Flash-Studio'
const copy={
  fr:{
    notes:'Notes de version', title:'Nouveautés', preview:'Voir le robot en action',
    exportTitle:'ActionScript 2 sur le web', exportText:'Exportez vos SWF en JavaScript ou en WebAssembly avec leurs dessins, leurs images et leurs champs de texte dynamiques.',
    interaction:'Interactions', events:'Les clips réagissent à la souris, au clavier et au redimensionnement de la scène. Les scripts peuvent échanger des données avec la page.',
    lab:'AVM1 Lab', benchmark:'Lancez le même banc d’essai dans les deux exports et comparez les résultats à ceux enregistrés dans Flash Player.',
    tour:'Le studio en neuf étapes', alt:'Visite de Flash Studio, de la bibliothèque de ressources à la scène.',
    steps:'Ouvrez Visite guidée sur l’accueil ou dans Paramètres. Suivez le robot dans deux exemples intégrés. Utilisez les flèches pour changer d’étape et Échap pour revenir à votre projet.',
    files:'À l’ouverture, vous pouvez mémoriser votre choix pour un fichier ou un dossier. La case est décochée par défaut.',
    cli:'En mode automatisé, FlashTool ouvre les fichiers en lecture seule. Utilisez --owner uniquement pour vos propres SWF.',
    license:'Le logiciel est sous licence GPL-3.0 uniquement. Vos SWF conservent leurs licences.'
  },
  en:{
    notes:'Release notes', title:'What’s new', preview:'Watch the robot in action',
    exportTitle:'ActionScript 2 on the web', exportText:'Export SWFs to JavaScript or WebAssembly with their drawings, bitmaps and dynamic text fields.',
    interaction:'Interactions', events:'Movie clips respond to mouse, keyboard and stage resize events. Scripts can exchange data with the hosting page.',
    lab:'AVM1 Lab', benchmark:'Run the same suite in both exports and compare the results with the reference recorded in Flash Player.',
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
      <article><Code2/><h3>{t.exportTitle}</h3><p>{t.exportText}</p></article>
      <article><MousePointer2/><h3>{t.interaction}</h3><p>{t.events}</p></article>
      <article><FlaskConical/><h3>{t.lab}</h3><p>{t.benchmark}</p></article>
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
