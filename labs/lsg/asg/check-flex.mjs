// Bending of the spine, hands and feet, on the skin as well as on the bones.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {load} from './check-load.mjs'
import {topology} from './surface.js'
import {atlas} from './atlas.js'
const {pose,makeRig,prepare,modes,skeleton,landmarks,CHEST,HEAD,HAND,TOES,SPINE,finger,hand}=await load("export * from './motion.js';export * from './bones.js';export * from './flex.js'")
const reference=JSON.parse(readFileSync('ada.json'))
for(const sex of ['ada','male']){
 const {v,J,tri}=JSON.parse(readFileSync(sex+'.json')),graph=topology(tri,v.length/3)
 const marks=landmarks(skeleton({sex,warp:p=>p,scale:1,thick:1})),rig=makeRig(n=>J[n],1,marks),z=new Float32Array(graph.length)
 const r=prepare(rig,reference.v,v,new Float32Array(v.length),graph,z,atlas(reference.v,graph),z,1)
 const nod=m=>Math.atan2(m.elements[6],m.elements[5]),angle=(a,b)=>nod(b.clone().multiply(a.clone().invert()))
 // Forward bend: hips and spine share it, every lumbar joint bends a little, the chest stays stiff.
 const bend=pose(rig,'bend',.5,1).mats,lumbar=[0,1,2,3,4].map(i=>angle(i?bend[SPINE+i-1]:bend[0],bend[SPINE+i]))
 assert(lumbar.every(a=>a>.03&&a<.2),sex+' lumbar '+lumbar);assert(nod(bend[0])>.5&&nod(bend[CHEST])-nod(bend[0])>.35)
 assert(angle(bend[SPINE+7],bend[SPINE+16])<.05,sex+' chest bends')
 for(const m of ['walk','run','sprint','squat','sit'])for(let i=0;i<10;i++)assert(Math.abs(nod(pose(rig,m,i/10,1).mats[HEAD]))<.3,sex+' '+m+' looks away')
 // Running: the chest turns against the pelvis.
 const turn=m=>Math.atan2(m.elements[8],m.elements[10]),run=pose(rig,'walk',0,1).mats;assert(turn(run[0])*turn(run[CHEST])<0)
 for(const s of [0,1]){
  const h=marks.sides[s],fist=pose(rig,'box',0,1).mats,open=pose(rig,'arms',0,1).mats
  const reach=(m,i)=>h.chains[i][3].clone().applyMatrix4(m[finger(s,i,2)]).distanceTo(h.roots[2].clone().applyMatrix4(m[hand(s)]))
  for(let i=1;i<5;i++){
   assert(reach(fist,i)<.62*reach(open,i),sex+' finger '+i+' stays open '+reach(fist,i)+' '+reach(open,i))
   // Fingertips close on the palm side, not on the back of the hand.
   const tip=h.chains[i][3].clone().applyMatrix4(fist[finger(s,i,2)]).applyMatrix4(fist[hand(s)].clone().invert());assert(tip.sub(h.chains[i][0]).dot(h.palm)>5,sex+' palm side '+i)
  }
  assert(reach(fist,0)<reach(open,0))
  // Tiptoe: the heel rises and the toes stay level on the floor.
  const p=pose(rig,'bounce',.5,1);assert(p.feet[s].heel.y>h.heel.y+45);assert(Math.abs(nod(p.mats[TOES+s]))<.05)
 }
 // Skin: weights add up, fingers and toes have their own skin, and edges do not tear.
 r.animate('box',.25,.250001,1/60,1,0,1);let folded=0;const seen=new Set()
 for(let j=0;j<graph.length;j++){let sum=0;for(let i=4*j;i<4*j+4;i++){sum+=r.weight[i];if(r.weight[i]>.5)seen.add(r.index[i])}assert(Math.abs(sum-1)<1e-5)}
 for(let i=HAND;i<TOES+2;i++)assert(seen.has(i),sex+' no skin on matrix '+i)
 let peak=0,where=''
 for(const m of Object.keys(modes))for(const phase of [.1,.3,.5,.8]){
  r.animate(m,phase,phase+1e-6,1/60,1,0,1)
  for(let a=0;a<graph.length;a++)for(const b of graph[a])if(a<b){
   const L=Math.hypot(v[3*a]-v[3*b],v[3*a+1]-v[3*b+1],v[3*a+2]-v[3*b+2]);if(L<2)continue
   const q=Math.hypot(r.out[3*a]-r.out[3*b],r.out[3*a+1]-r.out[3*b+1],r.out[3*a+2]-r.out[3*b+2])/L
   if(q>peak){peak=q;where=m+' '+phase+' at '+v.slice(3*a,3*a+3).map(Math.round)}
  }
 }
 assert(peak<5.5,sex+' skin stretch '+peak+' '+where)
 console.log(sex,'spine, fingers and toes bend; largest skin stretch',peak.toFixed(2),where)
}
