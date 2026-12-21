import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {modes,rate,spring,ripple,crossings,coefficients,prepare,pose,makeRig,transmission} from './motion.js'
import {topology,response} from './surface.js'
import {atlas} from './atlas.js'
const read=n=>JSON.parse(readFileSync(n+'.json'))
for(const name of ['ada','male']){
 const {v,J,tri}=read(name),canonical=read('ada').v,graph=topology(tri,v.length/3)
 const rig=makeRig(n=>J[n],1),z=new Float32Array(graph.length)
 const r=prepare(rig,canonical,v,new Float32Array(v.length),graph,z,atlas(canonical,graph),z,1)
 for(let m of Object.keys(modes)){
  for(let tempo of [.45,1,1.6])for(let i=0;i<=100;i++){
   const p=pose(rig,m,i/100,tempo)
   assert(p.mats.every(t=>t.elements.every(Number.isFinite)))
   for(let [k,f] of p.feet.entries()){
    let s=rig.sides[k]
    assert(Math.abs(f.knee.distanceTo(f.hip)-s.th)<.01)
    assert(Math.abs(f.knee.distanceTo(f.ank)-s.shin)<.01)
    if(f.contact&&rate(m)===modes[m][1]/120&&rate(m))assert(Math.abs(f.ank.y-s.A.y)<.01,m+' '+tempo+' '+i+' '+(f.ank.y-s.A.y))
   }
  }
  r.animate(m,.45,.5,.05,1,0,1)
  assert(r.out.every(Number.isFinite))
 }
 assert(pose(rig,'chair',0,1).root.y===pose(rig,'sit',.5,1).root.y)
 assert(r.feet[0].dist[r.heels[1]]>1600)
 console.log(name,Object.keys(modes).length,'modes x 3 speeds x 101 poses; heel path',r.feet[0].dist[r.heels[1]])
}
for(const m of ['walk','run','sprint']){
 const hits=crossings(m,0,rate(m)*60)
 assert.equal(hits.length,modes[m][1])
 assert(hits.every((e,i)=>e.leg===(i+1)%2))
}
assert.equal(crossings('jump',.7,.74).length,2)
assert.equal(ripple(500,.4,10,.5,0),0)
const residual=q=>{const s={x:0,v:100};let sum=0;for(let i=0;i<120;i++)sum+=spring(s,1/120,0,q)**2;return sum}
assert(residual(1)<residual(0))
const b={dist:[0,200,400],prev:[-1,0,1]}
function sample(f,m,q){
 const c=coefficients(f,m,q),bulk=b.dist.map(()=>c.bulk),path=transmission(b,bulk)
 assert(path[0]>path[1]&&path[1]>path[2])
 return Math.abs(response(b.dist,.45,1000,0,.2,1,1,10,false,{path,bulk,which:[0,0,0],active:[q],gain:c.gain}).at(1))
}
assert(sample(2,5,0)<sample(15,5,0)&&sample(15,5,0)<sample(15,35,0))
assert(sample(15,35,1)<sample(15,35,0))
console.log('Ball at 200mm, t=.45s, thin vs thick vs tense',sample(2,5,0),sample(15,35,0),sample(15,35,1))
console.log('Spring squared displacement ratio',residual(1)/residual(0))
