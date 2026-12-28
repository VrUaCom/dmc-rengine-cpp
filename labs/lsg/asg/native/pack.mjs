// node pack.mjs living.wasm   Grows the usual body once and writes living.gz: the engine, the bones, the weights and that body.
// And ../meat.js: how much muscle lies under each vertex of the skin.
import {readFileSync,writeFileSync} from 'node:fs'
import {gzipSync} from 'node:zlib'
import {start,join} from '../engine-core.js'
const here=new URL('.',import.meta.url),read=p=>readFileSync(new URL(p,here)),wasm=readFileSync(process.argv[2]),bones=read('../../body/ada.bones'),weights=read('../../body/ada.weights')
const engine=await start({wasm,bones,weights,scan:JSON.parse(read('../ada.json'))})
const usual=engine.grow(),out=gzipSync(join({wasm,bones,weights,usual}),{level:9});out[9]=255          // the same bytes on every system
writeFileSync(new URL('living.gz',here),out);console.log('living.gz',out.length,'bytes; the usual body',usual.length)
const meat=Uint8Array.from(engine.meat(),mm=>Math.min(255,Math.round(4*mm)))
writeFileSync(new URL('../meat.js',here),`// Written by native/pack.mjs. Muscle under each vertex of the skin of the usual body, in quarters of a millimetre.
const quarters=atob('${Buffer.from(meat).toString('base64')}')
export const meat=Float32Array.from(quarters,c=>c.charCodeAt(0)/4)
`);console.log('meat',meat.reduce((s,x)=>s+x/4,0)/meat.length,'mm on average,',Math.max(...meat)/4,'at most')
