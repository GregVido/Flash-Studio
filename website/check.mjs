import {chromium} from "playwright-core"
import assert from "node:assert/strict"
import {readFileSync} from "node:fs"
import {createHash} from "node:crypto"
const audit=JSON.parse(readFileSync(new URL("./src/snapshot.json",import.meta.url)))
const swf=readFileSync(new URL("./dist/SWFNova-Lab.swf",import.meta.url))
assert.equal(createHash("sha256").update(swf).digest("hex"),audit.demoSwfSha256 ?? audit.benchmarkSwfSha256)
import {fileURLToPath} from "node:url"
import {resolve,sep,extname} from "node:path"
const avm1=JSON.parse(readFileSync(new URL("../benchmarks/avm1/results.json",import.meta.url)))
const legacySWF=readFileSync(new URL("./dist/AvmLab.swf",import.meta.url))
assert.equal(createHash("sha256").update(legacySWF).digest("hex"),avm1.swf)
assert.equal(avm1.initialMatches+Object.keys(avm1.additional).length+Object.keys(avm1.descriptors).length+Object.keys(avm1.differences).length+avm1.unresolved.length,avm1.members)
const root=new URL("./dist/index.html",import.meta.url)
const browser=await chromium.launch({channel:'msedge',headless:true,args:['--enable-unsafe-swiftshader']})
const issues=[]
try{
  for(const [locale,animation] of [['fr-FR','wave'],['en-US','loop']]){
    const page=await browser.newPage({locale,viewport:{width:1440,height:940}})
    page.setDefaultTimeout(5000)
    page.on("pageerror",err=>issues.push(err.message))
    page.on("console",msg=>{if(msg.type()==='error') issues.push(msg.text())})
    // Exercise both halves of the random draw without changing the shipped app.
    await page.addInitScript(high=>{
      const random=Math.random
      Math.random=()=>random()*.5+(high ? .5 : 0)
      const gl=WebGL2RenderingContext.prototype
      const draw=gl.drawArrays
      window.drawCount=0
      gl.drawArrays=function(...args){
        window.drawCount++
        return draw.apply(this,args)
      }
    },animation==='loop')
    await page.goto(root.href)
    const preview=page.locator('.preview'), click=name=>page.getByRole('button',{name,exact:true}).click()
    const language=async code=>{
      await page.waitForFunction(lang=>document.documentElement.lang===lang,code)
      assert.match(await page.title(), /^SWF Nova /)
      assert.equal(await page.locator('header .brand').innerText(),'SWF Nova')
      assert.equal(await page.locator('header .brand img').evaluate(image=>image.naturalWidth>0),true)
      assert.equal(await page.locator('#release h2 span').innerText(),'1.6.0')
      assert.ok((await page.locator('#release .source').getAttribute('href')).endsWith('/releases/tag/1.6.0'))
      assert.equal(await page.locator('#release h3').first().innerText(),code==='fr'?'Export FLA':'FLA export')
      assert.match(await page.locator('#release a').last().getAttribute('href'),/LICENSE$/)
      assert.equal(await page.locator('.languages [aria-pressed=true]').textContent(),code.toUpperCase())
      assert.ok((await page.locator('a.primary').innerText()).includes(code==='fr'?'Télécharger':'Download'))
      assert.ok((await page.locator('nav a').last().getAttribute('href')).endsWith(code==='fr'?'README.fr.md':'README.md'))
    }
    const french=locale.startsWith('fr')
    const tour=page.locator('#release details')
    await tour.locator('summary').click()
    const clip=tour.locator('video')
    await clip.scrollIntoViewIfNeeded()
    assert.equal(await clip.getAttribute('src'),french?'./tour-fr.mp4':'./tour-en.mp4')
    await clip.evaluate(v=>v.play())
    await page.waitForFunction(()=>document.querySelector('#release video').currentTime>.15)
    assert.equal(await clip.evaluate(v=>v.videoWidth),1300)
    assert.match(await tour.locator('h3').innerText(),french?/neuf étapes/:/nine steps/)
    await tour.locator('summary').click()
    await page.waitForFunction(()=>document.querySelector('#release video').paused)
    await page.evaluate(()=>window.scrollTo({top:0,behavior:'instant'}))
    await language(french?'fr':'en')
    await page.waitForTimeout(1200)
    assert.equal(await page.locator('.fallback,.hero button,.hero input,.hero .eyebrow,.timeline,.controls').count(),0)
    assert.equal(await preview.getAttribute('data-animation'),animation)
    const photo=()=>page.locator('canvas').screenshot()
    const first=await photo()
    await page.waitForTimeout(270)
    assert.ok(!first.equals(await photo()),'Expected animated frames')
    await preview.click()
    assert.equal(await preview.getAttribute('data-animation'),animation)
    await page.screenshot({path:french?'desktop.png':'desktop-en.png'})
    for(const [name,file,still] of [['Scripts','code','scripts'],[french?'Export HTML5':'HTML5 export','html5','backend'],[french?'Édition':'Editing','edit','timeline']]){
      await click(name)
      const player=page.locator('.demoScreen video')
      await player.scrollIntoViewIfNeeded()
      await page.waitForFunction(()=>document.querySelector('.demoScreen video')?.currentTime>0.15)
      assert.equal(await player.getAttribute('src'),'./studio-'+file+'-loop'+(french?'-fr':'')+'.mp4')
      assert.equal(await player.getAttribute('poster'),'./studio-'+still+(french?'-fr':'')+'.jpg')
      assert.deepEqual(await player.evaluate(v=>[v.videoWidth,v.videoHeight]),[1280,800])
      assert.ok(await player.evaluate(v=>Number.isFinite(v.duration) && v.duration>0))
      await click(french?'Voir la capture':'View screenshot')
      const img=page.locator('.demoScreen img')
      assert.equal(await img.getAttribute('src'),'./studio-'+still+(french?'-fr':'')+'.jpg')
      await img.evaluate(i=>i.decode())
      await click(french?'Voir la démo':'Watch demo')
    }
    const validateLab=async groups=>{
      const media=groups.media
      const mediaRow=page.locator('#lab .stat').nth(4)
      assert.equal(await mediaRow.locator("span").textContent(),french?"Vidéo et streaming":"Video & streaming")
      assert.equal((await mediaRow.locator("b").textContent()).replace(/\s/g,""),media.announced+"/"+Object.values(media).reduce((a,b)=>a+b,0))
      const group=groups.runtime
      const total=Object.values(group).reduce((a,b)=>a+b,0)
      const row=page.locator('#lab .stat').last()
      assert.equal((await row.locator("b").textContent()).replace(/\s/g,""),group.announced+"/"+total)
      assert.equal(await row.locator("span").textContent(),french?"Données et services":"Data & runtime services")
    }
    await validateLab(audit.webGroups)
    await click('Flash Player')
    await validateLab(audit.nativeGroups)
    await click(french?'English':'Français')
    const second=french?'en':'fr'
    await language(second)
    assert.equal(await page.locator('#studio [aria-pressed=true]').textContent(),french?'Editing':'Édition')
    assert.equal(await page.locator('#lab [aria-pressed=true]').textContent(),'Flash Player')
    assert.equal(await preview.getAttribute('data-animation'),animation)
    await page.reload()
    await language(second)
    if(!french){
      for(const name of ['Édition','Export HTML5','Scripts','JavaScript','Flash Player','WebAssembly'])await click(name)
      await page.waitForTimeout(700)
      await page.screenshot({path:'full.png',fullPage:true})
    }
    await page.emulateMedia({reducedMotion:'reduce'})
    await page.evaluate(()=>window.scrollTo({top:0,behavior:'instant'}))
    await page.waitForFunction(()=>matchMedia('(prefers-reduced-motion: reduce)').matches)
    await page.waitForTimeout(450)
    assert.equal(await page.locator('.demoScreen video').count(),0)
    const draws=()=>page.evaluate(()=>window.drawCount)
    const still=await draws()
    assert.ok(still>0)
    await page.waitForTimeout(350)
    assert.equal(await draws(),still,'Mascot should respect reduced motion')
    for(const width of [1024,901,810,390,320]){
      await page.setViewportSize({width,height:880})
      await page.waitForTimeout(140)
      assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth),width)
      if(width===390) {
        await page.screenshot({path:french?'mobile-en.png':'mobile.png'})
        await click(french?'Open menu':'Ouvrir le menu')
        await page.locator('nav a').first().click()
        await page.evaluate(()=>window.scrollTo(0,0))
      }
    }
    console.log(locale,animation,'OK')
    await page.close()
  }
  // Use HTTP semantics for ES modules and WASM, without a network dependency.
  const local=await browser.newPage({viewport:{width:1366,height:850},reducedMotion:'reduce'})
  const folder=fileURLToPath(new URL('./dist',import.meta.url))
  const mime={'.html':'text/html','.js':'text/javascript','.wasm':'application/wasm','.json':'application/json','.png':'image/png','.jpg':'image/jpeg','.svg':'image/svg+xml','.gif':'image/gif','.mp4':'video/mp4'}
  local.setDefaultTimeout(9000)
  local.on('pageerror',err=>issues.push(err.message))
  local.on('console',msg=>{if(msg.type()==='error')issues.push(msg.text())})
  await local.route('**/*',async route=>{
    const url=new URL(route.request().url()),file=resolve(folder,'.'+url.pathname)
    if(url.origin!=='http://localhost'||!file.startsWith(folder+sep)||!mime[extname(file)])return route.abort()
    await route.fulfill({path:file,contentType:mime[extname(file)]})
  })
  for(const [lang,width] of [['fr',1366],['en',390]]){
    await local.setViewportSize({width,height:850})
    await local.goto('http://localhost/index.html?lang='+lang+'#avm1')
    const lab=local.locator('#avm1')
    await lab.locator('img').evaluate(i=>i.decode())
    assert.equal(await lab.locator('dd').first().textContent(),String(avm1.scenarios))
    assert.equal(await lab.locator('.legacyCount strong').textContent(),(avm1.members-avm1.unresolved.length-Object.keys(avm1.differences).length)+' / '+avm1.members)
    assert.equal(await lab.locator('.legacyBar i:visible').count(),[avm1.members-avm1.unresolved.length-Object.keys(avm1.differences).length-avm1.browserServices.length,avm1.browserServices.length,avm1.unresolved.length,Object.keys(avm1.differences).length].filter(Boolean).length)
    assert.ok((await lab.locator('.legacyHint').textContent()).includes(String(avm1.browserChecks.length)))
    await lab.screenshot({path:'avm1-'+lang+'.png'})
    await lab.locator('summary').click()
    assert.equal(await lab.locator('li').count(),avm1.browserServices.length+Object.keys(avm1.descriptors).length+Object.keys(avm1.differences).length+avm1.unresolved.length)
    assert.equal(await local.evaluate(()=>document.documentElement.scrollWidth),width)
    for(const engine of ['WebAssembly','JavaScript']){
      await lab.getByRole('button',{name:(lang==='fr'?'Lancer ':'Run ')+engine}).click()
      const modal=local.locator('dialog[open]')
      assert.equal(await modal.locator('.liveTools span').textContent(),engine)
      const frame=modal.frameLocator('iframe'),art=frame.locator('#art')
      await art.getByText('Functional tests',{exact:true}).first().waitFor({state:'attached'})
      assert.ok((await art.textContent()).includes(avm1.scenarios+' / '+avm1.scenarios))
      await frame.locator('#stage').press('3')
      await art.getByText('Action records',{exact:true}).first().waitFor({state:'attached'})
      await modal.locator('.liveTools button').last().click()
      await modal.waitFor({state:'detached'})
    }
  }
  await local.close()
  assert.deepEqual(issues,[])
  console.log('Site OK',fileURLToPath(root))
}finally{await browser.close()}
