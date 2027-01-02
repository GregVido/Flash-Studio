import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import {join,resolve} from 'node:path';
import {tmpdir} from 'node:os';
import {mkdtempSync,readFileSync,writeFileSync,mkdirSync,existsSync,rmSync} from 'node:fs';

const tool=resolve(process.argv[2]??'artifacts/bin/x64/Release/FlashTool/FlashTool.exe');
const temp=mkdtempSync(join(tmpdir(),'nova-adapters-'));
const input=join(temp,'movies');
const u16=n=>[n&255,n>>8];
const action=(op,data)=>[op,...u16(data.length),...data];
const push=data=>action(0x96,data);
const text=name=>[...Buffer.from(name),0];
function movie(actions) {
  const script=[...actions,0];
  const body=[0x08,0,0,24,1,0,...u16(12*64+script.length),...script,64,0,0,0];
  return Buffer.from([70,87,83,8,...u16(body.length+8),0,0,...body]);
}
function exportMovie(source,name,backend='--wasm',workspace=false) {
  const output=join(temp,name);
  const command=workspace?'export-html5-workspace':'export-html5';
  const run=spawnSync(tool,['--owner',command,source,output,backend],{encoding:'utf8'});
  assert.equal(run.status,0,run.error?.message??run.stderr+run.stdout);
  const read=file=>readFileSync(join(output,file),'utf8');
  return {output,stdout:run.stdout,guide:read('LISEZ-MOI.txt'),
    log:existsSync(join(output,'export-html5.log'))?read('export-html5.log'):''};
}
try {
  mkdirSync(input);
  const socket=join(input,'network.swf'),plain=join(input,'plain.swf');
  const construct=[...push([7,0,0,0,0,8,0]),0x40,0x17];
  const bytes=movie([...action(0x88,[1,0,...text('XMLSocket')]),...construct,...construct]);
  writeFileSync(socket,bytes);
  writeFileSync(join(input,'copy.swf'),bytes);
  writeFileSync(plain,movie([...push([0,...text('XMLSocket')]),0x26]));
  const result=exportMovie(socket,'wasm');
  for (const text of [result.guide,result.log,result.stdout])
    assert.equal(text.match(/XMLSocket → WebSocket/g)?.length,1,text);
  assert.ok(WebAssembly.validate(readFileSync(join(result.output,'network.wasm'))));
  assert.equal(exportMovie(plain,'literal').log,'');
  assert.equal(exportMovie(socket,'js','--js').log,'');
  const batch=exportMovie(input,'batch','--wasm',true);
  assert.equal(batch.log.match(/XMLSocket → WebSocket/g)?.length,2);
  assert.match(batch.log,/copy\.html/);
  assert.match(batch.log,/network\.html/);
  assert.doesNotMatch(batch.log,/plain\.html/);
  const lab=exportMovie(resolve('benchmarks/avm2/SWFNova-Lab.swf'),'lab');
  assert.match(lab.log,/Socket.*WebSocket/);
  assert.match(lab.log,/SharedObject/);
  assert.match(lab.log,/network\.json/);
  console.log('WASM adapters: AVM1 constants, literal exclusion, AVM2 bindings, duplicate movies, CLI and JavaScript passed.');
} finally {
  rmSync(temp,{recursive:true,force:true});
}
