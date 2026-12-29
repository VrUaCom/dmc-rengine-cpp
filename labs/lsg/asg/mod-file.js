// Models of the game from a file of the user: containers (PAC), meshes with a skeleton (MOD) and pictures (DDS). The layout is that of
// src/formats/mod.cpp. Nothing of a game is kept here: the file is read where the page runs, and stays there.
const word=(b,o)=>String.fromCharCode(...b.subarray(o,o+4))
const fail=why=>{throw Error(why)}
/** Slots of a container: [{at,size}], empty ones with size 0. */
export function slots(b){
 if(word(b,0)!=='PAC\0')fail('Це не PAC')
 const d=new DataView(b.buffer,b.byteOffset,b.byteLength),n=d.getUint32(4,true);if(n>4096||8+4*n>b.length)fail('Пошкоджений PAC')
 const at=Array.from({length:n},(_,i)=>d.getUint32(8+4*i,true)),ends=[...new Set(at.filter(Boolean)),b.length].sort((x,y)=>x-y)
 if(at.some(x=>x>b.length))fail('Пошкоджений PAC')
 return at.map(x=>x?{at:x,size:(ends.find(e=>e>x)??x)-x}:{at:0,size:0})
}
/** One model: joints in the order they are worked out, and objects as triangles with up to three joints a point. */
export function model(b){
 if(word(b,0)!=='MOD ')fail('Це не MOD')
 const d=new DataView(b.buffer,b.byteOffset,b.byteLength),u8=o=>d.getUint8(o),u16=o=>d.getUint16(o,true),u32=o=>d.getUint32(o,true),f=o=>d.getFloat32(o,true)
 const far=o=>{const v=Number(d.getBigUint64(o,true));if(v>b.length)fail('Пошкоджений MOD');return v}
 const count=u8(16),J=u8(17),joints=[],objects=[]
 if(J){
  const o=far(32),[parents,order,,places]=[0,4,8,12].map(k=>o+u32(o+k))
  for(let i=0;i<J;i++){const at=u8(order+i),up=d.getInt8(parents+i),t=places+32*at;joints[at]={up,at,turn:[f(t+16),f(t+20),f(t+24)],way:[f(t),f(t+4),f(t+8)]}}
  joints.order=Array.from({length:J},(_,i)=>u8(order+i))
  if(joints.filter(Boolean).length!==J)fail('Пошкоджений скелет')
  // Where each joint stands at rest: turns about x, then y, then z, inside the parent.
  for(const k of joints.order){const j=joints[k],[x,y,z]=j.turn,[a,A,c,C,e,E]=[Math.cos(x),Math.sin(x),Math.cos(y),Math.sin(y),Math.cos(z),Math.sin(z)]
   const own=[e*c,e*C*A-E*a,e*C*a+E*A,E*c,E*C*A+e*a,E*C*a-e*A,-C,c*A,c*a],up=j.up<0?null:joints[j.up]
   if(j.up>=J||up&&!up.turned)fail('Пошкоджений скелет')
   if(!up){j.turned=own;j.pos=j.way;continue}
   const U=up.turned;j.turned=own.map((_,i)=>{const r=3*Math.floor(i/3),q=i%3;return U[r]*own[q]+U[r+1]*own[q+3]+U[r+2]*own[q+6]})
   j.pos=up.pos.map((p,r)=>p+U[3*r]*j.way[0]+U[3*r+1]*j.way[1]+U[3*r+2]*j.way[2])}
 }
 for(let i=0;i<count;i++){
  const o=64+64*i,parts=u8(o),table=far(o+8);if(o+64>b.length||table+80*parts>b.length)fail('Пошкоджений MOD')
  for(let k=0;k<parts;k++){
   const m=table+80*k,n=u16(m),[P,N,U,I,W]=[16,24,32,40,48].map(x=>far(m+x));if(!n)continue
   if([[P,12],[N,12],[U,4],[I,4],[W,2]].some(([x,s])=>x+n*s>b.length))fail('Пошкоджений MOD')
   const pos=new Float32Array(3*n),nor=new Float32Array(3*n),uv=new Float32Array(2*n),joint=new Uint8Array(3*n),share=new Float32Array(3*n),tri=[]
   for(let v=0;v<n;v++){
    for(let h=0;h<3;h++){pos[3*v+h]=f(P+12*v+4*h);nor[3*v+h]=f(N+12*v+4*h)}
    for(let h=0;h<2;h++)uv[2*v+h]=d.getInt16(U+4*v+2*h,true)/4096
    // Three weights of five bits; the top bit: no triangle ends here.
    const w=u16(W+2*v);for(let h=0;h<3;h++){const s=(w>>5*h&31)/31,q=u8(I+4*v+1+h)>>2;if(s&&q>=J&&J)fail('Точка тримається за невідому кістку');joint[3*v+h]=s?q:0;share[3*v+h]=s}
    if(v>1&&!(w&32768)){
     const [a,c]=[v-2,v-1].map(q=>[0,1,2].map(h=>pos[3*q+h]-pos[3*v+h])),x=a[1]*c[2]-a[2]*c[1],y=a[2]*c[0]-a[0]*c[2],z=a[0]*c[1]-a[1]*c[0]
     if(x||y||z)tri.push(...(x*nor[3*v]+y*nor[3*v+1]+z*nor[3*v+2]<0?[v-1,v-2,v]:[v-2,v-1,v]))}
   }
   objects.push({object:i,at:P,normals:N,picture:u16(m+2),pos,nor,uv,joint,share,tri:Uint32Array.from(tri)})
  }
 }
 return {joints,objects}
}
/** Which joints are the arms, the legs, the trunk and the head, told by the shape of the skeleton alone; null when it is no body with four limbs. */
export function limbs(joints){
 if(joints.length<12)return null
 const up=k=>{const p=[];while(k>=0){p.push(k);k=joints[k].up}return p},end=score=>joints.reduce((b,_,k)=>score(joints[k].pos)>score(joints[b].pos)?k:b,0)
 const pair=score=>{const [l,r]=[1,-1].map(d=>up(end(p=>p[0]*d>1e-3?score(p):-1e9))),both=l.find(k=>r.includes(k));return both===undefined||l[0]===r[0]?null:{l:l.slice(0,l.indexOf(both)).reverse(),r:r.slice(0,r.indexOf(both)).reverse(),both}}
 const arms=pair(p=>Math.abs(p[0])),legs=pair(p=>-p[1]),top=end(p=>p[1])
 if(!arms||!legs||arms.l.length<3||legs.l.length<3||arms.l.length!==arms.r.length||legs.l.length!==legs.r.length||arms.both===legs.both||arms.l.some(k=>legs.l.includes(k)))return null
 const chain=up(top),head=chain.slice(0,Math.max(0,chain.indexOf(arms.both))),of=joints.map(()=>'trunk'),limb=new Set([...arms.l,...arms.r,...legs.l,...legs.r])
 for(const k of [...arms.l,...arms.r])of[k]='arms';for(const k of [...legs.l,...legs.r])of[k]='legs'
 joints.forEach((_,k)=>{if(!limb.has(k)&&up(k).some(q=>head.includes(q)))of[k]='head'})
 // Hands and feet keep their size, and what lies past them.
 for(const c of [arms.l,arms.r])for(const k of c.slice(-1))of[k]='end'
 for(const c of [legs.l,legs.r])for(const k of c.slice(2))of[k]='end'
 return {of,arms,legs}
}
/** The points of a model with thicker or thinner parts: by {arms,legs,trunk}, 1 as it is. Each point goes away from the line of its own bones; joints stay, so every movement still fits. */
export function build({joints,objects},by){
 const L=limbs(joints);if(!L)fail('Це не скелет людини')
 const next=joints.map((_,k)=>{const c=joints.findIndex((j,i)=>j.up===k&&L.of[k]!=='trunk'&&Math.hypot(...j.pos.map((v,h)=>v-joints[k].pos[h]))>1e-3);return c<0?null:c})
 return objects.map(o=>{
  const pos=o.pos.slice()
  for(let v=0;v<pos.length/3;v++)for(let h=0;h<3;h++){
   const k=o.joint[3*v+h],s=o.share[3*v+h],g=(by[L.of[k]]??1)-1;if(!s||!g)continue
   const a=joints[k].pos,b=next[k]===null?[a[0],a[1]+1,a[2]]:joints[next[k]].pos,w=b.map((x,i)=>x-a[i]),p=[0,1,2].map(i=>o.pos[3*v+i]-a[i]),t=(p[0]*w[0]+p[1]*w[1]+p[2]*w[2])/(w[0]**2+w[1]**2+w[2]**2)
   for(let i=0;i<3;i++)pos[3*v+i]+=s*g*(p[i]-t*w[i])}
  return pos})
}
/** A copy of the file with these points in the models: one list for each model, as build() gives them. Nothing else changes, and the size stays. */
export function store(file,models){
 const out=file.bytes.slice(),d=new DataView(out.buffer,out.byteOffset,out.byteLength)
 file.models.forEach((m,i)=>models[i]?.forEach((pos,k)=>{const o=m.objects[k],s=m.at+o.at;if(pos.length!==o.pos.length)fail('Інша кількість точок');for(let q=0;q<pos.length;q++)if(pos[q]!==o.pos[q])d.setFloat32(s+4*q,pos[q],true)}))
 return out
}
/** Pictures anywhere in these bytes. */
export function pictures(b){
 const d=new DataView(b.buffer,b.byteOffset,b.byteLength),out=[]
 for(let o=0;o+128<=b.length;o+=16)if(b[o]===68&&word(b,o)==='DDS '&&d.getUint32(o+4,true)===124){
  const h=d.getUint32(o+12,true),w=d.getUint32(o+16,true),kind=word(b,o+84),block={DXT1:8,DXT3:16,DXT5:16}[kind],bits=d.getUint32(o+88,true)
  const size=(x,y)=>block?Math.ceil(x/4)*Math.ceil(y/4)*block:x*y*bits/8
  if(!w||!h||w>8192||h>8192||(!block&&bits!==32)||o+128+size(w,h)>b.length)continue
  out.push({at:o,w,h,kind:block?kind:'RGBA',levels:Math.max(1,d.getUint32(o+28,true)),size,masks:[92,96,100,104].map(k=>d.getUint32(o+k,true))})
 }
 return out
}
const c565=v=>[(v>>11)*255/31,(v>>5&63)*255/63,(v&31)*255/31]
/** The first level of a picture as rgba. */
export function look(b,p){
 const {w,h,kind,masks}=p,out=new Uint8Array(4*w*h),d=new DataView(b.buffer,b.byteOffset,b.byteLength);let o=p.at+128
 if(kind==='RGBA'){const sh=masks.map(m=>m?31-Math.clz32(m&-m):-1);for(let i=0;i<w*h;i++,o+=4){const v=d.getUint32(o,true);sh.forEach((s,k)=>out[4*i+k]=s<0?255:v>>>s&255)}return out}
 for(let y=0;y<h;y+=4)for(let x=0;x<w;x+=4){
  const alpha=new Uint8Array(16).fill(255)
  if(kind!=='DXT1'){
   if(kind==='DXT3')for(let i=0;i<16;i++)alpha[i]=(b[o+(i>>1)]>>4*(i&1)&15)*17
   else{const [A,B]=[b[o],b[o+1]],t=[A,B];for(let i=1;i<(A>B?7:5);i++)t.push(A>B?((7-i)*A+i*B)/7:((5-i)*A+i*B)/5);if(A<=B)t.push(0,255)
    for(let i=0;i<16;i++){let v=0;for(let k=0;k<3;k++){const q=3*i+k;v|=(b[o+2+(q>>3)]>>(q&7)&1)<<k}alpha[i]=t[v]}}
   o+=8}
  const [m,n]=[d.getUint16(o,true),d.getUint16(o+2,true)],A=c565(m),B=c565(n),four=kind!=='DXT1'||m>n,t=[A,B,A.map((v,k)=>four?(2*v+B[k])/3:(v+B[k])/2),A.map((v,k)=>four?(v+2*B[k])/3:0)],bits=d.getUint32(o+4,true);o+=8
  for(let i=0;i<16;i++){const X=x+i%4,Y=y+(i>>2);if(X>=w||Y>=h)continue;const q=bits>>>2*i&3,k=4*(Y*w+X);for(let c=0;c<3;c++)out[k+c]=t[q][c];out[k+3]=!four&&q===3?0:alpha[i]}
 }
 return out
}
function pack(px,w,h,kind,out,o,masks){
 const d=new DataView(out.buffer,out.byteOffset,out.byteLength)
 if(kind==='RGBA'){const sh=masks.map(m=>m?31-Math.clz32(m&-m):-1);for(let i=0;i<w*h;i++,o+=4){let v=0;sh.forEach((s,k)=>{if(s>=0)v|=px[4*i+k]<<s});d.setUint32(o,v>>>0,true)}return}
 for(let y=0;y<h;y+=4)for(let x=0;x<w;x+=4){
  const at=Array.from({length:16},(_,i)=>4*(Math.min(h-1,y+(i>>2))*w+Math.min(w-1,x+i%4))),A=at.map(k=>px[k+3])
  if(kind==='DXT3'){for(let i=0;i<8;i++)out[o+i]=Math.round(A[2*i]/17)|Math.round(A[2*i+1]/17)<<4;o+=8}
  if(kind==='DXT5'){const a=Math.max(...A),c=Math.min(...A);out.fill(0,o,o+8);out[o]=a;out[o+1]=c;if(a>c)A.forEach((v,i)=>{const s=Math.round(7*(a-v)/(a-c)),q=s===0?0:s===7?1:s+1;for(let k=0;k<3;k++){const p=3*i+k;out[o+2+(p>>3)]|=(q>>k&1)<<(p&7)}});o+=8}
  // The two colours furthest apart along the widest way through the sixteen.
  const seen=kind==='DXT1'?at.filter((_,i)=>A[i]>127):at,holes=seen.length<16,use=seen.length?seen:at,mean=[0,1,2].map(c=>use.reduce((s,k)=>s+px[k+c],0)/use.length);let way=[1,1,1]
  for(let r=0;r<6;r++){const n=[0,0,0];for(const k of use){const q=mean.reduce((s,v,c)=>s+(px[k+c]-v)*way[c],0);for(let c=0;c<3;c++)n[c]+=q*(px[k+c]-mean[c])}const l=Math.hypot(...n);if(l<1e-6)break;way=n.map(v=>v/l)}
  let lo=use[0],hi=use[0],a=1e9,z=-1e9;for(const k of use){const q=px[k]*way[0]+px[k+1]*way[1]+px[k+2]*way[2];if(q<a){a=q;lo=k}if(q>z){z=q;hi=k}}
  const to=k=>Math.round(px[k]*31/255)<<11|Math.round(px[k+1]*63/255)<<5|Math.round(px[k+2]*31/255);let m=to(hi),n=to(lo)
  if(holes?m>n:m<n)[m,n]=[n,m]
  const C=c565(m),D=c565(n),t=holes||m===n?[C,D,C.map((v,c)=>(v+D[c])/2)]:[C,D,C.map((v,c)=>(2*v+D[c])/3),C.map((v,c)=>(v+2*D[c])/3)];let bits=0
  at.forEach((k,i)=>{let q=3;if(!holes||A[i]>127){let best=1e9;t.forEach((v,j)=>{const e=v.reduce((s,x,c)=>s+(x-px[k+c])**2,0);if(e<best){best=e;q=j}})}bits|=q<<2*i})
  d.setUint16(o,m,true);d.setUint16(o+2,n,true);d.setUint32(o+4,bits>>>0,true);o+=8
 }
}
/** All levels of a picture in its own kind, one after another. */
function levels(px,w,h,p,count){
 const all=[];for(let l=0;l<count;l++){const o=new Uint8Array(p.size(w,h));pack(px,w,h,p.kind,o,0,p.masks);all.push(o);if(w===1&&h===1)break
  const W=Math.max(1,w>>1),H=Math.max(1,h>>1),next=new Uint8Array(4*W*H)
  for(let y=0;y<H;y++)for(let x=0;x<W;x++)for(let c=0;c<4;c++){let s=0;for(const [i,j] of [[0,0],[1,0],[0,1],[1,1]])s+=px[4*(Math.min(h-1,2*y+j)*w+Math.min(w-1,2*x+i))+c];next[4*(y*W+x)+c]=s/4}
  px=next;w=W;h=H}
 return all
}
/** A copy of the file with another picture in place of this one: the same size and kind, all its smaller levels made anew. Every other byte stays. */
export function repaint(b,p,px){
 if(px.length!==4*p.w*p.h)fail('Інший розмір текстури')
 const out=b.slice();let o=p.at+128;for(const l of levels(px,p.w,p.h,p,p.levels)){if(o+l.length>b.length)break;out.set(l,o);o+=l.length}
 return out
}
/** The same picture file with other contents of another size. */
export function repack(b,p,w,h,px){
 const all=levels(px,w,h,p,p.levels>1?32:1),out=new Uint8Array(128+all.reduce((s,l)=>s+l.length,0)),d=new DataView(out.buffer);out.set(b.subarray(p.at,p.at+128))
 d.setUint32(12,h,true);d.setUint32(16,w,true);d.setUint32(20,p.kind==='RGBA'?4*w:all[0].length,true);if(p.levels>1)d.setUint32(28,all.length,true)
 let o=128;for(const l of all){out.set(l,o);o+=l.length}return out
}
/** All that can be shown of a file: the models of its own slots, and its pictures. */
export function open(b){
 if(word(b,0)==='MOD ')return {bytes:b,models:[{slot:0,at:0,...model(b)}],pictures:[]}
 const all=slots(b),models=[];let first=null
 all.forEach(({at,size},slot)=>{if(!size)return;const part=b.subarray(at,at+size);if(size>=64&&word(part,0)==='MOD ')models.push({slot,at,...model(part)});else if(!first){const p=pictures(part);if(p.length)first=p.map(q=>({...q,at:q.at+at}))}})
 if(!models.length)fail('У файлі немає моделей')
 return {bytes:b,models,pictures:first??[]}
}
/** An archive of one file, not squeezed: some places let only a .zip through. */
export function zip(name,b){
 let c=-1;for(const v of b){c^=v;for(let k=0;k<8;k++)c=c>>>1^(c&1?0xedb88320:0)}c=~c>>>0
 const n=new TextEncoder().encode(name),head=(at,tail)=>{const o=new Uint8Array((tail?46:30)+n.length),d=new DataView(o.buffer),q=tail?2:0;d.setUint32(0,tail?0x02014b50:0x04034b50,true);if(tail)d.setUint16(4,20,true);d.setUint16(4+q,20,true);d.setUint16(6+q,2048,true);d.setUint16(12+q,33,true);d.setUint32(14+q,c,true);d.setUint32(18+q,b.length,true);d.setUint32(22+q,b.length,true);d.setUint16(26+q,n.length,true);o.set(n,tail?46:30);return o}
 const first=head(0,false),last=head(0,true),end=new Uint8Array(22),d=new DataView(end.buffer);d.setUint32(0,0x06054b50,true);d.setUint16(8,1,true);d.setUint16(10,1,true);d.setUint32(12,last.length,true);d.setUint32(16,first.length+b.length,true)
 const out=new Uint8Array(first.length+b.length+last.length+22);let at=0;for(const p of [first,b,last,end]){out.set(p,at);at+=p.length}return out
}
