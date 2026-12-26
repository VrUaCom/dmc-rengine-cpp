import wasm from './native/core.wasm'
import {volumeError} from './mechanics.js'
function encode(arr){
 let s='',b=new Uint8Array(arr.buffer,arr.byteOffset,arr.byteLength)
 for(let i=0;i<b.length;i+=16384)s+=String.fromCharCode(...b.subarray(i,i+16384))
 return btoa(s)
}
export function solver(tri,n){
 const w=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports
 const x=new Float32Array(w.memory.buffer,w.offsets(),3*n)
 const thickness=new Float32Array(w.memory.buffer,w.spacing(),n)
 const faces=new Int32Array(w.memory.buffer,w.triangles(),tri.length)
 faces.set(tri)
 const report=new Float32Array(w.memory.buffer,w.report(),5),counts=new Int32Array(report.buffer,report.byteOffset+12,2)
 let native=false,skin=1
 return {x,configure(depth,s){
  skin=s
  for(let i=0;i<n;i++)thickness[i]=Math.max(.05,depth[i]-skin)
  try{native=!!window.Rengine?.configure(encode(thickness),encode(faces))}catch{native=false}
 },solve(level){
  const before=volumeError(x,thickness,faces,skin)
  if(native)try{
   let raw=atob(window.Rengine.fascia(encode(x),skin,level))
   if(raw.length!==x.byteLength+20)throw Error('JNI payload')
   const out=new Uint8Array(x.buffer,x.byteOffset,x.byteLength),m=new Uint8Array(report.buffer,report.byteOffset,20)
   for(let i=0;i<out.length;i++)out[i]=raw.charCodeAt(i)
   for(let i=0;i<20;i++)m[i]=raw.charCodeAt(out.length+i)
  }catch{native=false}
  if(!native&&!w.solve(n,faces.length/3,skin,level))throw Error('Invalid fascia inputs')
  return {before,after:volumeError(x,thickness,faces,skin),gap:report[2],contacts:counts[0],passes:counts[1],engine:native?'C++ · JNI':'C++ · WASM'}
 }}
}
