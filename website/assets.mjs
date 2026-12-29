import {cpSync, existsSync, mkdtempSync, readdirSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {join} from 'node:path'
import {tmpdir} from 'node:os'

// Only this project's own benchmark and demo movies are passed to FlashTool.
const names = ['SWFNova-Lab', 'OrbitHop', 'Prism']
const movie = name => name === names[0] ? '../benchmarks/avm2/SWFNova-Lab.swf' : '../examples/web/'+name+'.swf'
cpSync(movie(names[0]), 'public/SWFNova-Lab.swf')
for (const file of readdirSync('../docs/media').filter(f => /-loop(-fr)?\.gif$/.test(f))) {
  cpSync('../docs/media/'+file, 'public/'+file)
}
const tool=process.env.FLASHTOOL || '../artifacts/bin/x64/Release/FlashTool/FlashTool.exe'
if (!existsSync(tool)) throw Error('Build FlashTool first or set FLASHTOOL to its executable path.')
execFileSync(process.execPath,['prepare-avm1.mjs',tool],{stdio:'inherit'})
// Rebuild the current movies, including the current artwork and runtime.
const out=mkdtempSync(join(tmpdir(),'nova-demos-'))
for(const name of names) execFileSync(tool,['--owner','export-html5',movie(name),join(out,name),'--wasm'],{stdio:'inherit'})
execFileSync(process.execPath,['prepare-demo.mjs',join(out,names[0])])
execFileSync(process.execPath,['prepare-games.mjs',out])