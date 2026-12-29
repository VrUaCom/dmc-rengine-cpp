// node pack.mjs living.wasm   Grows the usual woman and the usual man once and writes living.gz: the engine, the bones, the
// weights, the mould of the man and both bodies. And ../meat.js: how much muscle lies under each vertex of the skin.
import {readFileSync,writeFileSync} from 'node:fs'
import {gzipSync} from 'node:zlib'
import {Worker,isMainThread,parentPort,workerData} from 'node:worker_threads'
import {fileURLToPath} from 'node:url'
import {start,join} from '../engine-core.js'
const here=new URL('.',import.meta.url),read=p=>readFileSync(new URL(p,here)),bones=read('../../body/ada.bones'),weights=read('../../body/ada.weights'),mould=read('../../body/male.mould')
const own=isMainThread?{file:process.argv[2]}:workerData,wasm=readFileSync(own.file)
if(!isMainThread){
 const engine=await start({wasm,bones,weights,mould,scan:JSON.parse(read('../ada.json')),other:own.man?JSON.parse(read('../male.json')).v:null})
 const body=engine.grow();parentPort.postMessage({body,meat:Uint8Array.from(engine.meat(),mm=>Math.min(255,Math.round(4*mm)))})
}else{
 const [ada,male]=await Promise.all([false,true].map(man=>new Promise((yes,no)=>new Worker(fileURLToPath(import.meta.url),{workerData:{file:own.file,man}}).on('message',yes).on('error',no))))
 const out=gzipSync(join({wasm,bones,weights,usual:ada.body,mould,man:male.body}),{level:9});out[9]=255          // the same bytes on every system
 writeFileSync(new URL('living.gz',here),out);console.log('living.gz',out.length,'bytes; the usual bodies',ada.body.length,male.body.length)
 const code=x=>`of('${Buffer.from(x.meat).toString('base64')}')`
 writeFileSync(new URL('../meat.js',here),`// Written by native/pack.mjs. Muscle under each vertex of the skin of the usual bodies, in quarters of a millimetre.
const of=quarters=>Float32Array.from(atob(quarters),c=>c.charCodeAt(0)/4)
export const meat={ada:${code(ada)},male:${code(male)}}
`)
 for(const [who,{meat}] of Object.entries({ada,male}))console.log(who,'meat',meat.reduce((s,x)=>s+x/4,0)/meat.length,'mm on average,',Math.max(...meat)/4,'at most')
}
