import {readFileSync as read} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {Vector3,Matrix4} from 'three'
import {deep,paths} from './deep.js'
import {volumeError} from './mechanics.js'
import assert from 'node:assert/strict'
const w=new WebAssembly.Instance(new WebAssembly.Module(read('native/core.wasm'))).exports
const f32=(at,n)=>new Float32Array(w.memory.buffer,at(),n)
const idx=new Int32Array(w.memory.buffer,w.triangles(),32768*3)
const cpu=process.argv[2]?execFileSync(process.argv[2],{encoding:'utf8'}).trim().split(/\s+/).map(Number):null
let error=0
for(let level=0;level<3;level++){
 const x=f32(w.offsets,12);x.set([4,-15,-24,0,-8,-14,5,0,-10,0,5,-12])
 f32(w.spacing,4).set([2,5,4,10]);idx.set([0,1,2,2,1,3])
 assert.equal(w.solve(4,2,1.2,level),1)
 const stats=f32(w.report,3);assert(stats[1]<stats[0]&&stats[2]>.299)
 if(cpu)for(let [k,v] of [...x,...stats].entries())error=Math.max(error,Math.abs(v-Math.fround(cpu[15*level+k])))
}
if(cpu){assert.equal(error,0);console.log('Native vs WASM: 45 identical float32 values')}
for(let name of ['ada','male']){
 let {tri,v}=JSON.parse(read(name+'.json')),n=v.length/3, x=f32(w.offsets,n*3),h=f32(w.spacing,n)
 idx.set(tri)
 for(let level=0;level<3;level++)for(let fat of [0,.5,1]){
  for(let i=0;i<n;i++){
   h[i]=.05+fat*(4+i%40)
   const d=i%43===0?0:Math.sin(i*.17)
   x[3*i]=d*5;x[3*i+1]=-d*18;x[3*i+2]=-d*43
  }
  assert(w.solve(n,tri.length/3,1.15,level))
  for(let i=0;i<n;i++){
   assert(h[i]+x[3*i+1]-x[3*i]>.249*h[i])
   assert(1.15+x[3*i+2]-x[3*i+1]>.286)
   if(i%43===0)assert(x[3*i+2]===0)
  }
 }
 console.log(name,n,'vertices, 3 levels x 3 fat profiles passed')
}
// The reported error must ignore paper-thin prisms and shrink after the correction.
{
 const thick=[4,4,4],thin=[.05,.05,.05],offsets=[0,-1,-1,0,-1,-1,0,-1,-1]
 assert(Math.abs(volumeError(offsets,thick,[0,1,2],1)-.25)<1e-9)
 assert.equal(volumeError(offsets,thin,[0,1,2],1),null)
 const x=f32(w.offsets,12),h=f32(w.spacing,4),faces=[0,1,2,2,1,3]
 x.set([4,-3,-6,1,-3,-5,5,0,-4,1,2,-3]);h.set([6,5,7,10]);idx.set(faces)
 const before=volumeError(x,h,faces,1.2)
 assert.equal(w.solve(4,2,1.2,0),1)
 assert(volumeError(x,h,faces,1.2)<before)
}
const V=(...a)=>new Vector3(...a),matrix=new Matrix4().makeRotationZ(1.9).setPosition(211,43,-88)
let bones={},i=1
for(let {start,end} of deep)for(let a of [start,end])for(let s of ['L','R']){
 let id=a[0]+s,j=i++
 bones[id]={id,obj:{matrix},sample:(t,q)=>({p:V(j%23,t*100,j+Math.cos(q))})}
}
const xf=(b,t,q)=>({p:b.sample(t,q).p.applyMatrix4(matrix)})
for(let r of paths(bones,xf,V,1,1,true))assert(Math.abs(r.length-r.ref)<1e-8)
console.log(deep.length*2,'rigid-motion invariant paths')
