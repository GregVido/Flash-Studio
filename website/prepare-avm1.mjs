import {execFileSync} from 'node:child_process'
import {cp, readFile, writeFile, mkdir, mkdtemp, readdir} from 'node:fs/promises'
import {createHash} from 'node:crypto'
import {tmpdir} from 'node:os'
import {join, resolve} from 'node:path'
import assert from 'node:assert/strict'

const tool = resolve(process.argv[2])
const source = resolve('../benchmarks/avm1/AvmLab.swf')
const audit = JSON.parse(await readFile('../benchmarks/avm1/results.json','utf8'))
assert.equal(createHash('sha256').update(await readFile(source)).digest('hex'),audit.swf)
const dir = await mkdtemp(join(tmpdir(),'studio-avm1-'))
const policy = "default-src 'self'; script-src 'self' blob: 'wasm-unsafe-eval'; connect-src 'self' blob: data:; style-src 'self' 'unsafe-inline'; frame-src 'none'; img-src 'self' blob: data:; media-src 'self' blob: data:; object-src 'none'; font-src 'self' blob: data:; base-uri 'none'"
await cp(source,'public/AvmLab.swf')
for (const engine of ['js','wasm']) {
  const out = join(dir,engine,'AvmLab')
  const target = join('public/legacy',engine)
  await mkdir(join(dir,engine))
  execFileSync(tool,['--owner','export-html5',source,out,'--'+engine],{stdio:'inherit'})
  const html = await readFile(join(out,'AvmLab.html'),'utf8')
  assert.equal(html.includes('data-backend="wasm"'),engine==='wasm')
  assert.ok(html.includes('<head>') && !(await readdir(out)).includes('export-html5.log'))
  await mkdir(target,{recursive:true})
  await writeFile(join(target,'AvmLab.html'),html.replace('<head>',`<head>\n  <meta http-equiv="Content-Security-Policy" content="${policy}">`))
  if (engine==='wasm') await cp(join(out,'AvmLab.wasm'),join(target,'AvmLab.wasm'))
  await cp(join(out,'__flashstudio'),join(target,'__flashstudio'),{recursive:true})
  await writeFile(join(target,'__flashstudio','network.json'),'{}\n')
  for (const file of await readdir(target,{recursive:true,withFileTypes:true})) {
    if (!file.isDirectory()) assert.ok(file.isFile() && /\.(html|js|json|wasm|bin|svg|otf|ttf)$/.test(file.name),file.name)
  }
}
