// The workshop for models from a file, on a small made-up file: a stick figure of boxes with a hanging strip.
import assert from 'node:assert/strict'
import {createRequire} from 'node:module'
import {open,look,repaint,build,store,limbs,slots,zip} from './mod-file.js'
const {build:pack}=createRequire(import.meta.url)('esbuild')
const {outputFiles:[o]}=await pack({entryPoints:['puppet.js'],bundle:true,write:false,format:'esm',platform:'node'}),{puppet,carry}=await import('data:text/javascript;base64,'+Buffer.from(o.text).toString('base64'))
function mod(joints,bars){
 const bytes=new Uint8Array(1<<16),d=new DataView(bytes.buffer);let end=64+64*bars.length;const room=n=>{end=Math.ceil(end/16)*16;const at=end;end+=n;return at}
 bytes.set([77,79,68,32]);d.setFloat32(4,1.01,true);bytes[16]=bars.length;bytes[17]=joints.length;bytes[18]=1
 const n=joints.length,b=room(32);d.setBigUint64(32,BigInt(b),true);const lists=[n,n,n,32*n].map(room);lists.forEach((at,i)=>d.setUint32(b+4*i,at-b,true))
 joints.forEach(([up,...p],k)=>{d.setInt8(lists[0]+k,up);bytes[lists[1]+k]=k;const q=up<0?[0,0,0]:joints[up].slice(1);p.forEach((v,h)=>d.setFloat32(lists[3]+32*k+4*h,v-q[h],true))})
 bars.forEach(([j,from,to],i)=>{const m=room(80),h=64+64*i,N=4;bytes[h]=1;d.setBigUint64(h+8,BigInt(m),true);d.setUint16(m,N,true);d.setUint16(m+2,0,true)
  const at=[12,12,4,4,2].map(s=>room(N*s));at.forEach((a,q)=>d.setBigUint64(m+16+8*q,BigInt(a),true))
  for(let v=0;v<N;v++){const e=v>1?to:from;[e[0]+(v&1?3:-3),e[1]+(v&1?3:-3),e[2]].forEach((x,q)=>d.setFloat32(at[0]+12*v+4*q,x,true));d.setFloat32(at[1]+12*v+8,1,true);d.setInt16(at[2]+4*v,4096*(v&1),true);d.setInt16(at[2]+4*v+2,2048*(v>>1),true);bytes[at[3]+4*v+1]=4*j;d.setUint16(at[4]+2*v,31|(v<2?32768:0),true)}})
 return bytes.slice(0,Math.ceil(end/16)*16)}
const J=[[-1,0,0,0],[0,0,100,0],[1,0,115,0],[2,0,135,0],[3,0,150,0],[4,0,160,0]]
for(const s of [-1,1])J.push([3,3*s,145,0],[J.length,18*s,145,0],[J.length+1,44*s,145,0],[J.length+2,70*s,145,0])
for(const s of [-1,1])J.push([1,9*s,95,0],[J.length,9*s,52,0],[J.length+1,9*s,9,0],[J.length+2,9*s,2,10])
const bars=J.flatMap((j,k)=>j[0]>=0?[[j[0],J[j[0]].slice(1),j.slice(1)]]:[])
const strip=[[-1,0,0,0],[0,0,0,-12],[1,0,-30,-12],[2,0,-60,-12],[3,0,-90,-12]]
function dds(w,h,kind){const size=kind==='DXT1'?w*h/2:w*h,b=new Uint8Array(128+size),d=new DataView(b.buffer);b.set([68,68,83,32]);[[4,124],[12,h],[16,w],[28,1]].forEach(([o,v])=>d.setUint32(o,v,true));b.set([...kind].map(c=>c.charCodeAt(0)),84);return b}
function pac(parts){const head=Math.ceil((8+4*parts.length)/16)*16,size=parts.reduce((s,p)=>s+(p?Math.ceil(p.length/16)*16:0),head),b=new Uint8Array(size),d=new DataView(b.buffer);b.set([80,65,67,0]);d.setUint32(4,parts.length,true);let at=head;parts.forEach((p,i)=>{if(!p)return;d.setUint32(8+4*i,at,true);b.set(p,at);at+=Math.ceil(p.length/16)*16});return b}
const both=new Uint8Array(1024);both.set(dds(16,16,'DXT1'));both.set(dds(16,16,'DXT5'),512)
const bytes=pac([both,mod(J,bars),null,mod(strip,[[1,[0,0,-12],[0,-30,-12]],[3,[0,-60,-12],[0,-90,-12]]])]),file=open(bytes)
assert.deepEqual(slots(bytes).map(s=>s.size>0),[true,true,false,true]);assert.deepEqual(file.models.map(m=>m.slot),[1,3])
assert.equal(file.models[0].objects.length,bars.length);assert(file.models[0].objects.every(o=>o.tri.length===6),'two triangles a strip');assert.deepEqual(file.models[0].joints[5].pos,[0,160,0]);assert.equal(file.models[0].objects[0].uv[2],1)
const L=limbs(file.models[0].joints);assert.equal(L.arms.both,3);assert.equal(L.legs.both,1);assert.deepEqual([L.arms.l.length,L.legs.r.length],[4,4]);assert.equal(limbs(file.models[1].joints),null)
// Written back as it is, no byte differs; made thicker, only the points of the arms do, and the size stays.
assert.deepEqual(store(file,[build(file.models[0],{})]),bytes)
{const wide=store(file,[build(file.models[0],{arms:1.2})]),b=open(wide);assert.equal(wide.length,bytes.length);let arms=0,rest=0;b.models[0].objects.forEach((o,k)=>o.pos.forEach((v,i)=>{const e=Math.abs(v-file.models[0].objects[k].pos[i]);if(L.of[o.joint[0]]==='arms')arms+=e;else rest+=e}));assert(arms>1);assert.equal(rest,0)}
for(const p of file.pictures){const px=new Uint8Array(4*p.w*p.h);for(let i=0;i<px.length;i+=4)px.set([i/4%16*16,64,200-(i>>6)*8,p.kind==='DXT5'?(i>>6)*17:255],i);const next=repaint(bytes,p,px),back=look(next,p);let e=0;back.forEach((v,i)=>e+=Math.abs(v-px[i]));assert.equal(next.length,bytes.length);assert(e/px.length<6,p.kind+' '+e/px.length)}
assert.equal(file.pictures.length,2)
// Moved by our poses: bones keep their length, feet stay by the floor, the strip hangs and keeps its length too.
const doll=puppet(file),len=(at,k,q)=>at[k].distanceTo(at[q])
for(const mode of ['stand','walk','run','deep','box'])for(let i=0;i<40;i++){
 const m=doll.frame(mode,i/40,i?1/30:0);assert(m.every(a=>a.every(Number.isFinite)))
 J.forEach(([up],k)=>{if(up>=0)assert(Math.abs(len(doll.at,k,up)-len(doll.rest,k,up))<1e-3,mode)})
 if(mode==='stand'||mode==='walk')assert(Math.min(doll.at[12+4].y,doll.at[16+4].y)<9+6,mode+' foot')
 const h=doll.hung[0];h.up.forEach((u,k)=>{if(u>=0)assert(Math.abs(len(h.now,k,u)-len(h.home,k,u))<.5,'strip '+mode)})}
doll.frame('stand',0,0);const s=doll.at;assert(s[8].y<s[7].y-15&&s[12].y<s[11].y-15,'arms hang');
{const o=file.models[0].objects[3],m=doll.frame('rest',0,0),out=o.pos.slice(),n=o.nor.slice();carry(o,o.pos,m[0],out,n);out.forEach((v,i)=>assert(Math.abs(v-o.pos[i])<1e-3))}
// A broken file is refused, and never read past its end.
for(let cut=0;cut<bytes.length;cut+=97)try{open(bytes.slice(0,cut))}catch(e){assert(e instanceof Error)}
assert.throws(()=>open(new Uint8Array(64)),/PAC/);{const b=bytes.slice();b[slots(b)[1].at+17]=200;assert.throws(()=>open(b))}
{const {writeFileSync,mkdtempSync,rmSync}=await import('node:fs'),{execFileSync}=await import('node:child_process'),{tmpdir}=await import('node:os'),{join}=await import('node:path'),dir=mkdtempSync(join(tmpdir(),'asg-'))
 try{writeFileSync(join(dir,'a.zip'),zip('a.pac',bytes));const got=execFileSync(process.platform==='win32'?'python':'python3',['-c','import sys,zipfile;sys.stdout.buffer.write(zipfile.ZipFile(sys.argv[1]).read("a.pac"))',join(dir,'a.zip')]);assert.deepEqual(new Uint8Array(got),bytes)}finally{rmSync(dir,{recursive:true})}}
console.log('model files ok')
