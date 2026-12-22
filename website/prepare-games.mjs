import {cp,readFile,writeFile,mkdir} from 'node:fs/promises'
import {join,resolve} from 'node:path'

const policy=(await readFile('public/demo/FlashStudio-Lab.html','utf8')).match(/<meta http-equiv="Content-Security-Policy"[^>]+>/)[0]
for(const id of ['OrbitHop','Prism']){
  const from=resolve(process.argv[2]||'../readme/demos-2',id), dest=resolve('public',id)
  const html=await readFile(join(from,id+'.html'),'utf8')
  if(!html.includes('data-backend="wasm"'))throw Error(id+' not exported with --wasm')
  await mkdir(dest,{recursive:true})
  await writeFile(join(dest,id+'.html'),html.replace('<head>', '<head>\n  <link rel="icon" href="../FlashStudio.png">\n  '+policy))
  await cp(join(from,id+'.wasm'),join(dest,id+'.wasm'))
  await cp('../examples/web/'+id+'.swf',join(dest,id+'.swf'))
  await cp(join(from,'__flashstudio'),join(dest,'__flashstudio'),{recursive:true,filter:f=>!f.endsWith("network.json")})
  await writeFile(join(dest,'__flashstudio','network.json'),'{}\n')
}
