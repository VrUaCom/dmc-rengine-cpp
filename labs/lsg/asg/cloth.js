// Clothes as cloth. The engine (src/garment.cpp) cuts them out of the skin; from then on they hang, stretch, fold and lag behind on their own,
// and the body only holds them up. Runs here, between two pictures.
import {BufferAttribute,BufferGeometry} from 'three'
import wasm from './native/cloth.wasm'

/** What clothes are made of. ease: mm of room, snug: sewn that much smaller, weight kg/m2, stretch and bend N/m, friction 0..1,
 *  free: the legs hang open, press: how hard it holds the flesh in, 1 as a training suit. */
export const FABRICS={
 tight:{name:'Обтислий трикотаж',ease:0,snug:.05,weight:.2,stretch:260,bend:.8,friction:.55,press:1},
 cotton:{name:'Бавовна',ease:9,snug:0,weight:.24,stretch:700,bend:6,friction:.4,free:true,press:.35},
 loose:{name:'Вільний крій',ease:24,snug:0,weight:.2,stretch:700,bend:3,friction:.3,free:true,press:.1}}

const middle=v=>{let low=Infinity,high=-Infinity;for(let i=1;i<v.length;i+=3){low=Math.min(low,v[i]);high=Math.max(high,v[i])}return (low+high)/2}
/** tri: the skin. One garment at a time; wear() throws where it cannot be cut. */
export function clothing(tri,code=wasm){
 let x,words='',at=0,n=0,count=0,shown=false
 const world=new Proxy({fd_write(_,list,k,done){const m=new DataView(x.memory.buffer);let all=0;for(let i=0;i<k;i++){const p=m.getUint32(list+8*i,true),long=m.getUint32(list+8*i+4,true);words+=new TextDecoder().decode(new Uint8Array(x.memory.buffer,p,long));all+=long}m.setUint32(done,all,true);return 0},
  proc_exit(){throw Error(words)}},{get:(o,k)=>o[k]??(()=>0)})
 const start=()=>{const module=new WebAssembly.Module(code);x=new WebAssembly.Instance(module,{wasi_snapshot_preview1:Object.fromEntries(WebAssembly.Module.imports(module).map(i=>[i.name,world[i.name]]))}).exports;x._initialize();at=0}
 const put=(p,v)=>{new Uint8Array(x.memory.buffer).set(new Uint8Array(v.buffer,v.byteOffset,v.byteLength),p);return p},lend=v=>put(x.take(v.byteLength),v)
 return {
  /** skin: the standing body; form: what the cloth is cut to; inside: mm within its edge; openings: edges it has. */
  wear(skin,form,inside,openings,fabric,fine=true){
   words='';shown=false;n=skin.length/3
   try{
    if(!x)start();else if(at)x.give(at)
    at=lend(skin);const more=[form,inside,Int32Array.from(tri)].map(lend),{ease,snug,weight,stretch,bend,friction,free}=fabric
    count=x.cut(at,more[0],more[1],n,more[2],tri.length/3,openings,ease,snug,weight,stretch,bend,friction,free?middle(skin):-1e9,fine?1:0);more.forEach(p=>x.give(p));shown=true
   }catch(e){x=null;throw Error(words||e.message)}
   return new Uint32Array(x.memory.buffer,x.faces(),x.face_numbers()).slice()
  },
  /** The skin as it is now, dt seconds later. The first time it is put on. */
  step(skin,dt){put(at,skin.length===3*n?skin:skin.subarray(0,3*n));x.step(at,n,dt)},
  /** For drawing, good until the next call. */
  points:()=>new Float32Array(x.memory.buffer,x.points(),3*count),
  depths:()=>new Float32Array(x.memory.buffer,x.depths(),count),
  normals:()=>new Float32Array(x.memory.buffer,x.outward(),3*count),
  get count(){return count},get worn(){return shown},
  /** How far it stands off the body, mm, and how much its threads are drawn out at most. */
  fit:()=>({away:x.away(),drawn:x.drawn()})
 }
}

const LONG=10 // ms
/** A garment to draw. It is put on the standing body, then goes with the body as it moves, and hangs on for a while when that stands still. */
export function outfit(tri,code=wasm){
 const cloth=clothing(tri,code),geometry=new BufferGeometry();let made=null,plan=null,timer=0,last=0,was=null,quiet=0,calm=true,fine=true
 const same=(a,b)=>a.length===b.length&&a.every((x,i)=>x===b[i])
 const show=()=>{const p=geometry.attributes.position;p.array.set(cloth.points());geometry.attributes.normal.array.set(cloth.normals());p.needsUpdate=geometry.attributes.normal.needsUpdate=true}
 function sew(){
  clearTimeout(timer);timer=0;const o=plan;made=o
  let faces=cloth.wear(o.skin,o.form,o.inside,o.openings,o.fabric,fine);cloth.step(o.skin,1/60)
  // A picture has 16 ms. Where this takes too much of them the cloth has a quarter of the points from now on.
  if(fine){const took=[0,1,2].map(()=>{const t=performance.now();cloth.step(o.skin,1/60);return performance.now()-t});if(Math.min(...took)>LONG){fine=false;faces=cloth.wear(o.skin,o.form,o.inside,o.openings,o.fabric,false);cloth.step(o.skin,1/60)}}
  for(const [name,wide] of [['position',3],['normal',3]])geometry.setAttribute(name,new BufferAttribute(new Float32Array(wide*cloth.count),wide))
  geometry.setAttribute('hem',new BufferAttribute(cloth.depths().slice(),1));geometry.setIndex(new BufferAttribute(faces,1))
  was=o.skin.slice();quiet=0;calm=false;last=performance.now();show()
 }
 return {geometry,
  /** What is to be worn. While somebody pulls at the body the old one stretches over it, and a new one is sewn when that is over. */
  plan(o,done=()=>{}){
   if(made&&made.openings===o.openings&&made.fabric===o.fabric&&same(made.skin,o.skin)&&same(made.inside,o.inside)){plan=made;clearTimeout(timer);timer=0;return}
   const soon=made&&cloth.worn&&made.openings===o.openings&&made.fabric===o.fabric;plan=o;clearTimeout(timer)
   if(soon)timer=setTimeout(()=>{sew();done()},260);else sew()
  },
  /** The body as it is now. Returns whether the cloth moved. time: how fast time goes. */
  follow(skin,time=1){
   if(!cloth.worn)return false
   const now=performance.now();if(now-last<4)return false
   const dt=Math.min(1/30,(now-last)/1000)*time;last=now
   let far=0;for(let i=0;i<was.length;i++){const d=Math.abs(skin[i]-was[i]);if(d>far)far=d}
   if(far<.01&&calm)return false
   // A leap from one pose to another is taken in steps, or the cloth would be left behind in the body.
   const steps=Math.min(10,Math.max(1,Math.ceil(far/45)))
   if(steps===1)cloth.step(skin,dt)
   else{const from=was,mid=new Float32Array(from.length);for(let k=1;k<=steps;k++){const t=k/steps;for(let i=0;i<mid.length;i++)mid[i]=from[i]+(skin[i]-from[i])*t;cloth.step(mid,Math.max(dt,1/60))}}
   was=skin.slice(0,was.length)
   const old=geometry.attributes.position.array,p=cloth.points();let moves=0;for(let i=0;i<p.length;i++){const d=Math.abs(p[i]-old[i]);if(d>moves)moves=d}
   quiet=far<.01?quiet+dt:0;calm=quiet>.3&&moves<.15||quiet>3
   show();return true
  },
  get calm(){return calm},get worn(){return cloth.worn},fit:()=>cloth.fit()
 }
}
/** How it is drawn: woven stuff with a hem that is turned in and stitched. */
export function weave(material){
 material.onBeforeCompile=s=>{
  s.vertexShader='attribute float hem;varying float vHem;varying vec3 vWoven;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvHem=hem;vWoven=position;')
  s.fragmentShader='varying float vHem;varying vec3 vWoven;\n'+s.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
   float px=clamp(fwidth(vHem),.001,3.),seam=1.-smoothstep(0.,1.2+px,abs(vHem-11.));
   diffuseColor.rgb*=1.+.22*(1.-smoothstep(10.,11.+px,vHem))-.45*seam/(1.+.5*px);
   float grain=sin(vWoven.y*2.1+vWoven.x*1.7)*sin(vWoven.y*2.1-vWoven.x*1.7);diffuseColor.rgb*=1.+.07*grain*(1.-smoothstep(.6,1.6,fwidth(vWoven.y)+fwidth(vWoven.x)));`)
 }
 return material
}
