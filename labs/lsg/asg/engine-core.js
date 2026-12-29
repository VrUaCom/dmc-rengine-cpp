// The living body of the engine (src/living.cpp) as WebAssembly. Runs in a worker, and in node for the checks.
const names=['wasm','bones','weights','usual','mould','man']
const LEAN=6 // mm of fat under the skin of the usual man
/** Several files in one: how long each is, then all of them. */
export function join(files){
 const parts=names.map(n=>files[n]),head=new Uint32Array(parts.map(p=>p.length)),out=new Uint8Array(4*names.length+parts.reduce((s,p)=>s+p.length,0));let at=4*names.length
 out.set(new Uint8Array(head.buffer));for(const p of parts){out.set(p,at);at+=p.length}
 return out
}
export function split(bytes){
 const head=new DataView(bytes.buffer,bytes.byteOffset),out={};let at=4*names.length
 names.forEach((n,i)=>{const long=head.getUint32(4*i,true);out[n]=bytes.subarray(at,at+long);at+=long});return out
}
/** other: the points of the skin of the other body, for the man; without them it is the woman of the scan. */
export async function start({wasm,bones,weights,scan,mould,other}){
 let x,words=''
 const memory=()=>new DataView(x.memory.buffer)
 // The engine only ever writes why it stopped.
 const world=new Proxy({fd_write(_,list,n,done){let all=0;for(let i=0;i<n;i++){const at=memory().getUint32(list+8*i,true),long=memory().getUint32(list+8*i+4,true);words+=new TextDecoder().decode(new Uint8Array(x.memory.buffer,at,long));all+=long}memory().setUint32(done,all,true);return 0},
  proc_exit(){throw Error(words)}},{get:(o,k)=>o[k]??(()=>0)})
 const module=await WebAssembly.compile(wasm),needs=Object.fromEntries(WebAssembly.Module.imports(module).map(i=>[i.name,world[i.name]]))
 x=(await WebAssembly.instantiate(module,{wasi_snapshot_preview1:needs})).exports;x._initialize()
 const call=(f,...a)=>{words='';try{return x[f](...a)}catch(e){throw Error(words||e.message)}}
 const put=b=>{const p=call('take',b.length);new Uint8Array(x.memory.buffer).set(b,p);return p}
 const lend=(files,f)=>{const at=files.map(put);try{return f(...at.flatMap((p,i)=>[p,files[i].length]))}finally{at.forEach(p=>call('give',p))}}
 // The memory may grow during a call, so it is looked at afterwards.
 const floats=(f,n)=>{const p=call(f);return new Float32Array(x.memory.buffer,p,n).slice()},ints=(f,n)=>{const p=call(f);return new Uint32Array(x.memory.buffer,p,n).slice()}
 const line=f=>{const p=call(f),b=new Uint8Array(x.memory.buffer,p);return new TextDecoder().decode(b.subarray(0,b.indexOf(0)))}
 lend([new TextEncoder().encode(JSON.stringify({v:Array.from(scan.v),tri:Array.from(scan.tri)})),bones,weights],(...a)=>call('load',...a))
 if(other)lend([mould,new TextEncoder().encode(JSON.stringify({v:Array.from(other)}))],(...a)=>call('cast',...a,LEAN))
 return {
  wake(saved){lend([saved],(...a)=>call('wake_up',...a))},
  /** Packs the body of the genes that are set; takes half a minute. Returns it as bytes for wake(). */
  grow(){call('be_born');const p=call('keep');return new Uint8Array(x.memory.buffer,p,call('kept')).slice()},
  /** What grow() shall make, for an engine that has no body yet. */
  plan(list){call('usual');for(const [id,value] of list)if(!call('gene',id,value))throw Error('no gene '+id)},
  geneNames(){return Object.fromEntries(line('gene_names').trim().split('\n').map(l=>{const [id,name,low,high]=l.split('|');return [name,{id:+id,low:+low,high:+high}]}))},
  meat(){return floats('meat',scan.v.length/3)},
  rest(){return floats('rest_skin',scan.v.length)},
  /** genes: [number, value] each. Returns whether the body still has to be packed for the rest of them. */
  genes(list){call('usual');for(const [id,value] of list)if(!call('gene',id,value))throw Error('no gene '+id);call('change',1);return !!call('differs')},
  /** The skin that show({skin:true}) moves: triangles, and for each point after those of the scan the two it lies between. */
  weave(){return {tri:ints('all_faces',call('face_numbers')),parents:ints('parents',2*(call('all_points')-scan.v.length/3))}},
  /** What moves with each joint: kg and its centre at rest, four numbers for each of the seventy. */
  weights(){return floats('weights',280)},
  /** The standing body at ease: its skin and the fat under it. */
  cover(){const f=this.show({level:1,skin:true,fibres:false});return {skin:f.skin,fat:this.fat()}},
  /** mm of fat under each point of the skin. */
  fat(){const n=call('fat_numbers');return floats('fat_depth',n)},
  swift(){return !!call('swift')},
  pack(){return call('change',0)},
  names(){
   const [a,c]=line('names').split('\n\n')
   return {muscles:a.split('\n').map(l=>{const [name,group,cord,from,to]=l.split('|');return {name,group,cord:cord==='1',from,to}}),bones:c.trim().split('\n').map(l=>l.split('|')[0])}
  },
  bones(count,edge=3.5){return Array.from({length:count},(_,i)=>{const n=call('bone_mesh',i,edge);return {pos:floats('mesh_points',n),tri:ints('mesh_faces',call('mesh_indices'))}})},
  /** Every piece of sinew, once a pose was shown: kind (0 tendon, 1 shared tendon, 2 broad sheet, 3 ligament, 4 ring, 5 web between bundles), ends (2 * muscle, + 1 for the far end), bone, ring. */
  sinews(){return line('sinew_list').split('\n').filter(Boolean).map(l=>{const [kind,ends,bone,ring]=l.split('|');return {kind:+kind,ends:ends.split(',').filter(Boolean).map(Number),bone,ring}})},
  /** pose: 12 numbers for every joint of the rig, or nothing. level: 0 full, 1 reduced, 2 coarse. */
  show({pose=null,depth=0,effort=0,tension=.5,level=1,skin=false,fibres=true}={}){
   const at=pose?put(new Uint8Array(Float32Array.from(pose).buffer)):0
   let n;try{n=call('show',at,depth,effort,tension,level,skin?1:0)}finally{if(at)call('give',at)}
   const sections=call('section_count'),rays=call('ray_count'),count=n/(sections*rays+2)
   return {sections,rays,points:floats('muscle_points',3*n),...(fibres?{ends:floats('fibre_points',6*rays*count),bands:floats('band_points',192*call('band_count'))}:{}),places:floats('bone_places',12*call('bone_count')),skin:floats('skin_points',call('skin_numbers')),
    lengths:Float32Array.from({length:count},(_,m)=>call('muscle_length',m)),volumes:Float32Array.from({length:count},(_,m)=>call('muscle_volume',m))}
  }
 }
}
