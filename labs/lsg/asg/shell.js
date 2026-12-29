// What covers the muscles in «Анатомія»: fat, skin and clothes, each as clear as wished, in every pose.
// The clothes press: how far they push the flesh in is found on the standing body, and what lies under them goes in with them.
import * as T from 'three'
import {dress,mannequin,recover,GRIP} from './wear.js'

/** Fat tells two things by its colour: how thick it is by how strong the colour is, and how springy it is by its tone, from the yellow
 *  of soft fat to the red orange of firm fat. mm of fat; firm: 1 as usual, .4 soft, 2.5 firm. */
const PALE=new T.Color(0xf4eee4),TONES=[0xffd400,0xffa51f,0xff7433].map(c=>new T.Color(c))
export function fatColour(mm,firm,to=new T.Color()){
 const t=Math.min(1,Math.max(0,.4+.45*Math.log2(firm)))*2,k=Math.min(1,Math.floor(t))
 to.copy(TONES[k]).lerp(TONES[k+1],t-k)
 return to.lerp(PALE,Math.exp(-mm/12))
}

/** cut: how the clothes are cut, {cloth,bare,around,cutTo} for the points of the scan, graph: their neighbours. */
export function shell(cut,graph){
 const group=new T.Group(),n=graph.length,see={skin:0,fat:0,cloth:0}
 let weave=null,sides=null,parents=null,fat=null,all=0,push=null,lift=null,worth=null,plain=null,since=0,held=0,worn=false
 // How hard the clothes hold the flesh now: 0..1, a little under 0 while it swings back.
 const grip=()=>{const t=(performance.now()-since)/1000;return worn?1-(1-held)*Math.exp(-t/.12):held*recover(t)}
 const sheet=(order,color,more={},near=4)=>{
  // First only the depth, then the colour: of a clear sheet no more than its nearest side is seen. Both are drawn as clear things, from the
  // inside out: solid ones all come first, and then the depth of the clothes would hide the fat and the skin under them.
  const g=new T.BufferGeometry(),deep=new T.Mesh(g,new T.MeshBasicMaterial({colorWrite:false,transparent:true,side:T.DoubleSide})),seen=new T.Mesh(g,new T.MeshStandardMaterial({color,transparent:true,depthWrite:false,roughness:.6,side:T.DoubleSide,...more}))
  // The flesh ends 1 mm under the fat, but between two points of either a flat triangle can reach over: a sheet is drawn some mm nearer than it lies, the outer ones more.
  for(const m of [deep.material,seen.material]){m.polygonOffset=true;m.polygonOffsetFactor=0;m.polygonOffsetUnits=-Math.round(near/7000*2**24)}
  deep.renderOrder=order;seen.renderOrder=order+1;deep.frustumCulled=seen.frustumCulled=false;group.add(deep,seen)
  return {g,seen,made:[deep.material,seen.material],show(k){deep.visible=seen.visible=k>0;seen.material.opacity=k;deep.renderOrder=k>.98?0:order}}
 }
 const fatty=sheet(10,0xffffff,{vertexColors:true,roughness:.45}),skin=sheet(12,0x56b6ba,{},5),cloth=sheet(14,0x3b4a78,{roughness:.85},9)
 for(const m of cloth.made)m.onBeforeCompile=c=>{
  c.vertexShader='attribute float edge;varying float vEdge;\n'+c.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvEdge=edge;')
  c.fragmentShader='varying float vEdge;\n'+c.fragmentShader.replace('void main() {','void main() {\nif(vEdge<=0.)discard;')
 }
 const normals=(p,tri)=>{const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(p,3));g.setIndex(tri);g.computeVertexNormals();return g.attributes.normal.array}
 // Which way a sheet leaves the skin. In a crease the neighbours look against each other, and each point going its own way would tear the sheet:
 // there they go the way they share, and where they share none they stay.
 const ways=N=>{let a=N.slice(),b=new Float32Array(a.length);const {first,next}=sides
  for(let pass=0;pass<6;pass++){for(let i=0;i<all;i++){let x=2*a[3*i],y=2*a[3*i+1],z=2*a[3*i+2];const c=first[i+1]-first[i]+2;for(let e=first[i];e<first[i+1];e++){const j=3*next[e];x+=a[j];y+=a[j+1];z+=a[j+2]}b[3*i]=x/c;b[3*i+1]=y/c;b[3*i+2]=z/c}[a,b]=[b,a]}
  // On a plain rounding the mean is only a little shorter than 1: that is no crease.
  for(let i=0;i<a.length;i+=3){const l=Math.hypot(a[i],a[i+1],a[i+2])||1,k=Math.min(1,(l/.85)**2)/l;a[i]*=k;a[i+1]*=k;a[i+2]*=k}
  return a}
 // Values at the points of the scan, for the ones between them too.
 const spread=v=>{const out=new Float32Array(all);out.set(v);for(let i=n;i<all;i++)out[i]=(out[parents[2*(i-n)]]+out[parents[2*(i-n)+1]])/2;return out}
 function dressed(){const on=see.cloth>0;if(on!==worn){held=Math.max(0,grip());worn=on;since=performance.now()}return on&&push}
 const under=i=>Math.min(2,.35*fat[i])
 return {
  group,see,
  get wanted(){return see.skin>0||see.fat>0||see.cloth>0},
  /** Another body. tri, parents: of its skin; depth: mm of fat; firm: how springy it is at the points of the scan; rest: its skin standing at ease. */
  body(threads,depth,rest,firm){
   ({tri:weave,parents}=threads);all=n+parents.length/2;sides=edges(weave,all);fat=depth.length===all?depth:spread(depth.subarray(0,n));const lies=this.measure(rest)
   const c=new T.Color(),hard=spread(firm),dye=new Float32Array(3*all)
   for(let i=0;i<all;i++)fatColour(fat[i],hard[i],c).toArray(dye,3*i)
   for(const s of [fatty,skin,cloth]){s.g.deleteAttribute('position');s.g.setAttribute('position',new T.BufferAttribute(new Float32Array(3*all),3));s.g.setIndex(new T.BufferAttribute(weave,1))}
   fatty.g.setAttribute('color',new T.BufferAttribute(dye,3))
   this.tailor();return lies
  },
  /** The cut has changed: triangles that reach over its edge are cut along it by the shader. */
  tailor(){if(!weave)return;const e=worth=spread(cut.cloth),idx=[];for(let i=0;i<weave.length;i+=3)if(e[weave[i]]>0||e[weave[i+1]]>0||e[weave[i+2]]>0)idx.push(weave[i],weave[i+1],weave[i+2]);cloth.g.setAttribute('edge',new T.BufferAttribute(e,1));cloth.g.setIndex(new T.BufferAttribute(Uint32Array.from(idx),1))},
  /** How the clothes lie on the standing body: mm off the skin, below 0 where they press it in. */
  measure(rest){
   // The plain places of the mannequin are found here too, once and on the standing body. In a pose they go with their skin, so a fold stays a fold.
   const coarse=rest.slice(0,3*n),tri=Uint32Array.from(cut.tri),N=normals(coarse,new T.BufferAttribute(tri,1)),laid=coarse.slice()
   dress(laid,N.slice(),cut.cloth,cut.around,graph,45,20,cut.cutTo())
   const off=new Float32Array(n);for(let i=0;i<n;i++)if(cut.cloth[i]>0)for(let k=0;k<3;k++)off[i]+=(laid[3*i+k]-coarse[3*i+k])*N[3*i+k]
   push=spread(off.map(x=>Math.max(-16,Math.min(0,x))));lift=spread(off.map(x=>Math.max(0,Math.min(60,x))))
   const even=coarse.slice();mannequin(even,N.slice(),cut.bare,graph);const flat=new Float32Array(n);for(let i=0;i<n;i++)for(let k=0;k<3;k++)flat[i]+=(even[3*i+k]-coarse[3*i+k])*N[3*i+k]
   plain=spread(flat.map(x=>Math.max(-14,Math.min(6,x))))
   return {press:-push.reduce((a,b)=>Math.min(a,b),0),out:lift.reduce((a,b)=>Math.max(a,b),0)}
  },
  dress(){const on=dressed();skin.show(see.skin);fatty.show(see.fat);cloth.show(see.cloth);return on},
  /** Whether the flesh still moves after the clothes went on or off. */
  get settling(){dressed();return !!push&&performance.now()-since<(worn?500:GRIP)},
  get grip(){dressed();return grip()},
  get sides(){return sides},
  get ready(){return !!plain},
  /** points: the skin of the engine in this pose. Returns how the skin lies now and which way it looks there: the flesh has to stay below it. */
  move(points){
   const p=points.slice(),N=normals(points,new T.BufferAttribute(weave,1)).slice(),on=dressed(),hold=push?grip():0,W=ways(N)
   // So is the depth: from one side of a crease to the other it goes over in steps.
   let deep=new Float32Array(all);for(let i=0;i<all;i++)deep[i]=plain[i]+hold*push[i]
   const {first,next}=sides;for(let pass=0;pass<8;pass++){const was=deep.slice();for(let i=0;i<all;i++){const k=1-Math.hypot(W[3*i],W[3*i+1],W[3*i+2]);if(k<.02)continue;let m=0;for(let e=first[i];e<first[i+1];e++)m+=was[next[e]];deep[i]+=Math.min(1,3*k)*(m/(first[i+1]-first[i])-was[i])}}
   for(let i=0;i<all;i++){const d=deep[i];for(let k=0;k<3;k++)p[3*i+k]+=d*W[3*i+k]}
   const put=(s,way,span)=>{const to=s.g.attributes.position,q=to.array;for(let i=0;i<all;i++){const d=way(i);for(let k=0;k<3;k++)q[3*i+k]=p[3*i+k]+d*W[3*i+k]}span?.(q);to.needsUpdate=true;s.g.computeVertexNormals()}
   if(see.skin>0)put(skin,()=>0)
   if(see.fat>0)put(fatty,i=>-under(i))
   if(on)put(cloth,i=>1.8+lift[i],q=>{
    // Cloth does not go down into a crease: there it is a sheet drawn tight between its two sides.
    let over=new Uint8Array(all);for(let i=0;i<all;i++)over[i]=worth[i]>-5&&Math.hypot(W[3*i],W[3*i+1],W[3*i+2])<.9?1:0
    for(let ring=0;ring<3;ring++){const was=over.slice();for(let i=0;i<all;i++)if(was[i])for(let e=first[i];e<first[i+1];e++)over[next[e]]=1}
    const ids=[];over.forEach((o,i)=>{if(o&&worth[i]>-5)ids.push(i)})
    for(let pass=0;pass<80;pass++){if(pass&1)ids.reverse();for(const i of ids){const c=first[i+1]-first[i];for(let k=0;k<3;k++){let m=0;for(let e=first[i];e<first[i+1];e++)m+=q[3*next[e]+k];q[3*i+k]=m/c}}}
   })
   return {skin:p,normal:N,from:points}
  },
  /** mm below the skin where fat begins, and what lies under both begins a little deeper. */
  under
 }
}

/** The nearest point of the skin s for each point of p (times k, moved up by low and to the front by far), and how much of the way of the skin reaches it. */
export function nearest(p,s,k,low,far){
 const n=p.length/3,cell=30,grid=new Map(),at=new Uint32Array(n),part=new Float32Array(n),key=(x,y,z)=>(x+500)*1e6+(y+500)*1e3+z+500
 for(let i=0;i<s.length;i+=3){const c=key(Math.floor(s[i]/cell),Math.floor(s[i+1]/cell),Math.floor(s[i+2]/cell)),b=grid.get(c);if(b)b.push(i/3);else grid.set(c,[i/3])}
 for(let i=0;i<n;i++){
  const x=p[3*i]*k,y=p[3*i+1]*k+low,z=p[3*i+2]*k+far,a=Math.floor(x/cell),b=Math.floor(y/cell),c=Math.floor(z/cell);let best=Infinity,id=0
  for(let r=1;r<=4&&best>((r-1)*cell)**2;r++)for(let u=-r;u<=r;u++)for(let v=-r;v<=r;v++)for(let w=-r;w<=r;w++){
   if(r>1&&Math.max(Math.abs(u),Math.abs(v),Math.abs(w))<r)continue
   for(const j of grid.get(key(a+u,b+v,c+w))??[]){const d=(s[3*j]-x)**2+(s[3*j+1]-y)**2+(s[3*j+2]-z)**2;if(d<best){best=d;id=j}}
  }
  at[i]=id;part[i]=best===Infinity?0:Math.exp(-Math.sqrt(best)/60)     // what lies deep moves less
 }
 return {at,part}
}
/** Flesh goes with the skin over it, and none of it comes out of the fat. p: where it will be, raw: where the engine has it. In a pose it slides
 *  under the skin, so from the point that was over it at rest the way goes on to the nearest one now; edges: the neighbours of each point. */
export function tuck(p,raw,{skin:s,normal:N,from},{at,part},under,{first,next}){
 p.set(raw)
 const far=(q,j)=>(p[q]-s[j])**2+(p[q+1]-s[j+1])**2+(p[q+2]-s[j+2])**2
 for(let i=0;i<at.length;i++){
  let v=at[i],j=3*v;const q=3*i;for(let h=0;h<3;h++)p[q+h]+=(s[j+h]-from[j+h])*part[i]
  let d=far(q,j);if(d>3600)continue
  for(let step=0;step<10;step++){let best=v;for(let e=first[v];e<first[v+1];e++){const c=far(q,3*next[e]);if(c<d){d=c;best=next[e]}}if(best===v)break;v=best}
  if(d>900)continue
  // Deep enough for every side the skin has here, or a flat muscle would look out between the points of a crease.
  for(let turn=0;turn<2;turn++){
   let most=0,way=-1
   const ask=w=>{const k=3*w,out=(p[q]-s[k])*N[k]+(p[q+1]-s[k+1])*N[k+1]+(p[q+2]-s[k+2])*N[k+2]+under(w)+1;if(out>most){most=out;way=k}}
   ask(v);for(let e=first[v];e<first[v+1];e++){const k=3*next[e],o=3*v;if(N[k]*N[o]+N[k+1]*N[o+1]+N[k+2]*N[o+2]>.5)ask(next[e])}
   if(way<0||most>25)break
   for(let h=0;h<3;h++)p[q+h]-=most*N[way+h]
  }
 }
}
/** The neighbours of each point of a skin of `n` points. */
export function edges(tri,n){
 const all=new Set();for(let i=0;i<tri.length;i+=3)for(let k=0;k<3;k++){const a=tri[i+k],b=tri[i+(k+1)%3];all.add(a*n+b);all.add(b*n+a)}
 const list=Float64Array.from(all).sort(),first=new Uint32Array(n+1),next=new Uint32Array(list.length)
 list.forEach((x,i)=>{next[i]=x%n;first[Math.floor(x/n)+1]++});for(let i=0;i<n;i++)first[i+1]+=first[i]
 return {first,next}
}
