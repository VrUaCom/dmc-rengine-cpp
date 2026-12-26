// The scanned skeleton on both bodies: complete, paired, jointed, inside the skin, and moving with the rig.
import {readFileSync} from 'node:fs'
import {load} from './check-load.mjs'
import assert from 'node:assert/strict'
import {dirname} from 'node:path'
import {fileURLToPath} from 'node:url'
import {BufferGeometry,Float32BufferAttribute,Vector3} from 'three'
import {atlas} from './atlas.js'
import {topology} from './surface.js'
const here=dirname(fileURLToPath(import.meta.url))
const {D,defaults,model,reshape,warp,scale,skeleton,drive,credit,modes,makeRig,pose,landmarks,genes}=await load("export * from './dna.js';export * from './bones.js';export {modes,makeRig,pose} from './motion.js';export {landmarks} from './flex.js';export * as genes from './shape.js'")
const reference=JSON.parse(readFileSync(here+'/ada.json')),tri=reference.tri
const graph=topology(tri,reference.v.length/3),field=atlas(reference.v,graph)
assert.match(credit,/BodyParts3D.*CC Attribution 4\.0/)

const at=(b,i,m)=>{const v=new Vector3().fromArray(b.pos,3*i);return m?v.applyMatrix4(m):v}
// Smallest vertex distance between two bones, optionally each under its own matrix.
function gap(a,b,ma,mb){
 const q=Array.from({length:b.pos.length/3},(_,i)=>at(b,i,mb));let best=Infinity
 for(let i=0;i<a.pos.length/3;i++){const p=at(a,i,ma);for(const r of q)best=Math.min(best,p.distanceToSquared(r))}
 return Math.sqrt(best)
}
// Neighbours that touch in life, with the largest clearance in mm accepted for these simplified meshes.
const joints=[['ilium','fem',10],['fem','tib',10],['fem','pat',14],['tib','fib',8],['tib','talus',10],['talus','calc',6],['calc','cuboi',8],['navic','cune1',8],['cune1','mt1',9],['mt1','toe11',9],['cuboi','mt5',9],
 ['sc','h',12],['cl','sc',16],['h','ul',10],['h','rad',14],['rad','scaph',12],['capit','mc2',10],['trapm','mc0',14],['mc1','f11',9],['mc2','f21',9],['mc4','f41',9],['f11','f12',7],['f12','f13',7],['ilium','sac',10]]
const spine=['sac',...Array.from({length:24},(_,i)=>'sp'+i),'occ']
let worst={}
for(const sex of ['ada','male'])for(const gene of [{},{arms:115,legs:110,width:125,depth:130,pelvis:125,thick:130},{height:145,arms:85,legs:90,width:82,depth:80,pelvis:80,thick:75},{height:210,fat:0,muscle:45}]){
 Object.assign(D,defaults,{sex},gene)
 const tag=sex+' '+JSON.stringify(gene),k=scale(),list=skeleton({sex,warp,scale:k,thick:D.thick/100}),bones=Object.fromEntries(list.map(b=>[b.id,b]))
 const count=kind=>list.filter(b=>b.kind===kind).length
 // 206 bones less 6 ossicles, with sternum, hip bones and sacrum with coccyx as single scans.
 assert.deepEqual([count('bone'),count('tooth'),Object.keys(bones).length],[199,28,list.length],tag)
 for(const b of list){
  assert(b.pos.every(Number.isFinite)&&b.nor.every(Number.isFinite)&&b.path.flat().every(Number.isFinite)&&b.r.every(r=>r>0),tag+' '+b.id)
  let volume=0;for(let f=0;f<b.tri.length;f+=3)volume+=at(b,b.tri[f]).dot(at(b,b.tri[f+1]).cross(at(b,b.tri[f+2])))
  // Loose scan shells aside, faces of large bones must point outward on both sides of the body.
  if(['fem','tib','h','ilium'].some(n=>b.id===n+'L'||b.id===n+'R'))assert(volume>0,tag+' inside out '+b.id)
  if(b.side>0){const o=bones[b.id.slice(0,-1)+'R'];for(let i=0;i<b.pos.length;i+=3)assert(Math.abs(b.pos[i]+o.pos[i])+Math.abs(b.pos[i+1]-o.pos[i+1])<.01,tag+' mirror '+b.id)}
 }
 for(const [a,b,limit] of joints){
  const d=gap(bones[a+'L']??bones[a],bones[b+'L']??bones[b])/k;worst[a+'-'+b]=Math.max(worst[a+'-'+b]??0,d)
  assert(d<limit,`${tag}: ${a}-${b} ${d.toFixed(1)} mm apart`)
 }
 for(let i=1;i<spine.length;i++)assert(gap(bones[spine[i-1]],bones[spine[i]])/k<13,tag+' spine '+spine[i])

 // Bones stay under the skin. Teeth face the open mouth, so they are left out.
 const g=new BufferGeometry();g.setAttribute('position',new Float32BufferAttribute(model().v,3));g.setIndex(tri);g.computeVertexNormals()
 const skin=new Float32Array(model().v.length);reshape(skin,g.attributes.normal.array,field,new Float32Array(skin.length/3))
 g.setAttribute('position',new Float32BufferAttribute(skin,3));g.computeVertexNormals();const n=g.attributes.normal.array
 let out=0,all=0
 for(const b of list)if(b.kind!=='tooth'&&b.seg!=='skull'&&b.side>=0)for(let i=0;i<b.pos.length;i+=9){
  let best=Infinity,j=0
  for(let h=0;h<skin.length;h+=3){const d=(skin[h]-b.pos[i])**2+(skin[h+1]-b.pos[i+1])**2+(skin[h+2]-b.pos[i+2])**2;if(d<best){best=d;j=h}}
  all++;if((b.pos[i]-skin[j])*n[j]+(b.pos[i+1]-skin[j+1])*n[j+1]+(b.pos[i+2]-skin[j+2])*n[j+2]>4*k)out++
 }
 worst['outside % '+tag]=100*out/all
 assert(out/all<(Object.keys(gene).length?.03:.01),`${tag}: ${(100*out/all).toFixed(2)}% of bone points outside the skin`)

 // Every joint keeps its clearance while the body moves: bones never come apart.
 if(gene.height)continue
 const rig=makeRig(name=>warp(model().J[name]),k,landmarks(list))
 for(const mode of Object.keys(modes))for(const phase of [0,.2,.45,.7]){
  const place=drive(rig,pose(rig,mode,phase,1).mats)
  rig.sides.forEach((s,i)=>{
   const id=n=>bones[n+(i?'R':'L')],m=n=>place(id(n))
   for(const [a,b,p] of [['ilium','fem',s.H],['fem','tib',s.K],['tib','talus',s.A],['sc','h',s.S],['h','ul',s.E]]){
    const d=p.clone().applyMatrix4(m(a)).distanceTo(p.clone().applyMatrix4(m(b)))
    assert(d<.01,`${tag} ${mode} ${phase}: ${a}-${b} apart by ${d}`)
   }
   assert(m('rad').equals(m('ul'))&&m('tib').equals(m('fib')))
   const patella=gap(id('fem'),id('pat'),m('fem'),m('pat'))/k;worst.patella=Math.max(worst.patella??0,patella)
   assert(patella<24,`${tag} ${mode} patella ${patella}`)
  })
  // Neighbouring bones of the spine, chest, fingers and toes stay together while they bend.
  const pairs=[...spine.slice(1).map((id,i)=>[spine[i],id,13]),...[0,3,6,9].map(i=>['rib'+i+'L','cost'+i+'L',12]).filter(p=>bones[p[1]]),['stern','cost3L',12]]
  for(const s of ['L','R']){for(let i=1;i<5;i++)pairs.push(['mc'+i+s,'f'+i+'1'+s,12],['f'+i+'1'+s,'f'+i+'2'+s,9],['f'+i+'2'+s,'f'+i+'3'+s,9]);pairs.push(['trapm'+s,'mc0'+s,14],['mc0'+s,'f01'+s,10],['mt1'+s,'toe11'+s,12],['mt5'+s,'toe51'+s,12])}
  if(phase===.2||phase===.45)for(const [a,b,limit] of pairs){
   const d=gap(bones[a],bones[b],place(bones[a]),place(bones[b]))/k;worst['moving '+a.replace(/[LR]$/,'')]=Math.max(worst['moving '+a.replace(/[LR]$/,'')]??0,d)
   assert(d<limit,`${tag} ${mode} ${phase}: ${a}-${b} ${d.toFixed(1)} mm apart`)
  }
 }
}
if(process.argv.includes('--report'))console.log(Object.fromEntries(Object.entries(worst).map(([k,v])=>[k,+v.toFixed(2)])))
console.log('scanned skeleton: 199 bones and 28 teeth, joints closed on 2 bodies x 4 profiles and in',Object.keys(modes).length,'exercises')
