// A movement on tape. The engine works out one round of it once; from then on it is only played, smoothly and at next to no cost.
// Kept is only what changes: from frame to frame, and from point to point, in tenths of a mm. What moves little takes little room.

export const FRAMES=24
const MM=.1,TURN=1/16000                                              // of a place, 3 of 4 numbers are turns and the last is mm
const place=j=>j%4===3?MM:TURN
const whole=(v,step)=>{const o=new Int16Array(v.length);for(let i=0;i<o.length;i++)o[i]=Math.max(-32767,Math.min(32767,Math.round(v[i]/step(i))));return o}
const mm=()=>MM
const PARTS=[['points',3],['skin',3],['ends',3],['bands',3],['places',12],['lengths',1]]   // muscles, skin, the ends of the sinews and their rings, bones, how long each muscle is; how many numbers belong together

/** What is kept of a frame of the engine. */
export const note=f=>Object.fromEntries(PARTS.map(([part])=>[part,whole(f[part],part==='places'?place:mm)]))

/** The frame at `moment` (0..1) of a movement that goes round. Between two frames it runs in a curve, through both. */
export function play({frames,plain},moment,to={}){
 const n=frames.length,at=((moment%1)+1)%1*n,k=Math.floor(at)%n,t=at-Math.floor(at),near=[k+n-1,k,k+1,k+2].map(i=>frames[i%n])
 const w=[(-t+2*t*t-t*t*t)/2,(2-5*t*t+3*t*t*t)/2,(t+4*t*t-3*t*t*t)/2,(t*t*t-t*t)/2]
 for(const [part] of PARTS){
  const [a,b,c,d]=near.map(f=>f[part]),o=to[part]?.length===a.length?to[part]:to[part]=new Float32Array(a.length)
  if(part==='places')for(let i=0;i<o.length;i++)o[i]=(w[0]*a[i]+w[1]*b[i]+w[2]*c[i]+w[3]*d[i])*place(i)
  else{const [p,q,r,s]=w.map(x=>x*MM);for(let i=0;i<o.length;i++)o[i]=p*a[i]+q*b[i]+r*c[i]+s*d[i]}
 }
 return Object.assign(to,plain)
}

const through=async(bytes,stream)=>new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(stream)).arrayBuffer())
/** The tape as bytes, for keeping. */
export async function pack({frames,plain}){
 let out=new Uint8Array(1<<20),at=0
 const put=v=>{v=v<0?-2*v-1:2*v;while(v>127){out[at++]=v&127|128;v>>>=7}out[at++]=v}
 for(const [part,wide] of PARTS)for(let k=0;k<frames.length;k++){
  const now=frames[k][part],was=k?frames[k-1][part]:null,size=now.length
  if(out.length<at+3*size){const more=new Uint8Array(2*out.length+3*size);more.set(out);out=more}
  for(let h=0;h<wide;h++)for(let i=h,left=0;i<size;i+=wide){const d=now[i]-(was?was[i]:0);put(d-left);left=d}
 }
 const head=new TextEncoder().encode(JSON.stringify({plain,count:frames.length,sizes:PARTS.map(([p])=>frames[0][p].length)}))
 const all=new Uint8Array(4+head.length+at);new DataView(all.buffer).setUint32(0,head.length,true);all.set(head,4);all.set(out.subarray(0,at),4+head.length)
 return through(all,new CompressionStream('gzip'))
}
export async function unpack(bytes){
 const all=await through(bytes,new DecompressionStream('gzip')),long=new DataView(all.buffer).getUint32(0,true),{plain,count,sizes}=JSON.parse(new TextDecoder().decode(all.subarray(4,4+long)))
 let at=4+long;const get=()=>{let v=0,s=0,b;do{b=all[at++];v|=(b&127)<<s;s+=7}while(b>127);return v&1?-(v+1>>>1):v>>>1}
 const frames=Array.from({length:count},()=>({}))
 PARTS.forEach(([part,wide],p)=>{for(let k=0;k<count;k++){
  const now=frames[k][part]=new Int16Array(sizes[p]),was=k?frames[k-1][part]:null
  for(let h=0;h<wide;h++)for(let i=h,left=0;i<now.length;i+=wide){left+=get();now[i]=left+(was?was[i]:0)}
 }})
 return {frames,plain}
}
