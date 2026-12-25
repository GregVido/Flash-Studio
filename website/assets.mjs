import {cpSync, existsSync, mkdtempSync, readdirSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {join} from 'node:path'
import {tmpdir} from 'node:os'

// Only this project's own benchmark and demo movies are passed to FlashTool.
const legacy = '../artifacts/site internet/public'
const names = ['FlashStudio-Lab', 'OrbitHop', 'Prism']
const movie = name => name === names[0] ? '../benchmarks/avm2/FlashStudio-Lab.swf' : '../examples/web/'+name+'.swf'
cpSync(movie(names[0]), 'public/FlashStudio-Lab.swf')
for (const file of readdirSync('../docs/media').filter(f => /-loop(-fr)?\.gif$/.test(f))) {
  cpSync('../docs/media/'+file, 'public/'+file)
  const video=file.replace('.gif','.mp4')
  if(existsSync(join(legacy,video))) cpSync(join(legacy,video),join('public',video))
}
const tool=process.env.FLASHTOOL || '../artifacts/bin/x64/Release/FlashTool/FlashTool.exe'
if (!existsSync(tool)) throw Error('Build FlashTool first or set FLASHTOOL to its executable path.')
execFileSync(process.execPath,['prepare-avm1.mjs',tool],{stdio:'inherit'})
const demos = ['demo', 'OrbitHop', 'Prism']
if (!process.env.FLASHTOOL && demos.every(d => existsSync(join(legacy,d)))) {
  for (const dir of demos) cpSync(join(legacy,dir),join('public',dir),{recursive:true})
} else {
  const out=mkdtempSync(join(tmpdir(),'studio-demos-'))
  for(const name of names) execFileSync(tool,['--owner','export-html5',movie(name),join(out,name),'--wasm'],{stdio:'inherit'})
  execFileSync(process.execPath,['prepare-demo.mjs',join(out,names[0])])
  execFileSync(process.execPath,['prepare-games.mjs',out])
}
