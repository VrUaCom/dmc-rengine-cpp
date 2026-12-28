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
 // People do not creep: the standing leg is nearly straight, the free knee folds, the heel comes first and the toes leave last.
 const bend=(f,s)=>180-Math.acos(Math.max(-1,Math.min(1,f.hip.clone().sub(f.knee).normalize().dot(f.ank.clone().sub(f.knee).normalize()))))*180/Math.PI
 const sample=(m,n=200)=>Array.from({length:n},(_,i)=>pose(rig,m,i/n,1)),range=a=>[Math.min(...a),Math.max(...a)]
 for(const [m,straight,folded,width,step] of [['walk',12,[55,72],[90,220],[520,900]],['run',30,[85,115],[50,180],[500,1500]],['sprint',28,[105,140],[40,160],[500,1700]],['march',14,[70,105],[90,220],[400,900]],['knees',22,[90,125],[90,220],[0,40]]]){
  const all=sample(m),left=all.map(p=>p.feet[0]),stand=left.filter(f=>f.contact),k=left.map(f=>bend(f))
  const least=Math.min(...stand.map(f=>bend(f))),most=Math.max(...k);assert(least<straight,m+' creeps on bent knees '+least);assert(most>folded[0]&&most<folded[1],m+' folds the knee by '+most)
  const apart=(stand.reduce((s,f)=>s+f.ank.x,0)/stand.length)*2;assert(apart>width[0]&&apart<width[1],m+' walks '+apart+' mm wide')
  const z=range(stand.map(f=>f.ank.z)),way=z[1]-z[0];assert(way>=step[0]*.6&&way<step[1],m+' goes '+way+' under the body')
  const hips=range(all.map(p=>p.root.y));assert(hips[1]-hips[0]>12&&hips[1]-hips[0]<110,m+' bobs by '+(hips[1]-hips[0]))
  const air=all.filter(p=>p.feet.every(f=>!f.contact)).length/all.length;assert(['run','sprint'].includes(m)?air>.2:m==='knees'?air>.1:air===0,m+' flies '+air)
  if(m==='walk'){const f=pose(rig,m,0,1).feet[0];assert(f.heel.y<f.ball.y-15,'heel first');const e=pose(rig,m,.58,1).feet[0];assert(e.ball.y<e.heel.y-40,'toes last')}
 }
 // Fingers close towards the palm and the palms of hanging hands look at the thighs, on both sides.
 for(const i of [0,1]){
  const m=rig.marks.sides[i],p=pose(rig,'walk',.25,1),palm=m.palm.clone().transformDirection(p.mats[5+5*i]);assert(palm.x*rig.sides[i].d<-.6,name+' palm '+palm.x)
  const tip=c=>m.chains[2][3].clone().applyMatrix4(c);const hand=36+16*i,open=tip(p.mats[hand]),closed=tip(p.mats[hand+1+3*2+2]);assert(closed.sub(open).dot(palm)>5,name+' fingers bend back')
 }
 // Nothing jumps: joints of every exercise change their speed little by little.
 for(const m of Object.keys(modes)){
  const n=400,P=Array.from({length:n+3},(_,i)=>pose(rig,m,i/n%1,1)),dt=(rate(m)?1/rate(m):1)/n
  const track=p=>[p.root,...p.feet.flatMap(f=>[f.knee,f.ank]),...rig.sides.flatMap((s,i)=>[s.W.clone().applyMatrix4(p.mats[5+5*i])])],T=P.map(track)
  for(let i=1;i<T.length;i++)T[i].forEach((v,j)=>{const speed=v.distanceTo(T[i-1][j])/dt;assert(speed<12500,m+' '+i/n+' part '+j+' moves at '+speed+' mm/s')})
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
assert.equal(crossings('jump',.64,.68).length,2)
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
