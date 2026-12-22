// Run from website/ with npm ci, Microsoft Edge and FFmpeg installed.
// Render the same articulated model as the landing page. WinUI can play
// the two gestures offline without creating a WebView or a second GPU context.
import {chromium} from 'playwright-core'
import {build} from 'esbuild'
import {spawnSync} from 'node:child_process'
import {mkdtemp, writeFile, rm} from 'node:fs/promises'
import {tmpdir} from 'node:os'
import {join} from 'node:path'

const code=await build({entryPoints:['src/robot.js'],bundle:true,format:'iife',globalName:'Studio',write:false})
const browser=await chromium.launch({channel:'msedge',headless:true,args:['--enable-unsafe-swiftshader']})
const frames=await mkdtemp(join(tmpdir(),'studio-guide-'))
try {
  const page=await browser.newPage()
  await page.setContent('<canvas style="width:312px;height:266px"></canvas>')
  await page.addScriptTag({content:code.outputFiles[0].text})
  await page.evaluate(()=>{window.bot=Studio.rig(document.querySelector('canvas'))})
  for(const pose of ['point','raise']){
    for(let i=0;i<60;i++){
      const png=await page.evaluate(([i,pose])=>{
        bot.pose(i*3,pose)
        return document.querySelector('canvas').toDataURL().split(',')[1]
      },[i,pose])
      await writeFile(join(frames,pose+i+'.png'),Buffer.from(png,'base64'))
    }
    const result=spawnSync('ffmpeg',['-hide_banner','-loglevel','error','-y','-framerate','25','-i',join(frames,pose+'%d.png'),
      '-filter_complex','split[a][b];[a]palettegen=reserve_transparent=1[p];[b][p]paletteuse=dither=bayer:bayer_scale=3:alpha_threshold=112',
      '-loop','0','../src/FlashStudio/Assets/'+pose+'.gif'],{stdio:'inherit'})
    if(result.status!==0) throw Error('Encoding failed')
    console.log("Rendered", pose)
  }
} finally {
  await browser.close()
  await rm(frames,{recursive:true,force:true})
}
