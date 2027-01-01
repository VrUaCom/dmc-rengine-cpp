// The engine in the archive of the page: it wakes, moves, follows the genes, and every muscle has a name for people.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {gunzipSync} from 'node:zlib'
import {start,split} from './engine-core.js'
import {called,zones} from './muscle-names.js'
import {load} from './check-load.mjs'
import {meat} from './meat.js'
const {wanted,B,stance,D,JOINTS,away}=await load("export {wanted} from './engine-genes.js';export {B} from './shape.js';export {stance,JOINTS,away} from './stance.js';export {D} from './dna.js'")
const scan=JSON.parse(readFileSync('ada.json')),files=split(gunzipSync(readFileSync('native/living.gz'))),e=await start({...files,scan})
const fresh=()=>e.wake(files.usual);fresh()
const {muscles,bones}=e.names();assert(muscles.length>700&&bones.length>250)
const seen=new Set();for(const m of muscles){const name=called(m.name);assert(name,'no name for '+m.name);assert(zones[m.group],m.group);assert(!seen.has(name+m.name.endsWith(' R')),name);seen.add(name+m.name.endsWith(' R'));for(const b of [m.from,m.to])assert(!b||bones.includes(b),b)}
const table=e.geneNames();assert.equal(e.genes(wanted(table)),false,'the usual DNA is the packed body')
assert(e.meat().every((mm,i)=>Math.abs(mm-meat.ada[i])<.26||mm>63))
const still=e.show({level:1}),size=v=>v.reduce((s,x)=>s+x,0);assert(still.points.every(Number.isFinite))
// A raised arm takes the muscles of both shoulders along and leaves the calves where they are; nothing gains or loses volume.
const up=e.show({level:1,pose:stance({arm:80,bend:60})}),each=still.sections*still.rays+2,way=name=>{const m=muscles.findIndex(a=>a.name===name);let d=0;for(let i=3*each*m;i<3*each*(m+1);i++)d=Math.max(d,Math.abs(up.points[i]-still.points[i]));return d}
for(const s of ['',' R']){assert(way('biceps long'+s)>100);assert(way('deltoid middle'+s)>20);assert(way('soleus'+s)<1)}
assert(Math.abs(size(up.volumes)/size(still.volumes)-1)<.02)
assert.deepEqual(e.show({level:1}).points,still.points,'the same pose is the same picture')
for(const mode of ['walk','squat','box']){const pose=stance({mode,moment:.3});assert.equal(pose.length,12*JOINTS);assert(e.show({level:2,pose}).points.every(Number.isFinite),mode)}
const full=e.show({level:1,depth:1,effort:1});assert(full.points.some((x,i)=>Math.abs(x-still.points[i])>5),'breath')
// Size follows at once, length asks for packing.
D.muscle=150;assert.equal(e.genes(wanted(table)),false);assert(size(e.show({level:1}).volumes)>1.3*size(still.volumes));D.muscle=100
D.legs=108;assert.equal(e.genes(wanted(table)),true);D.legs=100;assert.equal(e.genes(wanted(table)),false)
// The skin: the points of the scan first, each other one between two that came before it; at rest it is the scan, as near as fat and muscle leave it.
const {tri:faces,parents}=e.weave(),points=scan.v.length/3,worn=e.show({level:1,skin:true}).skin
assert(parents.length>8000&&worn.length===3*(points+parents.length/2)&&faces.every(i=>i<worn.length/3)&&parents.every((p,k)=>p<points+(k>>1)))
let apart=0;for(let i=0;i<scan.v.length;i+=3)if(Math.hypot(...[0,1,2].map(k=>worn[i+k]-scan.v[i+k]))>8)apart++
assert(apart<.015*points,'the usual skin is the scan but for its folds, '+apart+' points apart')
// Much fat lies as a broad sheet: along the belly the skin has no lobes.
D.fat=80;e.genes(wanted(table));const thick=e.show({level:1,skin:true}).skin;D.fat=20;e.genes(wanted(table))
let least=Infinity,most=0;for(let i=0;i<scan.v.length;i+=3)if(Math.abs(scan.v[i])<110&&scan.v[i+1]>1000&&scan.v[i+1]<1130&&scan.v[i+2]>-20){const gain=Math.hypot(...[0,1,2].map(k=>thick[i+k]-worn[i+k]));least=Math.min(least,gain);most=Math.max(most,gain)}
assert(least>5&&most<4*least,'fat from '+least+' to '+most)
// Sinew: each piece says its kind and whose it is; what is not looked at is not counted. Fat lies under every point of the skin.
const cords=e.sinews(),fat=e.fat();assert(cords.length>1000&&cords.some(s=>s.kind===1&&s.ends.length>2)&&cords.every(s=>s.kind>=0&&s.kind<6&&s.ends.every(x=>x<2*muscles.length)))
assert(still.ends.length&&still.ends.length%(6*muscles.length)===0&&still.ends.every(Number.isFinite)&&!e.show({level:1,fibres:false}).ends)
assert(fat.length===points+parents.length/2&&fat.every(mm=>mm>=.4&&mm<120))
// Standing by itself: the parts weigh as in people (de Leva 1996, women), and the line of weight falls 47 mm before the ankles.
{const w=e.weights().slice(),part=(...j)=>j.reduce((a,x)=>a+w[4*x],0),whole=part(...Array(JOINTS).keys()),near=(got,want)=>assert(Math.abs(got/whole-want)<.012,got/whole+' for '+want)
near(part(2),.048);near(part(4),.0255);near(part(5),.0138);near(part(...Array(7).fill(29).map((x,i)=>x+i)),.067);assert(whole>62&&whole<75)
const line=pose=>[0,1,2].map(r=>{let sum=0;for(let j=0;j<JOINTS;j++)sum+=w[4*j]*(pose[12*j+4*r]*w[4*j+1]+pose[12*j+4*r+1]*w[4*j+2]+pose[12*j+4*r+2]*w[4*j+3]+pose[12*j+4*r+3]);return sum/whole})
const stands=stance({mode:'stand',weights:w}),[x,,z]=line(stands);assert(Math.abs(x)<1&&Math.abs(z-scan.J['l-ankle'][2]-47)<2,'over the feet: '+x+' '+z)
const all=Array.from({length:40},(_,i)=>line(stance({mode:'stand',weights:w,moment:i/40}))[2]),swing=Math.max(...all)-Math.min(...all);assert(swing>12&&swing<21,'and never quite still: '+swing)}
const surfaces=e.bones(bones.length,5);let open=0
for(const {pos,tri} of surfaces){assert(tri.length&&pos.every(Number.isFinite));const edge=new Map();for(let t=0;t<tri.length;t+=3)for(let k=0;k<3;k++){const a=tri[t+k],b=tri[t+(k+1)%3],key=a<b?a+','+b:b+','+a;edge.set(key,(edge.get(key)??0)+(a<b?1:-1))}for(const n of edge.values())if(n)open++}
assert.equal(open,0,'bones are closed')
const broken=files.usual.slice();broken[5000]^=1;assert.throws(()=>e.wake(broken),/damaged/)
// The bone groups the engine has genes for reach it; the rest is told to be missing.
{const set=(g,d=0)=>{B.groups=g;D.b_diff=d;return Object.fromEntries(wanted(table))},id=n=>table[n].id
 const a=set({spine:[110,100,100],chest:[90,105,95],pelvis:[100,108,100],thigh:[104,120,120]},30)
 for(const [n,v] of [['loin.length',1.1],['chest.length',.99],['neck.length',1.1],['chest.width',1.05],['chest.depth',.95],['pelvis.width',1.08],['thigh.length',1.04],['thigh.shaft',1.2],['breast.difference',.3]])assert(Math.abs(a[id(n)]-v)<1e-6,n)
 // And so do the other groups and every single bone. A limb that is wider than deep is flatter by that much.
 const b=set({skull:[110,100,95],hand:[120,100,100],spine:[100,110,100],shank:[100,121,100]});for(const [n,v] of [['head.length',1.1],['head.depth',.95],['hand.length',1.2],['bone sp7.width',1.1],['bone tib.width',1.1],['bone fib.depth',1/1.1],['shank.shaft',1.1]])assert(Math.abs(b[id(n)]-v)<1e-6,n)
 B.groups={};const ids=[...new Set(bones.filter(n=>/^[a-z]+\d*[LRAB]?$/.test(n)&&!/^(eye|sesam|malleus|incus|stapes|meniscus|thyroid|cricoid)/.test(n)).map(n=>n.replace(/[LRAB]$/,'')))];assert(ids.length>145,ids.length)
 for(const n of ids){B.bones={[n]:[104,108,95]};assert(wanted(table).some(([i,v])=>v===1.08||Math.abs(v-1.08)<1e-6),'no gene for '+n)}
 B.bones={}}
// The man: his own engine and body, the same muscles.
D.sex='male';const man=JSON.parse(readFileSync('male.json')),he=await start({...files,scan,other:man.v});he.wake(files.man)
assert.equal(away(),new DataView(files.mould.buffer,files.mould.byteOffset).getFloat32(8,true),'the page moves the man as the mould does')
assert.throws(()=>he.wake(files.usual),/another stock/);assert.throws(()=>e.wake(files.man),/another stock/)
assert.deepEqual(he.names(),e.names());assert.equal(he.genes(wanted(table)),false,'the usual man is the packed body')
assert(he.meat().every((mm,i)=>Math.abs(mm-meat.male[i])<.26||mm>63))
const stands=he.show({level:1}),raised=he.show({level:1,pose:stance({arm:80})}),deltoid=muscles.findIndex(m=>m.name==='deltoid middle')
assert(Math.abs(size(raised.volumes)/size(stands.volumes)-1)<.03&&raised.volumes[deltoid]>.7*stands.volumes[deltoid]&&size(stands.volumes)>size(still.volumes))
// At the bottom of a deep squat the fascia bridges the hip: the trochanter is covered whole, and only deep in the groin the fold still touches the shaft.
{const f=he.show({level:1,skin:true,pose:stance({mode:'deep',moment:.5})}),tri=he.weave().tri,x=f.skin,C=12,cells=new Map(),key=(a,b)=>a*4096+b
 for(let t=0;t<tri.length;t+=3){const p=[0,1,2].map(i=>3*tri[t+i]),y=p.map(i=>x[i+1]/C),z=p.map(i=>x[i+2]/C+200);for(let a=Math.floor(Math.min(...y));a<=Math.max(...y);a++)for(let b=Math.floor(Math.min(...z));b<=Math.max(...z);b++){const k=key(a,b);if(!cells.has(k))cells.set(k,[]);cells.get(k).push(t)}}
 const round=(px,py,pz)=>{py+=.0021;pz+=.0013;let n=0;for(const t of cells.get(key(Math.floor(py/C),Math.floor(pz/C+200)))??[]){const [a,b,c]=[0,1,2].map(i=>3*tri[t+i]),Y=[a,b,c].map(i=>x[i+1]-py),Z=[a,b,c].map(i=>x[i+2]-pz),A=Y[1]*Z[2]-Z[1]*Y[2],B=Y[2]*Z[0]-Z[2]*Y[0],D=Y[0]*Z[1]-Z[0]*Y[1];if((A>0&&B>0&&D>0)||(A<0&&B<0&&D<0))if((A*x[a]+B*x[b]+D*x[c])/(A+B+D)>px)n+=A>0?1:-1}return n}
 let out=0,top=0;he.bones(bones.length,5).forEach(({pos},i)=>{if(!bones[i].startsWith('fem'))return;const q=f.places.subarray(12*i,12*i+12);for(let j=0;j<pos.length;j+=3)if(round(...[0,1,2].map(r=>q[4*r]*pos[j]+q[4*r+1]*pos[j+1]+q[4*r+2]*pos[j+2]+q[4*r+3]))<1){out++;if(pos[j+1]>850)top++}})
 assert(out<90&&top===0,out+' points of the thigh bones out of the skin, '+top+' of them at the trochanter; it was 405')}
assert(stands.points.some((x,i)=>Math.abs(x-still.points[i])>30));D.sex='ada'
console.log(muscles.length,'muscles and',bones.length,'bones of the engine: named, moved, breathing, grown; archive',(readFileSync('native/living.gz').length/1e6).toFixed(2),'MB')
