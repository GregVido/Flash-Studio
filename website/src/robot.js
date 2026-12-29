import * as T from 'three'
import { RoundedBoxGeometry } from 'three/examples/jsm/geometries/RoundedBoxGeometry.js'
import { RoomEnvironment } from 'three/examples/jsm/environments/RoomEnvironment.js'

// Pose is a pure function of the timeline, including the fingers and eyelids.
export function rig(canvas){
  const renderer = new T.WebGLRenderer({canvas,antialias:true,alpha:true,powerPreference:'low-power'})
  renderer.setPixelRatio(Math.min(1.7,devicePixelRatio))
  const scene=new T.Scene(), camera=new T.PerspectiveCamera(29,1,0.1,70)
  camera.position.set(0,.15,12.6)
  const pm=new T.PMREMGenerator(renderer), room=new RoomEnvironment()
  const env=pm.fromScene(room,0.04)
  scene.environment=env.texture
  scene.environmentIntensity=.61
  pm.dispose();room.dispose()
  const mat=(color,metalness=.2,roughness=.28)=>new T.MeshStandardMaterial({color,metalness,roughness})
  const enamel=mat(0xfff3e1,.27,.25), metal=mat(0x51403a,.65,.25), shellOrange=mat(0xff570e,.4,.24),
    glass=mat(0x160e0e,.52,.2),black=mat(0x231811,.3,.28),tangerine=mat(0xff861f,.42,.18),gold=mat(0xffc34f,.45,.2),
    glow=new T.MeshBasicMaterial({color:0xffbd54}),amber=new T.MeshBasicMaterial({color:0xfff2a7})
  const place=(parent,obj,x=0,y=0,z=0)=>{obj.position.set(x,y,z);parent.add(obj);return obj}
  const group=(parent,...pos)=>place(parent,new T.Group(),...pos)
  const geoCache=new Map()
  const geometry=(k,create)=>{if(!geoCache.has(k))geoCache.set(k,create());return geoCache.get(k)}
  const solid=(p,g,m,...pos)=>place(p,new T.Mesh(g,m),...pos)
  const box=(p,m,w,h,d,r,...pos)=>solid(p,geometry([w,h,d,r].join(),()=>new RoundedBoxGeometry(w,h,d,5,r)),m,...pos)
  const ball=(p,m,r,...pos)=>solid(p,geometry('s'+r,()=>new T.SphereGeometry(r,32,20)),m,...pos)
  const drum=(p,m,r,h,...pos)=>solid(p,geometry('c'+[r,h],()=>new T.CylinderGeometry(r,r,h,40)),m,...pos)
  const lamp=(c,intensity,x,y,z)=>place(scene,new T.DirectionalLight(c,intensity),x,y,z)
  lamp(0xffffff,2.25,4,7,5);lamp(0xff510b,3.8,5,-3,-5);lamp(0xff8a36,2.2,-4,-1,1);lamp(0xffd5a5,1.9,-4,4,-3)
  const bot=group(scene),head=group(bot,0,.73,0),body=group(bot,0,-.8,0)
  box(head,enamel,3.44,2.14,1.91,.73)
  box(head,metal,3.3,1.94,1.07,.53,0,-.015,.47)
  box(head,tangerine,3.29,1.925,.94,.46,0,.015,.565)
  box(head,black,3.16,1.8,.89,.44,0,0,.631)
  box(head,glass,2.94,1.63,.65,.32,0,-.012,.81)
  const aerial=group(head,0,1.03,-.12)
  drum(aerial,metal,.18,.18)
  drum(aerial,shellOrange,.055,.52,0,.3,0)
  ball(aerial,gold,.19,0,.65,0)
  ball(aerial,amber,.08,-.06,.705,.135)
  const eyes=[],fins=[],hands=[]
  // Soft light from the visor, generated locally.
  const tile=document.createElement('canvas')
  tile.width=tile.height=96
  const ctx=tile.getContext('2d'),g=ctx.createRadialGradient(48,48,1,48,48,48)
  g.addColorStop(0,'rgba(255,144,42,.55)');g.addColorStop(1,'rgba(255,144,42,0)')
  ctx.fillStyle=g;ctx.fillRect(0,0,96,96)
  const halo=new T.CanvasTexture(tile),haloMat=new T.SpriteMaterial({map:halo,transparent:true,depthWrite:false,blending:T.AdditiveBlending})
  const lightPanel=new T.MeshBasicMaterial({map:halo,transparent:true,opacity:.48,depthWrite:false,blending:T.AdditiveBlending})
  for(const s of [-1,1]){
    let eye=group(head,.54*s,0,1.15)
    eyes.push(eye)
    box(eye,glow,.285,.56,.14,.07)
    solid(eye,geometry('halo',()=>new T.PlaneGeometry(1.14,1.41)),lightPanel,0,0,.082)
    const ear=group(head,s*1.67,-.05,-.08)
    ear.rotation.z=-s*Math.PI/2
    drum(ear,metal,.62,.27);drum(ear,shellOrange,.545,.27,0,.13);drum(ear,metal,.37,.11,0,.26)
    drum(ear,glow,.265,.12,0,.27)
    for(let i=0;i<3;i++)box(head,shellOrange,.048,.12,.02,.009,s*(.94+.107*i),-.34,1.142).rotation.z=-.4
    const fin=group(body,s*.62,-.51,0)
    fins.push(fin)
    box(fin,shellOrange,.41,.55,.69,.19)
    box(fin,metal,.33,.31,.56,.14,0,-.23,0)
    box(fin,glow,.23,.1,.38,.04,0,-.38,0)
    const arm=group(body,s*.94,.22,0)
    ball(arm,metal,.3)
    const elbow=group(arm,0,-.53,0)
    box(arm,shellOrange,.38,.64,.47,.18,0,-.27,0)
    ball(elbow,metal,.25)
    box(elbow,enamel,.52,.62,.62,.25,0,-.29,0)
    drum(elbow,shellOrange,.29,.12,0,-.52,0)
    const hand=group(elbow,0,-.85,0)
    box(hand,black,.55,.54,.45,.19)
    const fingers=[]
    for(let j=-1;j<2;j++){
      const finger=group(hand,j*.182,-.185,0)
      box(finger,enamel,.174,.35-Math.abs(j)*.04,.24,.085,0,-.12,0)
      fingers.push(finger)
    }
    box(hand,enamel,.21,.33,.27,.095,.284*s,0,.05).rotation.z=.62*s
    hands.push({arm,elbow,hand,fingers,s})
  }
  drum(body,metal,.45,.64,0,.58,0)
  box(body,enamel,1.89,1.21,1.39,.48)
  box(body,metal,1.3,.73,.33,.16,0,0,.58)
  box(body,black,1.18,.61,.27,.13,0,0,.66)
  box(body,amber,.49,.108,.07,.03,0,0,.79)
  drum(body,metal,.5,.21,0,-.58,0)
  drum(body,glow,.405,.1,0,-.69,0)
  const flame=group(body,0,-.74,0)
  ball(flame,glow,.26,0,-.15,0).scale.y=1.6
  place(flame,new T.Sprite(haloMat),0,-.12,.1).scale.set(2,2,1)
  const resize=()=>{
    const w=canvas.clientWidth,h=canvas.clientHeight
    if(!w||!h)return
    renderer.setSize(w,h,false);camera.aspect=w/h
    camera.position.z=12.6*Math.max(1,1.1/camera.aspect)
    camera.updateProjectionMatrix()
  }
  resize()
  return {
    resize,
    pose(frame,mode,amount=1){
      const t=frame*Math.PI/90, b=Math.sin(t*2), waving=mode==='wave'
      bot.position.set(0,.12*b-.08,0)
      bot.rotation.set(-.04+.04*Math.cos(t*2),-.36+.13*Math.sin(t),.1+.05*b)
      head.rotation.set(.08+.06*b,-.07+.15*Math.sin(t),-.14+.08*Math.cos(t*2))
      aerial.rotation.z=.1*Math.sin(t*4)
      eyes.forEach(e=>{e.scale.y=1-.93*Math.pow(Math.max(Math.cos(t*2-2),0),150)})
      for(const {arm,elbow,hand,fingers,s} of hands){
        arm.scale.y=mode==='raise'&&s===-1?1.58:1
        const lift=waving&&s===1
        arm.rotation.z=lift?1.05+.1*b:s*(.53+.15*b+(waving?0:.86))
        elbow.rotation.z=lift?1.22+.33*Math.sin(6*t):s*(.25+.14*b)
        elbow.rotation.x=lift?-.26:-.43
        hand.rotation.z=lift?.25*Math.sin(6*t):0
        fingers.forEach((f,i)=>{f.rotation.x=lift?-.12:-1.22; f.rotation.z=lift?(i-1)*.23:0})
        fingers.forEach(f=>f.scale.y=1)
        if(mode==='point'||mode==='raise'){
          const up=mode==='raise'
          bot.rotation.y=-.23+.035*b
          bot.rotation.z=.03*b
          head.rotation.y=-.18
          head.rotation.x=up?-.23:.02
          bot.position.x=up?.47:.58
          if(s===-1){
            // Reach around the visor and straighten only the index finger.
            arm.rotation.z=up?-1.94:-1.36
            elbow.rotation.z=up?-.46+.055*b:-.28+.07*b
            elbow.rotation.x=-.34
            hand.rotation.z=up?-.53:0
            fingers.forEach((f,i)=>{
              f.rotation.x=i===0?0:-1.85
              f.scale.y=i===0?1.65:1
            })
          }else{
            arm.rotation.z=.42+.05*b
            elbow.rotation.z=.18
          }
        }
      }
      fins.forEach((f,i)=>f.rotation.z=(i-.5)*(.96+.32*b))
      flame.scale.y=.74+.25*Math.sin(8*t)
      if(mode==='loop'){bot.rotation.z+=t; bot.scale.setScalar(.87)}else bot.scale.setScalar(1)
      // The guide uses three strips sharing a neutral pose. Any gesture can
      // fold back into hover before the next one, including during a turn.
      if(mode==='bank'||amount!==1){
        const flying=mode==='bank', a=amount
        const blend=(rest,active)=>rest+(active-rest)*a
        bot.position.set(flying?0:bot.position.x*a,-.08+(flying?.28*a:0),0)
        bot.rotation.set(flying?.16*a:0,flying?.68*a:bot.rotation.y*a,flying?-.14*a:0)
        head.rotation.set(flying?-.19*a:head.rotation.x*a,flying?.2*a:head.rotation.y*a,flying?0:head.rotation.z*a)
        aerial.rotation.z=flying?.36*a:0
        flame.scale.y=blend(.74,flying?1.37:.74)
        for(const {arm,elbow,hand,fingers,s} of hands){
          arm.scale.y=blend(1,arm.scale.y)
          arm.rotation.z=blend(s*.53,flying?(s>0?1.34:-1.18):arm.rotation.z)
          elbow.rotation.z=blend(s*.25,flying?s*.29:elbow.rotation.z)
          elbow.rotation.x=blend(-.43,flying?-s*.68:elbow.rotation.x)
          hand.rotation.z*=a
          for(const finger of fingers){
            finger.rotation.x=blend(-1.22,finger.rotation.x)
            finger.scale.y=blend(1,finger.scale.y)
          }
        }
        fins.forEach((f,i)=>f.rotation.z=(i-.5)*(.96+(flying?.8*a:0)))
      }
      renderer.render(scene,camera)
    },
    dispose(){
      geoCache.forEach(g=>g.dispose());scene.traverse(o=>o.material?.dispose())
      halo.dispose();env.dispose();renderer.dispose()
    }
  }
}
