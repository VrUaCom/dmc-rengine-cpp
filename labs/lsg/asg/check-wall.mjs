// The muscle of the chest is flat under every breast, never as large as it, and does not go out through the skin.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {load} from './check-load.mjs'
const {D,defaults,model,reshape,topology,atlas,busts,BufferGeometry,Float32BufferAttribute}=await load("export * from './dna.js';export * from './surface.js';export * from './atlas.js';export {busts} from './busts.js';export {BufferGeometry,Float32BufferAttribute} from 'three'")
const v=JSON.parse(readFileSync('ada.json')).v,tri=model().tri,graph=topology(tri,v.length/3),field=atlas(v,graph)
const normal=p=>{const g=new BufferGeometry();g.setAttribute('position',new Float32BufferAttribute(p,3));g.setIndex(tri);g.computeVertexNormals();return g.attributes.normal.array}
const area=(p,f)=>{const [a,b,c]=[0,1,2].map(k=>3*tri[f+k]),u=[0,1,2].map(k=>p[b+k]-p[a+k]),w=[0,1,2].map(k=>p[c+k]-p[a+k]);return [u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]}
const make=genes=>{Object.assign(D,defaults,{sex:'ada'},genes);const bind=new Float32Array(v.length),N=normal(model().v),o=reshape(bind,N,field,new Float32Array(graph.length));return {bind,...o,muscle:bind.map((x,i)=>x-o.under[i])}}
const usual=make({}),chest=[...graph.keys()].filter(i=>usual.breast[i]>25),front=(o,p)=>Math.max(...chest.map(i=>p[3*i+2]))
assert(front(usual,usual.bind)-front(usual,usual.muscle)>45,'the breast is not muscle')
let far=0,turned=0,worst=''
for(const {genes,name} of [{name:'usual',genes:{}},...busts(1,50)]){
 const o=make(genes)
 for(const i of chest){const d=Math.hypot(...[0,1,2].map(k=>o.muscle[3*i+k]-usual.muscle[3*i+k]));if(d>far){far=d;worst=name+' '+i}}
 for(let f=0;f<tri.length;f+=3)if([0,1,2].some(k=>o.breast[tri[f+k]]>1)){const a=area(o.muscle,f),b=area(usual.muscle,f);if(a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<0)turned++}
}
console.log('muscle of the chest under 50 breasts: differs by at most',far.toFixed(1),'mm;',worst,'; turned triangles',turned,'; breast over it',(front(usual,usual.bind)-front(usual,usual.muscle)).toFixed(0),'mm')
assert(far<3&&turned===0)                              // mm; only at the edge, where a wide breast lies on more of the wall
for(const i of chest)assert(usual.under[3*i+2]>0)
// The same layer on the man is his own: nothing is taken away there.
{const o=make({sex:'male'});assert(o.breast.every(x=>x===0)&&o.under.every(Number.isFinite))}
