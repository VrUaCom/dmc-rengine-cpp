// Bone genes: sizes of groups and of single bones, on the skeleton, the joints and the skin.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {load} from './check-load.mjs'
import {topology} from './surface.js'
const {skeleton,shape,cling,follow,B,groups,groupOf,gene,limits,set,reset,restore,plain}=await load("export * from './bones.js';export * from './shape.js'")
const graph=topology(JSON.parse(readFileSync('ada.json')).tri,JSON.parse(readFileSync('ada.json')).v.length/3)
const dist=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]),report=process.argv.includes('--report')
const gap=(a,b)=>{let m=Infinity;for(let i=0;i<a.pos.length;i+=3)for(let j=0;j<b.pos.length;j+=3)m=Math.min(m,(a.pos[i]-b.pos[j])**2+(a.pos[i+1]-b.pos[j+1])**2+(a.pos[i+2]-b.pos[j+2])**2);return Math.sqrt(m)}
const joints=[['ilium','fem'],['fem','tib'],['fem','pat'],['tib','talus'],['talus','calc'],['cune1','mt1'],['mt1','toe11'],['sc','h'],['cl','sc'],['h','ul'],['h','rad'],['rad','scaph'],['capit','mc2'],['mc2','f21'],['f21','f22'],['f22','f23'],['ilium','sac'],['sp23','occ'],['sp0','sac'],['sp4','sp5'],['sp16','sp17'],['rib4','sp12'],['rib4','cost4'],['cost4','stern']]
for(const sex of ['ada','male']){
 const {v,J,tri}=JSON.parse(readFileSync(sex+'.json')),fresh=()=>skeleton({sex,warp:p=>p,scale:1,thick:1}),base=Object.fromEntries(fresh().map(b=>[b.id,b]))
 const pair=(get,a,b)=>gap(get[a+'L']??get[a],get[b+'L']??get[b]),was=joints.map(([a,b])=>pair(base,a,b))
 let bound,worstGap=0,worstTurn=0,worstOut=0
 function run(groupGenes,boneGenes={}){
  reset();for(const [k,x] of Object.entries(groupGenes))set('groups',k,x);for(const [k,x] of Object.entries(boneGenes))set('bones',k,x)
  const list=fresh(),f=shape(list,n=>J[n]),get=Object.fromEntries(list.map(b=>[b.id,b])),tag=sex+' '+JSON.stringify(B)
  assert(list.every(b=>b.pos.every(Number.isFinite)&&b.path.flat().every(Number.isFinite)&&b.r.every(r=>r>0)),tag)
  joints.forEach(([a,b],i)=>{const d=pair(get,a,b);worstGap=Math.max(worstGap,d-was[i]);if(report&&d>=was[i]*1.45+9)console.log(tag,a,b,d,was[i]);else assert(d<was[i]*1.45+9,`${tag}: ${a}-${b} ${d.toFixed(1)} mm apart, was ${was[i].toFixed(1)}`)})
  for(const b of list)if(b.side>0){const o=get[b.id.slice(0,-1)+'R'];for(let i=0;i<b.pos.length;i+=3)assert(Math.abs(b.pos[i]+o.pos[i])+Math.abs(b.pos[i+1]-o.pos[i+1])<.02,tag+' mirror '+b.id)}
  const sole=l=>l.filter(b=>b.seg==='foot').reduce((m,b)=>{for(let i=1;i<b.pos.length;i+=3)m=Math.min(m,b.pos[i]);return m},Infinity)
  assert(Math.abs(sole(list)-sole(Object.values(base)))<.01,tag+' floor')
  // The rig follows: joints lie where the resized bones meet.
  for(const [n,id] of [['knee','fem'],['ankle','tib'],['elbow','h']]){const p=J['l-'+n],q=f.move(id+'L',p);assert(dist(q,f.joint('l-'+n))<.05,tag+' joint '+n)}
  const skin=Float32Array.from(v);bound??=cling(skin,list,f.before,graph);follow(skin,list,f,bound,graph,tri)
  const area=(p,t)=>{const [a,b,c]=[3*tri[t],3*tri[t+1],3*tri[t+2]],u=[0,1,2].map(k=>p[b+k]-p[a+k]),w=[0,1,2].map(k=>p[c+k]-p[a+k]);return [u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]}
  let turned=0;for(let t=0;t<tri.length;t+=3){const a=area(v,t),b=area(skin,t);if(a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<0)turned++}
  worstTurn=Math.max(worstTurn,turned);assert(report||turned<tri.length/3*.006,tag+' turned '+turned);if(report&&turned>6)console.log(tag.slice(0,60),turned)
  return {f,get,skin}
 }
 // Neutral genes change nothing.
 const same=run({});for(const b of Object.values(base))for(let i=0;i<b.pos.length;i++)assert(Math.abs(same.get[b.id].pos[i]-b.pos[i])<.01,'neutral '+b.id)
 for(const n of ['upper-leg','knee','ankle','shoulder','elbow','hand'])for(const s of ['l-','r-'])assert(dist(same.f.joint(s+n),J[s+n])<.01)
 for(const [id] of groups)for(const x of [[140,140,140],[70,70,70],[140,70,100]])run({[id]:x})
 run(Object.fromEntries(groups.map(([id])=>[id,[140,140,140]])));run(Object.fromEntries(groups.map(([id])=>[id,[70,70,70]])))
 // Lengths are exact, and everything beyond moves along.
 const span=(f,a,b)=>dist(f.joint('l-'+a),f.joint('l-'+b)),rest=(a,b)=>dist(J['l-'+a],J['l-'+b])
 for(const [group,bone,a,b] of [['thigh','fem','upper-leg','knee'],['shank','tib','knee','ankle'],['upper','h','shoulder','elbow'],['fore','ul','elbow','hand']]){
  assert(Math.abs(span(run({[group]:[130,100,100]}).f,a,b)/rest(a,b)-1.3)<.001,group);assert(Math.abs(span(run({},{[bone]:[80,100,100]}).f,a,b)/rest(a,b)-.8)<.001,bone)
 }
 const top=a=>{let m=-Infinity;for(let i=1;i<a.length;i+=3)m=Math.max(m,a[i]);return m}
 const tall=run({thigh:[130,100,100]}),rise=.3*Math.abs(J['l-upper-leg'][1]-J['l-knee'][1]);assert(Math.abs(top(tall.skin)-top(v)-rise)<3,sex+' height '+(top(tall.skin)-top(v))+' '+rise)
 const wide=run({},{cl:[130,100,100]});assert(wide.f.joint('l-shoulder')[0]>J['l-shoulder'][0]+30)
 const grown=run({},{f21:[140,100,100]});assert(dist(grown.get.f23L.path[0],base.f23L.path[0])>5&&dist(grown.get.f31L.path[0],base.f31L.path[0])<.01)
 // Every bone has its own gene, and one gene leaves far bones alone.
 const names=[...new Set(Object.values(base).map(gene))]
 for(const id of names){
  const own=Object.values(base).filter(b=>gene(b)===id);assert(groups.some(([g])=>g===groupOf(own[0])),id)
  reset();set('bones',id,[120,120,120]);const list=fresh();shape(list,n=>J[n])
  assert(own.every(b=>{const n=list.find(x=>x.id===b.id);return n.pos.some((x,i)=>Math.abs(x-b.pos[i])>.1)}),'gene without effect '+id)
 }
 console.log(sex,names.length,'bone genes and',groups.length,'groups; joints open by at most',worstGap.toFixed(1),'mm, turned skin triangles',worstTurn)
}
const known=new Set(skeleton({sex:'ada',warp:p=>p,scale:1,thick:1}).map(gene))
reset();assert(plain());assert(restore({groups:{hand:[120,100,90]},bones:{fem:[110,100,100]}},known)&&!plain())
const kept=JSON.stringify(B)
for(const bad of [null,{},{groups:{},bones:{nose:[100,100,100]}},{groups:{hand:[500,100,100]},bones:{}},{groups:{hand:[100,100]},bones:{}},{groups:{},bones:{fem:['1',1,1]}},{groups:[],bones:{}}])assert(!restore(bad,known))
assert.equal(JSON.stringify(B),kept);set('groups','hand',[100,100,100]);set('bones','fem',[100,100,100]);assert(plain());assert.deepEqual(limits,[70,140])
