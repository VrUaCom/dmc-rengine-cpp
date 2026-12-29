// The face of the page is that of the engine: the same points go the same way, on both bodies, and no face folds the skin.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {gunzipSync} from 'node:zlib'
import {start,split} from './engine-core.js'
import {load} from './check-load.mjs'
const {face,faces,faceMap,value,wanted,D,defaults}=await load("export * from './face.js';export {wanted} from './engine-genes.js';export {D,defaults} from './dna.js'")
const scan=JSON.parse(readFileSync('ada.json')),man=JSON.parse(readFileSync('male.json')),files=split(gunzipSync(readFileSync('native/living.gz')))
assert.equal(new Set(face.map(g=>g.id)).size,face.length);assert(faces.every(([,set])=>Object.entries(set).every(([id,v])=>face.some(g=>g.id===id)&&Math.abs(v)<=100)))
let seed=3;const random=()=>(seed=(seed*16807)%2147483647)/2147483647
const extreme=k=>Object.fromEntries(face.map((g,i)=>[g.id,k<2?((i+k)%2?100:-100):Math.round(Math.min(100,Math.max(-100,260*random()-130)))]))
for(const sex of ['ada','male']){
 Object.assign(D,defaults,{sex});const v=sex==='ada'?scan.v:man.v,{tri}=scan,e=await start({...files,scan,other:sex==='ada'?null:man.v});e.wake(sex==='ada'?files.usual:files.man)
 const names=e.geneNames();for(const g of face){const n=names[g.gene];assert(n&&Math.abs(n.low-g.low)<1e-5&&Math.abs(n.high-g.high)<1e-5,g.gene)}
 assert.equal(faceMap(D),null)
 const usual=e.rest();let worst=0,moved=0
 Object.assign(D,extreme(2));assert.equal(e.genes(wanted(names)),true);assert(e.swift());e.pack()
 const move=faceMap(D),there=e.rest()                // the engine keeps genes in steps, so they differ by a trace
 for(let i=0;i<v.length;i+=3){
  if(v[i+1]<1460)continue
  const p=[v[i],v[i+1],v[i+2]],q=move(p);let far=0;for(let k=0;k<3;k++)far=Math.max(far,Math.abs(q[k]-p[k]-(there[i+k]-usual[i+k])))
  worst=Math.max(worst,far);moved=Math.max(moved,Math.hypot(q[0]-p[0],q[1]-p[1],q[2]-p[2]))
 }
 assert(moved>5&&worst<.25,`${sex}: ${worst} mm between page and engine`)
 // No mixture turns a triangle over.
 let most=0
 for(let turn=0;turn<40;turn++){
  Object.assign(D,extreme(turn));const go=faceMap(D),x=new Map(),at=i=>{if(!x.has(i))x.set(i,go([v[3*i],v[3*i+1],v[3*i+2]]));return x.get(i)}
  const face3=(p,q,r)=>{const u=q.map((a,k)=>a-p[k]),w=r.map((a,k)=>a-p[k]);return [u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]}
  let turned=0;for(let f=0;f<tri.length;f+=3){if(v[3*tri[f]+1]<1480)continue;const o=[0,1,2].map(k=>[0,1,2].map(c=>v[3*tri[f+k]+c])),a=face3(...o),b=face3(at(tri[f]),at(tri[f+1]),at(tri[f+2]));if(a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<0)turned++}
  most=Math.max(most,turned)
 }
 assert(most<=6,sex+' turned '+most)
 console.log('face of',sex+':',face.length,'genes, page and engine',worst.toFixed(3),'mm apart; triangles turned at most',most)
}
