import {cp,readFile,writeFile,mkdir,readdir} from 'node:fs/promises'
import {join,resolve} from 'node:path'
import {createHash} from 'node:crypto'
import assert from 'node:assert/strict'
const from=resolve(process.argv[2])
const dest=resolve('public/demo')
const audit=JSON.parse(await readFile('./src/snapshot.json','utf8'))
assert.equal(createHash("sha256").update(await readFile('./public/SWFNova-Lab.swf')).digest('hex'),audit.demoSwfSha256 ?? audit.benchmarkSwfSha256)
const page='SWFNova-Lab.html'
const html=await readFile(join(from,page),'utf8')
assert.ok(html.includes('data-backend="wasm"'))
const wasm='SWFNova-Lab.wasm'
await mkdir(dest,{recursive:true})
const policy="default-src 'self'; script-src 'self' blob: 'wasm-unsafe-eval'; connect-src 'self' blob: data:; style-src 'self' 'unsafe-inline'; frame-src 'none'; img-src 'self' blob: data:; media-src 'self' blob: data:; object-src 'none'; font-src 'self' blob: data:; base-uri 'none'"
await writeFile(join(dest,page),html.replace('<head>',`<head>\n  <meta http-equiv="Content-Security-Policy" content="${policy}">`))
await cp(join(from,wasm),join(dest,wasm))
await cp(join(from,'__flashstudio'),join(dest,'__flashstudio'),{recursive:true,filter:path=>!path.endsWith("network.json")})
await writeFile(join(dest,"__flashstudio","network.json"),"{}\n")
for(const file of await readdir(dest,{recursive:true,withFileTypes:true})){
  if(!file.isDirectory())assert.ok(file.isFile()&&/\.(html|js|json|wasm|bin|svg|otf|ttf)$/.test(file.name),file.name)
}
