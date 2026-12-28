// Builds both bodies at the corners of the DNA sliders and checks the resulting skin.
import {readFileSync} from 'node:fs'
import {build} from 'esbuild'
import assert from 'node:assert/strict'
import {dirname} from 'node:path'
import {fileURLToPath} from 'node:url'
import {BufferGeometry,Float32BufferAttribute} from 'three'
import {atlas,muscleGroups} from './atlas.js'
import {topology} from './surface.js'
const here=dirname(fileURLToPath(import.meta.url))
const {outputFiles:[code]}=await build({stdin:{contents:"export * from './dna.js'",resolveDir:here},bundle:true,format:'esm',write:false})
globalThis.localStorage={}
const {D,defaults,model,reshape}=await import('data:text/javascript;base64,'+Buffer.from(code.contents).toString('base64'))
const reference=JSON.parse(readFileSync(here+'/ada.json')),tri=reference.tri
const every=v=>Object.fromEntries(muscleGroups.map(([id])=>['m_'+id,v]))
const field=atlas(reference.v,topology(tri,reference.v.length/3))
function area(p,f){
 const [a,b,c]=[3*tri[f],3*tri[f+1],3*tri[f+2]],u=[0,1,2].map(k=>p[b+k]-p[a+k]),w=[0,1,2].map(k=>p[c+k]-p[a+k])
 return [u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]
}
for(const sex of ['ada','male'])for(const gene of [{},{fat:100},{fat:0,muscle:185,tone:100},{fat:100,muscle:185,tone:100},{fat:0,muscle:45},{arms:115,legs:110,width:125,depth:130,pelvis:125},{height:210},{height:145},{...every(180),muscle:185,fat:0},{...every(50),muscle:45},{m_quadriceps:180,m_calf:50}]){
 Object.assign(D,defaults,{sex},gene)
 const src=model().v,g=new BufferGeometry()
 g.setAttribute('position',new Float32BufferAttribute(src,3));g.setIndex(tri);g.computeVertexNormals()
 const skin=new Float32Array(src.length);reshape(skin,g.attributes.normal.array,field,new Float32Array(src.length/3))
 let turned=0,low=Infinity,high=-Infinity
 for(let f=0;f<tri.length;f+=3){const a=area(src,f),b=area(skin,f);if(a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<0)turned++}
 for(let i=1;i<skin.length;i+=3){low=Math.min(low,skin[i]);high=Math.max(high,skin[i])}
 assert.equal(turned,0,sex+' '+JSON.stringify(gene)+' folds')
 assert(Math.abs(high-low-10*D.height)<1.5,sex+' height '+(high-low))
}
// One group at a time: its own place grows and shrinks, the rest of the body stays.
function skinOf(genes){
 Object.assign(D,defaults,{sex:'ada'},genes);const src=model().v,g=new BufferGeometry();g.setAttribute('position',new Float32BufferAttribute(src,3));g.setIndex(tri);g.computeVertexNormals()
 const skin=new Float32Array(src.length);reshape(skin,g.attributes.normal.array,field,new Float32Array(src.length/3));return skin
}
const usual=skinOf({}),sizes=[]
muscleGroups.forEach(([id],g)=>{
 const big=skinOf({['m_'+id]:180}),small=skinOf({['m_'+id]:50}),share=field.shares[g],top=share.indexOf(Math.max(...share)),k=3*top
 const way=(skin,i)=>Math.hypot(skin[i]-usual[i],skin[i+1]-usual[i+1],skin[i+2]-usual[i+2])
 assert(share[top]>.4&&way(big,k)>3&&way(small,k)>2,id+' hardly changes '+share[top]+' '+way(big,k))
 share.forEach((s,i)=>{if(s<.01)assert(way(big,3*i)<1.5,id+' moves skin of others by '+way(big,3*i))})
 sizes.push(id+' '+way(big,k).toFixed(0))
})
Object.assign(D,defaults)
console.log('2 bodies x 11 DNA corners: no turned triangles, exact height; mm at 180%:',sizes.join(', '))
