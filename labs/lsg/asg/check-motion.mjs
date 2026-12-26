import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {load} from './check-load.mjs'
import {topology,response} from './surface.js'
import {atlas} from './atlas.js'
const {modes,rate,spring,ripple,crossings,coefficients,prepare,pose,makeRig,transmission,skeleton,landmarks}=await load("export * from './motion.js';export * from './bones.js';export {landmarks} from './flex.js'")
const read=n=>JSON.parse(readFileSync(n+'.json'))
for(const name of ['ada','male']){
 const {v,J,tri}=read(name),canonical=read('ada').v,graph=topology(tri,v.length/3)
 const rig=makeRig(n=>J[n],1,landmarks(skeleton({sex:name,warp:p=>p,scale:1,thick:1}))),z=new Float32Array(graph.length)
 const r=prepare(rig,canonical,v,new Float32Array(v.length),graph,z,atlas(canonical,graph),z,1)
 for(let m of Object.keys(modes)){
  for(let tempo of [.45,1,1.6])for(let i=0;i<=100;i++){
   const p=pose(rig,m,i/100,tempo)
   assert(p.mats.every(t=>t.elements.every(Number.isFinite)))
   for(let [k,f] of p.feet.entries()){
    let s=rig.sides[k]
    assert(Math.abs(f.knee.distanceTo(f.hip)-s.th)<.01)
    assert(Math.abs(f.knee.distanceTo(f.ank)-s.shin)<.01)
    // A foot in contact stands on its heel or on the ball, and neither goes through the floor.
    const marks=rig.marks.sides[k],lift=Math.min(f.ball.y-marks.ball.y,f.heel.y-marks.heel.y)
    if(f.contact&&rate(m)===modes[m][1]/120&&rate(m))assert(Math.abs(lift)<.01,m+' '+tempo+' '+i+' '+lift)
    assert(lift>-12,m+' foot under the floor '+lift)
   }
  }
  r.animate(m,.45,.5,.05,1,0,1)
  assert(r.out.every(Number.isFinite))
 }
 // +Z is anterior: every leaning exercise must carry the shoulders in front of the hips.
 for(const [m,phase,least] of [['bend',.5,300],['squat',.5,200],['sprint',0,100],['run',0,60],['walk',0,20],['sit',.35,30],['box',0,40]]){
  const {mats,chest}=pose(rig,m,phase,1),mid=(a,k)=>rig.sides.map(s=>s[k].clone().applyMatrix4(a)).reduce((a,b)=>a.add(b)).multiplyScalar(.5)
  const rise=mid(chest,'S').z-mid(mats[0],'H').z-(rig.sides[0].S.z-rig.sides[0].H.z)
  assert(rise>least,m+' leans '+rise)
 }
 // Thighs stay in the hip sockets, and a foot in contact stays where it was planted.
 for(const m of Object.keys(modes)){
  let last
  for(let i=0;i<=200;i++){
   const p=pose(rig,m,i/200,1)
   for(const [k,f] of p.feet.entries()){
    assert(rig.sides[k].H.clone().applyMatrix4(p.mats[0]).distanceTo(f.hip)<.01,m+' hip')
    if(rate(m)!==modes[m][1]/120&&f.contact&&last?.[k].contact)assert(f.ball.distanceTo(last[k].ball)<1,m+' foot slides')
   }
   last=p.feet
  }
 }
 // Legs moving apart must not tear the skin between them.
 {
  const worst=[]
  for(const m of ['walk','run','sprint','knees','lunge'])for(let i=0;i<10;i++){
   r.animate(m,i/10,i/10+1e-6,1/60,1,0,1)
   for(let a=0;a<graph.length;a++)if(canonical[3*a+1]>600&&canonical[3*a+1]<960&&Math.abs(canonical[3*a])<120)for(const b of graph[a]){
    const L=Math.hypot(v[3*a]-v[3*b],v[3*a+1]-v[3*b+1],v[3*a+2]-v[3*b+2])
    if(L>2)worst.push(Math.hypot(r.out[3*a]-r.out[3*b],r.out[3*a+1]-r.out[3*b+1],r.out[3*a+2]-r.out[3*b+2])/L)
   }
  }
  const peak=worst.reduce((a,b)=>Math.max(a,b));assert(peak<3,'crotch stretch '+peak)
  console.log(name,'peak crotch stretch',peak.toFixed(2))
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
