import React from 'react'
import {ArrowUpRight, FileLock2, RefreshCw, Terminal, ScanSearch, Bot} from 'lucide-react'
import tourFr from '../../docs/media/studio-guide-fr.png?inline'
import tourEn from '../../docs/media/studio-guide.png?inline'
import './release.css'

const project='https://github.com/GregVido/Flash-Studio'
const copy={
  fr:{
    notes:'Notes de version', title:'Nouveautés', next:'En développement',
    files:'Ouverture maîtrisée', detail:'Un choix par fichier ou dossier. En lecture seule, inspectez le code et extrayez les ressources. La modification et l’export HTML5 restent désactivés.',
    updates:'Mises à jour intégrées', check:'Dans Paramètres, recherchez une version, puis choisissez l’installateur ou le ZIP portable. Flash Studio vérifie son empreinte SHA-256 avant de vous proposer de l’ouvrir.',
    license:'Licence libre', rights:'Le code de Flash Studio est publié sous GNU GPL version 3 uniquement. Vos SWF et leurs ressources conservent leurs licences.',
    cli:'FlashTool en lecture seule par défaut en mode automatisé. Utilisez --owner uniquement pour vos fichiers.',
    search:'Recherche de texte et de références AS2 et AS3 dans les SWF ouverts.',
    tour:'La nouvelle interface en neuf étapes', alt:'Dans Flash Studio, le robot désigne le bouton Scène.',
    steps:'Dans Paramètres, ouvrez Visite guidée. Le robot vous montre comment explorer deux exemples, lire leurs scripts et préparer un export. Appuyez sur Échap pour revenir à votre projet.'
  },
  en:{
    notes:'Release notes', title:'What’s new', next:'In development',
    files:'Choose how to open SWFs', detail:'One choice per file or folder. In read-only mode, inspect code and extract assets while editing and HTML5 export stay disabled.',
    updates:'Built-in updates', check:'Check for updates in Settings, then choose the installer or portable ZIP. Flash Studio checks its SHA-256 digest before offering to open it.',
    license:'Free software', rights:'Flash Studio’s code is available under GNU GPL version 3 only. Your SWFs and their assets keep their own licenses.',
    cli:'Automated FlashTool commands default to read-only. Use --owner only for files you own.',
    search:'Find text and AS2 or AS3 references across open SWFs.',
    tour:'The new workspace in nine steps', alt:'The robot points to the Stage button in Flash Studio.',
    steps:'Open Settings and choose Guided tour. The robot walks you through two sample movies, their scripts and export options. Press Esc to return to your project.'
  }
}

export default function Release({lang}){
  const t=copy[lang]
  return <section id="release" className="wrap release">
    <div className="sectionTop">
      <h2>{t.title} <span>1.2.0</span></h2>
      <a className="source" href={project+'/releases/tag/1.2.0'}>{t.notes}<ArrowUpRight size={16}/></a>
    </div>
    <div className="releaseGrid">
      <article><FileLock2/><h3>{t.files}</h3><p>{t.detail}</p></article>
      <article><RefreshCw/><h3>{t.updates}</h3><p>{t.check}</p></article>
      <article><a href={project+'/blob/main/LICENSE'}>GPL-3.0-only <ArrowUpRight size={16}/></a><h3>{t.license}</h3><p>{t.rights}</p></article>
    </div>
    <details><summary>{t.next}</summary>
      <div className="studioTour">
        <img src={lang==='fr'?tourFr:tourEn} alt={t.alt} loading="lazy" width="1320" height="830"/>
        <div>
          <h3><Bot size={24}/>{t.tour}</h3>
          <p>{t.steps}</p>
          <p><ScanSearch size={20}/>{t.search}</p>
          <p><Terminal size={20}/>{t.cli}</p>
        </div>
      </div>
    </details>
  </section>
}
