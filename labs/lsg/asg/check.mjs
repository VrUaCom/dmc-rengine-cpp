import {readFileSync} from 'node:fs'
import {atlas,groups} from './atlas.js'
import {topology,travel,pathTo,lengths,lod,response} from './surface.js'
import assert from 'node:assert/strict'
const reference=JSON.parse(readFileSync('ada.json'))
for(let name of ['ada','male']){
 let {v,tri}=JSON.parse(readFileSync(name+'.json')),graph=topology(tri,v.length/3)
 assert.deepEqual(tri,reference.tri);assert.equal(v.length,reference.v.length)
 let a=atlas(reference.v,graph);assert(a.per.every(x=>x.length));console.log(name,groups.length,a.per.filter(x=>x.length).length,groups.filter((x,i)=>!a.per[i].length).map(x=>x.name))
 let near=(x,y,z)=>{let b=Infinity,j;for(let i=0;i<graph.length;i++){let d=Math.hypot(v[3*i]-x,v[3*i+1]-y,v[3*i+2]-z);if(d<b){b=d;j=i}}return j}
 for(let y of [320,510,650]){
 let i=near(140,y,0),j=near(-140,y,0),{dist,prev}=travel(graph,v,[[i,0]]),path=pathTo(prev,j),apex=Math.max(...path.map(k=>v[3*k+1]))
 console.log(y,'straight',lengths(v,i,j).toFixed(0),'surface',dist[j].toFixed(0),'maxY',apex,'steps',path.length)
 assert(path[0]===i&&apex>770&&dist[j]>lengths(v,i,j)*1.3)
 for(let level of [0,1,2]){
 let w=response(dist,dist[j]/630-.001,630,level,.35,1,1,21,false)
 assert.equal(w.at(j),0)
 let late=response(dist,dist[j]/630+.085,630,level,.35,1,1,21,false)
 assert(Math.abs(late.at(j))>0)
 for(let k=0;k<dist.length;k++)assert(Number.isFinite(late.at(k)))
 if(y===320)console.log(level,late.count())
 }
 }
}
const disconnected=topology([0,1,2,3,4,5],6)
let {dist}=travel(disconnected,[0,0,0,1,0,0,0,1,0,0,0,0,1,0,0,0,1,0],[[0,0]])
assert(dist[3]===Infinity)
for(let level of [0,1,2])assert.equal(response(dist,4,780,level,.9,1,1,22,true).at(3),0)
assert.deepEqual([.2,.7,1.3].map(lod),[2,1,0])
const peak=f=>Math.max(...Array.from({length:200},(_,i)=>Math.abs(response([0],i*.002,630,0,f,1,1,20,false).at(0))))
assert(peak(.1)<peak(.8))
console.log('disconnected mesh, LOD selector, amplitude tests OK')
