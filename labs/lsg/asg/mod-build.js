// Writes a model file anew when its parts no longer fit where they were: more points, larger pictures.
// A file taken apart and put together unchanged comes out byte for byte the same; a layout for which that fails is refused.
import {slots,pictures,repack} from './mod-file.js'
const fail=why=>{throw Error(why)},pad=(n,k)=>Math.ceil(n/k)*k
const same=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i])
const join=(parts,size)=>{const out=new Uint8Array(size);for(const [at,b] of parts)out.set(b,at);return out}
const view=b=>new DataView(b.buffer,b.byteOffset,b.byteLength)
const WIDE=[12,12,4,4,2]
/** A model as its header, its meshes with their five streams, and its skeleton. */
export function apart(b){
 const d=view(b),far=o=>Number(d.getBigUint64(o,true)),count=b[16],node=far(32),meshes=[];let last=0
 for(let i=0;i<count;i++){const o=64+64*i,table=far(o+8);for(let k=0;k<b[o];k++){const m=table+80*k,n=d.getUint16(m,true)
  meshes.push({object:i,record:b.slice(m,m+80),n,streams:WIDE.map((w,q)=>{const at=far(m+16+8*q);return b.slice(at,at+n*w)})});last=far(m+64)+m}}
 return {head:b.slice(0,64+64*count),meshes,bones:b.slice(node,last),size:b.length}
}
/** The model put together: header, objects, each object's records and streams, the skeleton, and the room the game fills itself (six bytes a point, each mesh on to the next sixteen, marked with 0x12). */
export function together({head,meshes,bones}){
 const h=head.slice(),dh=view(h),parts=[],recs=[];let at=h.length,room=0
 for(let i=0;i<h[16];i++){
  const own=meshes.filter(m=>m.object===i),o=64+64*i;at=pad(at,16);if(own.length>255)fail('Забагато частин')
  h[o]=own.length;dh.setBigUint64(o+8,BigInt(at),true);const sum=own.reduce((s,m)=>s+m.n,0);if(sum>65535)fail('Забагато точок в одній частині: '+sum);dh.setUint16(o+2,sum,true)
  let r=at;at+=80*own.length
  for(const m of own){const rec=m.record.slice(),d=view(rec);d.setUint16(0,m.n,true);recs.push([r,rec]);r+=80
   m.streams.forEach((s,q)=>{at=pad(at,16);d.setBigUint64(16+8*q,BigInt(at),true);parts.push([at,s]);at+=s.length});room+=16*((6*m.n>>4)+1)}}
 at=pad(at,16);dh.setBigUint64(32,BigInt(at),true);parts.push([at,bones]);const end=at+bones.length
 const mark=new Uint8Array(room+16).fill(18);parts.push([end,mark])
 for(const [r,rec] of recs){view(rec).setBigUint64(64,BigInt(end-r),true);parts.push([r,rec])}
 return join([[0,h],...parts],pad(end+mark.length,2048))
}
/** The pictures of a slot: sectors of 2048 bytes after a table of their lengths, each picture behind a header of 112 bytes. */
export function gallery(b){
 const d=view(b),n=d.getUint32(0,true);if(!n||n>511)fail('Незнайомий пакет текстур')
 let at=2048;return {head:b.slice(0,2048),items:Array.from({length:n},(_,i)=>{const s=2048*d.getUint32(4+4*i,true),it=b.slice(at,at+s);at+=s;return it}),rest:b.slice(at)}
}
function hang({head,items,rest}){const h=head.slice(),d=view(h),parts=[[0,h]];let at=2048;items.forEach((it,i)=>{d.setUint32(4+4*i,it.length/2048,true);parts.push([at,it]);at+=it.length});parts.push([at,rest]);return join(parts,at+rest.length)}
/** A container with other bytes in some of its slots. */
export function refit(b,news){
 const all=slots(b),order=all.map((s,i)=>({...s,i})).filter(s=>s.size).sort((x,y)=>x.at-y.at),first=order[0].at,parts=[[0,b.slice(0,first)]],moved=new Map();let at=first
 for(const s of order){if(moved.has(s.at))continue;moved.set(s.at,at);const next=order.filter(q=>q.at===s.at).map(q=>news.get(q.i)).find(Boolean),part=next??b.subarray(s.at,s.at+s.size);parts.push([at,part]);at+=next?pad(part.length,2048):part.length}
 const out=join(parts,at),d=view(out);all.forEach((s,i)=>{if(s.size)d.setUint32(8+4*i,moved.get(s.at),true)});return out
}
/** Smoother meshes: every triangle becomes n×n smaller ones on a curved patch that follows the normals of its corners
 (Vlachos and others, Curved PN Triangles, 2001). Edges meet as before: what an edge does depends on its two ends alone. Where a crease is sharp it stays. */
export function finer(meshes,n){
 const corner=new Map(),key=(p,v)=>p[3*v]+','+p[3*v+1]+','+p[3*v+2]
 const read=meshes.map(m=>{const f=s=>new Float32Array(s.slice().buffer),[P,N,U,J,W]=m.streams;return {P:f(P),N:f(N),U:new Int16Array(U.slice().buffer),J,W:new Uint16Array(W.slice().buffer)}})
 for(const r of read)for(let v=0;v<r.W.length;v++){const k=key(r.P,v);let c=corner.get(k);if(!c)corner.set(k,c={sum:[0,0,0],all:[]});const q=[0,1,2].map(h=>r.N[3*v+h]);q.forEach((x,h)=>c.sum[h]+=x);c.all.push(q)}
 for(const c of corner.values()){const l=Math.hypot(...c.sum)||1,u=c.sum.map(x=>x/l);c.way=c.all.every(q=>q[0]*u[0]+q[1]*u[1]+q[2]*u[2]>.55)?u:null}
 return meshes.map((m,i)=>{
  const {P,N,U,J,W}=read[i],out=[]
  for(let v=2,k=0;v<W.length;v++){if(W[v]&32768){k=0;continue}patch(k++&1?[v-1,v-2,v]:[v-2,v-1,v])}
  function patch(t){
   const p=t.map(v=>[P[3*v],P[3*v+1],P[3*v+2]]),w=t.map(v=>corner.get(key(P,v)).way),sub=(a,b)=>a.map((x,h)=>x-b[h]),dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],flat=sub(p[1],p[0]),across=sub(p[2],p[0])
   if(Math.hypot(flat[1]*across[2]-flat[2]*across[1],flat[2]*across[0]-flat[0]*across[2],flat[0]*across[1]-flat[1]*across[0])<1e-9)return
   const near=(a,b)=>{const d=sub(p[b],p[a]),most=.3*Math.hypot(...d),g=w[a]?Math.max(-most,Math.min(most,dot(d,w[a]))):0;return p[a].map((x,h)=>(2*x+p[b][h]-(w[a]?g*w[a][h]:0))/3)}
   const e=[[0,1],[1,0],[1,2],[2,1],[2,0],[0,2]].map(([a,b])=>near(a,b)),mid=[0,1,2].map(h=>{const E=e.reduce((s,x)=>s+x[h],0)/6,V=(p[0][h]+p[1][h]+p[2][h])/3;return E+(E-V)/2})
   const cache=new Map(),at=(a,b)=>{const c=n-a-b,id=a*64+b;let q=cache.get(id);if(q)return q
    const k=[c/n,a/n,b/n],[x,y,z]=k,o=k.indexOf(1);q={v:o<0?-1:t[o]}
    if(o<0){
     // On an edge the sum runs over its own two ends only, so that both sides of a seam get the same point.
     q.p=[0,1,2].map(h=>x**3*p[0][h]+y**3*p[1][h]+z**3*p[2][h]+3*x*x*y*e[0][h]+3*x*y*y*e[1][h]+3*y*y*z*e[2][h]+3*y*z*z*e[3][h]+3*z*z*x*e[4][h]+3*z*x*x*e[5][h]+6*x*y*z*mid[h])
     const nn=[0,1,2].map(h=>k.reduce((s,u,j)=>s+u*N[3*t[j]+h],0)),l=Math.hypot(...nn);q.n=l>1e-6?nn.map(v=>v/l):[N[3*t[0]],N[3*t[0]+1],N[3*t[0]+2]]
     q.u=[0,1].map(h=>Math.round(k.reduce((s,u,j)=>s+u*U[2*t[j]+h],0)))
     const hold=new Map();k.forEach((u,j)=>{for(let h=0;h<3;h++){const s=W[t[j]]>>5*h&31;if(u&&s){const g=J[4*t[j]+1+h];hold.set(g,(hold.get(g)??0)+u*s)}}})
     const top=[...hold].sort((a,b)=>Math.abs(b[1]-a[1])>1e-6?b[1]-a[1]:a[0]-b[0]).slice(0,3),sum=top.reduce((s,g)=>s+g[1],0),all=sum?31:0,units=top.map(g=>{const v=g[1]*all/sum;return {g:g[0],w:Math.floor(v+1e-6),r:v-Math.floor(v+1e-6)}})
     let left=all-units.reduce((s,g)=>s+g.w,0);for(const g of [...units].sort((a,b)=>Math.abs(b.r-a.r)>1e-6?b.r-a.r:a.g-b.g))if(left>0){g.w++;left--}
     q.j=[J[4*t[0]],...[0,1,2].map(h=>units[h]?.g??0)];q.w=units.reduce((s,g,h)=>s|g.w<<5*h,0)}
    cache.set(id,q);return q}
   // Each triangle by itself, as in the files of the game: engines differ in which way the second one of a strip looks.
   const put=(...q)=>q.forEach(([a,b],i)=>out.push([at(a,b),i<2]))
   for(let a=0;a<n;a++)for(let b=0;a+b<n;b++){put([a,b],[a+1,b],[a,b+1]);if(a+b<n-1)put([a+1,b],[a+1,b+1],[a,b+1])}
  }
  const c=out.length,s=WIDE.map(w=>new Uint8Array(c*w)),F=[new Float32Array(s[0].buffer),new Float32Array(s[1].buffer)],uv=new Int16Array(s[2].buffer),ctl=new Uint16Array(s[4].buffer)
  out.forEach(([q,first],v)=>{const o=q.v
   if(o<0){F[0].set(q.p,3*v);F[1].set(q.n,3*v);uv.set(q.u,2*v);s[3].set(q.j,4*v);ctl[v]=q.w}
   else{F[0].set(P.subarray(3*o,3*o+3),3*v);F[1].set(N.subarray(3*o,3*o+3),3*v);uv.set(U.subarray(2*o,2*o+2),2*v);s[3].set(J.subarray(4*o,4*o+4),4*v);ctl[v]=W[o]&32767}
   if(first)ctl[v]|=32768})
  return {...m,n:c,streams:s}})
}
/** The file with every triangle of its models cut into n×n. */
export function denser(b,n){
 const one=part=>{const a=apart(part);if(!same(together(a),part))fail('Незнайома будова моделі, сітку не змінюю');return together({...a,meshes:finer(a.meshes,n)})}
 if(n<2)return b
 if(b[0]===77)return one(b)
 const news=new Map();slots(b).forEach(({at,size},i)=>{if(size>=64&&String.fromCharCode(...b.subarray(at,at+4))==='MOD ')news.set(i,one(b.subarray(at,at+size)))})
 return refit(b,news)
}
/** The file with pictures of other sizes: arts[i] is {w,h,px} or nothing. */
export function regild(b,arts){
 const i=slots(b).findIndex(s=>s.size&&pictures(b.subarray(s.at,s.at+s.size)).length),s=slots(b)[i],part=b.subarray(s.at,s.at+s.size),g=gallery(part)
 if(!same(hang(g),part))fail('Незнайомий пакет текстур')
 g.items=g.items.map((it,k)=>{const a=arts[k];if(!a)return it
  const p=pictures(it);if(p.length!==1||p[0].at!==112)fail('Незнайома текстура');const dds=repack(it,p[0],a.w,a.h,a.px),out=new Uint8Array(pad(112+dds.length,2048)),d=view(out)
  out.set(it.subarray(0,112));out.set(dds,112);d.setUint16(16,a.w,true);d.setUint16(18,a.h,true);d.setUint32(100,dds.length,true);return out})
 return refit(b,new Map([[i,hang(g)]]))
}
