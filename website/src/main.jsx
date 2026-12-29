import React, {useEffect, useRef, useState} from 'react'
import {createRoot} from 'react-dom/client'
import {ArrowLeft, ArrowRight, ArrowDown, ArrowDownToLine, ArrowUpRight, ArrowUp, Github, Pause, CodeXml, PenTool, PanelsTopLeft, RotateCcw, Menu, X, MoveUpRight} from 'lucide-react'
import {Play, Expand, Volume2, VolumeX} from 'lucide-react'
import {rig} from './robot'
import {languages, initialLanguage, saveLanguage} from './strings'
import audit from './snapshot.json'
import './style.css'
import Performance from './Performance'
import LegacyLab from './LegacyLab'
import Release, {version} from './Release'

const repo='https://github.com/GregVido/Flash-Studio'
const releases=repo+'/releases/latest'
const reduce=window.matchMedia('(prefers-reduced-motion: reduce)')
const animation = Math.random() < 0.5 ? 'wave' : 'loop'

function Brand(){
  return <a className="brand" href="#top"><img width="39" height="39" src="./nova.svg" alt=""/>SWF Nova</a>
}

function Nav({lang, t, onLanguage}){
  const [open,toggle]=useState(false)
  return <header id="top"><div className="bar wrap">
    <Brand/>
    <nav onClick={()=>toggle(false)} className={open?'open':''} id="links">
      <a href="#studio">{t.features}</a><a href="#demos">{t.examples}</a><a href="#avm1">Labs</a>
      <a href="#performance">{lang==='fr'?'Performances':'Performance'}</a>
      <a href={repo+t.readme}>{t.docs} <ArrowUpRight size={14}/></a>
    </nav>
    <div className="utilities">
      <div className="languages" role="group" aria-label={t.language}>
        {['fr','en'].map(code=><button key={code} type="button" lang={code} aria-pressed={lang===code}
          aria-label={code==='fr'?'Français':'English'} onClick={()=>onLanguage(code)}>{code.toUpperCase()}</button>)}
      </div>
      <a className="source" href={repo} aria-label="GitHub"><Github size={19}/><span>GitHub</span><ArrowUpRight size={15}/></a>
      <button className="menu" aria-label={open?t.closeMenu:t.openMenu} aria-expanded={open} aria-controls="links" onClick={()=>toggle(!open)}>{open?<X/>:<Menu/>}</button>
    </div>
  </div></header>
}

function Preview({label}){
  const [fallback,failed]=useState(false)
  const canvas=useRef()
  useEffect(()=>{
    const element=canvas.current
    let scene
    try {scene=rig(element)}catch{failed(true);return}
    let frame=0, start, id, visible=false
    const draw=()=>scene.pose(frame,animation)
    function animate(now){
      if(start===undefined)start=now-frame*(1000/30)
      const next=Math.floor((now-start)*.03)%180
      if(next!==frame){frame=next;draw()}
      id=requestAnimationFrame(animate)
    }
    function sync(){
      cancelAnimationFrame(id)
      start=undefined
      if(reduce.matches){frame=0;draw()}
      else if(visible && !document.hidden)id=requestAnimationFrame(animate)
    }
    const resize=new ResizeObserver(()=>{scene.resize();draw()})
    const observer=new IntersectionObserver(([entry])=>{visible=entry.isIntersecting;sync()})
    resize.observe(element)
    observer.observe(element)
    reduce.addEventListener('change',sync)
    document.addEventListener('visibilitychange',sync)
    return ()=>{
      cancelAnimationFrame(id)
      observer.disconnect()
      resize.disconnect()
      reduce.removeEventListener('change',sync)
      document.removeEventListener('visibilitychange',sync)
      scene.dispose()
    }
  },[])
  return <div className="preview" data-animation={animation} role="img" aria-label={label}>
    <div className="workplane">
      <div className="orbit o1"/><div className="orbit o2"/>
      <div className="rails"><i/><i/><i/><i/></div>
      <span className="symbolTag">Robot.mc</span>
      <div className="spark spark1"/><div className="spark spark2"/><div className="spark spark3"/>
      <canvas className="bot" ref={canvas}/>
      {fallback&&<img className="fallback" src="./robot.png" alt=""/>}
      <div className="shadow"/>
    </div>
  </div>
}

function Windows(){
  return <svg viewBox="0 0 20 20" fill="currentColor" width="18" height="18" aria-hidden="true">
    <path d="M0 0H9V9H0ZM11 0H20V9H11ZM0 11H9V20H0ZM11 11H20V20H11Z"/>
  </svg>
}

function Hero({t}){
  return <section className="hero"><div className="wrap intro">
    <div className="heroCopy">
      <h1>SWF<br/><em>Nova</em><span className="novaFlare" aria-hidden="true"/></h1>
      <p>{t.intro}</p>
      <div className="actions">
        <a className="primary" href={releases}><Windows/> {t.download} <ArrowDownToLine size={18}/></a>
        <a className="more" href="#studio">{t.explore} <ArrowDown size={18}/></a>
      </div>
      <div className="compat">{t.compatibility} <a href="#release">v{version} · GPL-3.0 <ArrowDown size={13}/></a></div>
    </div>
    <Preview label={t.robot}/>
  </div></section>
}

const features=[
  {id:'scripts',icon:CodeXml,file:'studio-code-loop.gif',still:'studio-scripts.jpg'},
  {id:'editing',icon:PenTool,file:'studio-edit-loop.gif',still:'studio-timeline.jpg'},
  {id:'export',icon:PanelsTopLeft,file:'studio-html5-loop.gif',still:'studio-backend.jpg'}
]
function Reel({feature,motion,title,lang}){
  const filename=lang==='fr'?feature.file.replace('.gif','-fr.gif'):feature.file
  const still=lang==='fr'?feature.still.replace('.jpg','-fr.jpg'):feature.still
  const [fallback,showGif]=useState(false)
  const video=useRef(null)
  useEffect(()=>{
    const player=video.current
    if(!player)return
    const observer=new IntersectionObserver(([entry])=>{
      if(!entry.isIntersecting)player.pause()
      else player.play().catch(error=>{
        if(error.name!=='AbortError'&&player.isConnected)showGif(true)
      })
    })
    observer.observe(player)
    return ()=>observer.disconnect()
  },[motion,fallback])
  const alt='SWF Nova · '+title
  if(!motion||fallback)return <img alt={alt} src={'./'+(motion?filename:still)} loading="lazy"/>
  return <video ref={video} width="1280" height="800" muted loop playsInline
    preload="metadata" poster={'./'+still} aria-label={alt} onError={()=>showGif(true)}
    src={'./'+filename.replace('.gif','.mp4')}/>
}

function Studio({t,lang}){
  const [current,select]=useState(0),feature=features[current],copy=t[feature.id]
  const [motion,setMotion]=useState(!reduce.matches)
  useEffect(()=>{
    const changed=()=>setMotion(!reduce.matches)
    reduce.addEventListener('change',changed)
    return ()=>reduce.removeEventListener('change',changed)
  },[])
  return <section className="studio wrap" id="studio">
    <div className="eyebrow"><span>01</span> / {t.features.toUpperCase()}</div>
    <div className="sectionTop">
      <h2>{t.studio}<span>.</span></h2>
      <div className="tabs">{features.map(({id,icon:Icon},i)=><button key={id} onClick={()=>select(i)} aria-pressed={i===current}><Icon size={17}/>{t[id].name}</button>)}</div>
    </div>
    <div className="demo" key={feature.id}>
      <div className="demoCopy">
        <div className="num">0{current+1} / 03</div>
        <h3>{copy.title}</h3>
        <p>{copy.text}</p>
        <button className="replay" onClick={()=>setMotion(!motion)}>{motion?<Pause size={15}/>:<RotateCcw size={15}/>}{motion?t.still:t.demo}</button>
      </div>
      <div className="demoScreen"><Reel key={lang} lang={lang} feature={feature} motion={motion} title={copy.title}/></div>
    </div>
  </section>
}

const movies={
  OrbitHop:{title:'Orbit Hop',src:'OrbitHop/OrbitHop',width:960,height:540},
  Prism:{title:'Prism',src:'Prism/Prism',width:960,height:540},
  LegacyWasm:{title:'AVM1 Lab',src:'legacy/wasm/AvmLab',width:960,height:540},
  LegacyJS:{title:'AVM1 Lab',src:'legacy/js/AvmLab',width:960,height:540},
  Lab:{title:'AVM2 Lab',src:'demo/SWFNova-Lab',width:1120,height:700}
}

function MovieDialog({id,lang,t,onClose}){
  const dialog=useRef(null),viewport=useRef(null),frame=useRef(null),keys=useRef(new Set())
  const {width,height,title,src}=movies[id],game=id==='OrbitHop',audio=game||id==='Prism'
  const [muted,setMuted]=useState(false)
  const [ready,setReady]=useState(false)
  const [hasError,setError]=useState(false)
  function key(code,down){
    const doc=frame.current?.contentDocument
    const stage=doc?.getElementById('stage')
    if(!stage || keys.current.has(code)===down)return
    if(down)keys.current.add(code)
    else keys.current.delete(code)
    const name=({37:'ArrowLeft',39:'ArrowRight',32:'Space',77:'KeyM',82:'KeyR'})[code]
    stage.dispatchEvent(new doc.defaultView.KeyboardEvent(down?'keydown':'keyup',{
      bubbles:true,cancelable:true,keyCode:code,which:code,code:name,key:code===32?' ':name
    }))
  }
  function releaseKeys(){for(const k of keys.current)key(k,false)}
  useEffect(()=>{
    const modal=dialog.current
    modal.showModal()
    const size=new ResizeObserver(([entry])=>{
      const r=entry.contentRect
      viewport.current?.style.setProperty('--stage-scale',Math.min(r.width/width,r.height/height))
    })
    size.observe(viewport.current)
    window.addEventListener('blur',releaseKeys)
    return ()=>{size.disconnect();window.removeEventListener('blur',releaseKeys)}
  },[])
  function frameReady(event){
    const win=event.currentTarget.contentWindow
    const area=win.document.getElementById('stage')
    if(!area){setError(true);return}
    win.addEventListener('keydown',e=>{
      if(e.keyCode===77&&!e.repeat&&audio)setMuted(m=>!m)
      if(e.key==='Escape'&&!document.fullscreenElement)dialog.current?.close()
      if(game&&['ArrowLeft','ArrowRight','ArrowUp','Space'].includes(e.code))e.preventDefault()
    })
    if(audio)area.style.touchAction='none'
    if(id!=='Lab')area.focus({preventScroll:true})
    setReady(true)
  }
  function expand(){
    if(document.fullscreenElement)document.exitFullscreen()
    else dialog.current.querySelector('.screenGroup').requestFullscreen?.()
  }
  function control(label,code,icon){
    return <button aria-label={label} disabled={!ready}
      onPointerDown={e=>{e.preventDefault();e.currentTarget.setPointerCapture(e.pointerId);key(code,true)}}
      onPointerUp={()=>key(code,false)} onPointerCancel={()=>key(code,false)}
      onLostPointerCapture={()=>key(code,false)}
      onContextMenu={e=>e.preventDefault()}
      onKeyDown={e=>{if(e.key===' '||e.key==='Enter'){e.preventDefault();key(code,true)}}}
      onKeyUp={()=>key(code,false)} onBlur={()=>key(code,false)}>{icon}</button>
  }
  return <dialog className={'liveLab '+id} ref={dialog} onClose={onClose}
    aria-label={id==='Lab'?t.demoTitle:title}
    onClick={e=>{if(e.target===dialog.current)dialog.current.close()}}>
    <div className="screenGroup">
      <div className="liveTools">
        <b><i/>{title}</b><span>{id==='LegacyJS'?'JavaScript':'WebAssembly'}</span>
        {audio&&<button aria-label={muted?t.unmute:t.mute} title={(muted?t.unmute:t.mute)+' (M)'} disabled={!ready}
          onClick={()=>{key(77,true);key(77,false);frame.current?.contentDocument.getElementById('stage')?.focus()}}>
          {muted?<VolumeX size={17}/>:<Volume2 size={17}/>}
        </button>}
        {game&&<button aria-label={t.restart} onClick={()=>{key(82,true);key(82,false);frame.current?.contentDocument.getElementById('stage')?.focus()}}><RotateCcw size={17}/></button>}
        {document.fullscreenEnabled&&<button className="expand" onClick={expand} aria-label={t.openLab}><Expand size={18}/></button>}
        <button autoFocus onClick={()=>dialog.current.close()} aria-label={t.closeLab}><X size={20}/></button>
      </div>
      <div ref={viewport} className="demoViewport" style={{aspectRatio:width+'/'+height}}>
        {hasError?<p role="alert">{t.failed}</p>:<iframe ref={frame} title={title}
          style={{width,height}} src={'./'+src+'.html?lang='+lang} onLoad={frameReady} referrerPolicy="no-referrer"/>}
      </div>
      {game&&<div className="gamepad">
        {control(t.left,37,<ArrowLeft size={24}/>)}
        {control(t.right,39,<ArrowRight size={24}/>)}
        <small>{t.controls}</small>
        {control(t.jump,32,<><ArrowUp size={19}/>{t.jump}</>)}
      </div>}
    </div>
  </dialog>
}

function Gallery({t,lang,launch}){
  return <section className="gallery wrap" id="demos">
    <div className="eyebrow"><span>02</span> / {t.examples.toUpperCase()}</div>
    <div className="sectionTop"><h2>{t.playground}<span>.</span></h2></div>
    <div className="games">
      {['OrbitHop','Prism'].map(id=>{
        const item=movies[id],copy=t[id]
        return <article className="gameCard" key={id}>
          <button className="gamePreview" onClick={()=>launch(id)} aria-label={copy.play+' · '+item.title}>
            <img width="960" height="540" loading="lazy" src={'./'+id+(id==='OrbitHop'?'-'+lang:'')+'.png'} alt={item.title}/>
          </button>
          <div className="gameInfo">
            <div className="num">{copy.type}</div>
            <h3>{item.title}</h3>
            <p>{copy.text}</p>
            <div className="playRow">
              <button className="launch" onClick={()=>launch(id)}><Play size={16} fill="currentColor"/>{copy.play}</button>
              <a href={'./'+item.src+'.swf'} download><ArrowDownToLine size={16}/>SWF</a>
            </div>
          </div>
        </article>
      })}
    </div>
  </section>
}

function LiveLab({t,launch}){
  return <div className="labLaunch">
    <img src="./lab.png" alt={t.labImage} width="1120" height="700" loading="lazy"/>
    <div className="labAction">
      <button className="demoLaunch launch" onClick={()=>launch('Lab')}>
        <Play size={16} fill="currentColor"/>{t.tryLab}
      </button>
      <p>{t.demoNote}</p>
    </div>
  </div>
}

function Lab({t,launch}){
  const [runtime,setRuntime]=useState('WebAssembly')
  const result=audit.results[runtime]
  const {runtime:services,network,media}=runtime==='Flash Player'?audit.nativeGroups:audit.webGroups
  const mediaTotal=media.announced+media.gaps+media.unavailable
  const networkTotal=network.announced+network.gaps+network.unavailable
  const serviceTotal=services.announced+services.gaps+services.unavailable
  return <section className="lab" id="lab"><div className="wrap">
    <div className="eyebrow"><span>03B</span> / {t.benchmark.toUpperCase()}</div>
    <div className="sectionTop"><h2>AVM2 Lab<span>.</span></h2><a className="source" href="./SWFNova-Lab.swf" download><ArrowDownToLine size={17}/>{t.getLab}</a></div>
    <div className="bench">
      <div>
        <div className="tabs">{Object.keys(audit.results).map(k=><button key={k} onClick={()=>setRuntime(k)} aria-pressed={runtime===k}>{k}</button>)}</div>
        <div key={runtime} className="stats">
          {[
            [result.passed,audit.functionalScenarios,t.tests+(result.contextual?' · '+result.contextual+' '+t.contextual:'')],
            [audit.opcodes.checked,audit.opcodes.known,t.formats+' · '+audit.opcodes.rejected+' '+t.rejected],
            [audit.opcodes.verified,audit.opcodes.present,t.instructions],
            [result.announced,audit.members,t.members],
            [media.announced,mediaTotal,t.media],
            [network.announced,networkTotal,t.network],
            [services.announced,serviceTotal,t.runtime]
          ].map(([value,total,name])=>
            <div className="stat" key={name}><span>{name}</span><b>{value} <small>/ {total}</small></b><div><i style={{width:100*value/total+'%'}}/></div></div>)}
        </div>
        <p className="labNote">{t.inspection}</p>
        <a className="more" href={repo+'/tree/main/benchmarks/avm2'}>{t.protocol} <MoveUpRight size={16}/></a>
      </div>
      <LiveLab t={t} launch={launch}/>
    </div>
  </div></section>
}

function App(){
  const [lang,setLang]=useState(()=>{
    const code=new URLSearchParams(location.search).get('lang')
    return code==='en'||code==='fr'?code:initialLanguage()
  })
  const [movie,launch]=useState(()=>{
    const id=new URLSearchParams(location.search).get('demo')
    return Object.hasOwn(movies,id)?id:null
  })
  useEffect(()=>{
    const id=location.hash.slice(1)
    if(['demos','studio','avm1','lab','performance'].includes(id))document.getElementById(id)?.scrollIntoView({behavior:'instant'})
  },[])
  function dismiss(){
    const url=new URL(location.href)
    if(url.searchParams.has('demo')){
      url.searchParams.delete('demo')
      url.searchParams.delete('lang')
      url.hash=movie==='Lab'?'lab':movie?.startsWith('Legacy')?'avm1':'demos'
      history.replaceState(null,'',url)
      document.querySelector(url.hash)?.scrollIntoView({behavior:'instant'})
    }
    launch(null)
  }
  const t=languages[lang]
  useEffect(()=>{
    document.documentElement.lang=lang
    document.title=t.title
    document.querySelector('meta[name="description"]').content=t.description
  },[lang,t])
  function choose(code){
    if(lang===code)return
    saveLanguage(code)
    setLang(code)
    if(matchMedia('(prefers-reduced-motion: reduce)').matches)return
    const direction=code==='en'?1:-1
    document.querySelectorAll('nav a,.heroCopy,.releaseGrid,.sectionTop,.demoCopy,.stats,.labNote,.gameInfo,.labLaunch p,.perfIntro,.perfControls,.perfGrid,.perfInfo,.legacyReadings,footer a').forEach((el,i)=>{
      el.getAnimations().filter(a=>a.id==='translate').forEach(a=>a.cancel())
      el.animate([{opacity:0,transform:'translateX('+direction*12+'px)'},{opacity:1,transform:'none'}],
        {duration:360,delay:(i%4)*35,fill:'backwards',easing:'cubic-bezier(.16,1,.3,1)',id:'translate'})
    })
  }
  return <><Nav t={t} lang={lang} onLanguage={choose}/><main><Hero t={t}/><Release lang={lang}/><Studio t={t} lang={lang}/><Gallery t={t} lang={lang} launch={launch}/><LegacyLab lang={lang} launch={launch} repo={repo}/><Lab t={t} launch={launch}/><Performance lang={lang}/></main>
  {movie&&<MovieDialog id={movie} t={t} lang={lang} onClose={dismiss}/>}
  <footer className="wrap"><Brand/><a href={repo+'/issues'}>{t.bug} <ArrowUpRight size={16}/></a><a href="#top">{t.top} <ArrowUp size={16}/></a></footer></>
}
createRoot(document.querySelector('#root')).render(<App/>)
