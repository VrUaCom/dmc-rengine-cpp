// What covers the muscles in «Анатомія»: fat, skin and clothes, each as clear as wished, in every pose.
// The clothes press: how far they push the flesh in is found on the standing body, and what lies under them goes in with them.
import * as T from 'three'
import {dress,mannequin} from './wear.js'

/** cut: how the clothes are cut, {cloth,bare,around,cutTo} for the points of the scan, graph: their neighbours. */
export function shell(cut,graph){
 const group=new T.Group(),n=graph.length,see={skin:0,fat:0,cloth:0}
 let weave=null,parents=null,fat=null,all=0,push=null,lift=null
 const sheet=(order,color,more={})=>{
  // First only the depth, then the colour: of a clear sheet no more than its nearest side is seen.
  const g=new T.BufferGeometry(),deep=new T.Mesh(g,new T.MeshBasicMaterial({colorWrite:false,side:T.DoubleSide})),seen=new T.Mesh(g,new T.MeshStandardMaterial({color,transparent:true,depthWrite:false,roughness:.6,side:T.DoubleSide,...more}))
  deep.renderOrder=order;seen.renderOrder=order+1;deep.frustumCulled=seen.frustumCulled=false;group.add(deep,seen)
  return {g,seen,made:[deep.material,seen.material],show(k){deep.visible=seen.visible=k>0;seen.material.opacity=k;deep.renderOrder=k>.98?0:order}}
 }
 const fatty=sheet(10,0xffffff,{vertexColors:true,roughness:.45}),skin=sheet(12,0x56b6ba),cloth=sheet(14,0x3b4a78,{roughness:.85})
 for(const m of cloth.made)m.onBeforeCompile=c=>{
  c.vertexShader='attribute float edge;varying float vEdge;\n'+c.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvEdge=edge;')
  c.fragmentShader='varying float vEdge;\n'+c.fragmentShader.replace('void main() {','void main() {\nif(vEdge<=0.)discard;')
 }
 const normals=(p,tri)=>{const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(p,3));g.setIndex(tri);g.computeVertexNormals();return g.attributes.normal.array}
 // Values at the points of the scan, for the ones between them too.
 const spread=v=>{const out=new Float32Array(all);out.set(v);for(let i=n;i<all;i++)out[i]=(out[parents[2*(i-n)]]+out[parents[2*(i-n)+1]])/2;return out}
 function dressed(){return see.cloth>0&&push}
 return {
  group,see,
  get wanted(){return see.skin>0||see.fat>0||see.cloth>0},
  /** Another body. tri, parents: of its skin; depth: mm of fat; rest: its skin standing at ease. */
  body(threads,depth,rest){
   ({tri:weave,parents}=threads);all=n+parents.length/2;fat=depth.length===all?depth:spread(depth.subarray(0,n));const lies=this.measure(rest)
   const c=new T.Color(),lean=new T.Color(0xe9c08a),rich=new T.Color(0xffe08a),dye=new Float32Array(3*all)
   for(let i=0;i<all;i++){c.copy(lean).lerp(rich,Math.min(1,fat[i]/28)).toArray(dye,3*i)}
   for(const s of [fatty,skin,cloth]){s.g.deleteAttribute('position');s.g.setAttribute('position',new T.BufferAttribute(new Float32Array(3*all),3));s.g.setIndex(new T.BufferAttribute(weave,1))}
   fatty.g.setAttribute('color',new T.BufferAttribute(dye,3))
   this.tailor();return lies
  },
  /** The cut has changed: triangles that reach over its edge are cut along it by the shader. */
  tailor(){if(!weave)return;const e=spread(cut.cloth),idx=[];for(let i=0;i<weave.length;i+=3)if(e[weave[i]]>0||e[weave[i+1]]>0||e[weave[i+2]]>0)idx.push(weave[i],weave[i+1],weave[i+2]);cloth.g.setAttribute('edge',new T.BufferAttribute(e,1));cloth.g.setIndex(new T.BufferAttribute(Uint32Array.from(idx),1))},
  /** How the clothes lie on the standing body: mm off the skin, below 0 where they press it in. */
  measure(rest){
   const coarse=rest.slice(0,3*n),tri=Uint32Array.from(cut.tri),N=normals(coarse,new T.BufferAttribute(tri,1)),laid=coarse.slice()
   dress(laid,N.slice(),cut.cloth,cut.around,graph,45,20,cut.cutTo())
   const off=new Float32Array(n);for(let i=0;i<n;i++)if(cut.cloth[i]>0)for(let k=0;k<3;k++)off[i]+=(laid[3*i+k]-coarse[3*i+k])*N[3*i+k]
   push=spread(off.map(x=>Math.max(-16,Math.min(0,x))));lift=spread(off.map(x=>Math.max(0,Math.min(60,x))))
   return {press:-push.reduce((a,b)=>Math.min(a,b),0),out:lift.reduce((a,b)=>Math.max(a,b),0)}
  },
  dress(){const on=dressed();skin.show(see.skin);fatty.show(see.fat);cloth.show(see.cloth);return on},
  /** points: the skin of the engine in this pose. Returns how far each of its points is pushed in, as three numbers, or nothing without clothes. */
  move(points){
   const p=points.slice(),bare=cut.bare;mannequin(p.subarray(0,3*n),normals(p.slice(0,3*n),new T.BufferAttribute(Uint32Array.from(cut.tri),1)),bare,graph)
   for(let i=n;i<all;i++){const a=parents[2*(i-n)],b=parents[2*(i-n)+1],plain=Math.min(1,Math.max(0,(bare[a]??0)/25,(bare[b]??0)/25));if(plain>0&&a<n&&b<n)for(let k=0;k<3;k++)p[3*i+k]+=plain*((p[3*a+k]+p[3*b+k])/2-p[3*i+k])}
   const N=normals(p,new T.BufferAttribute(weave,1)),on=dressed(),ways=on?new Float32Array(3*all):null
   if(on)for(let i=0;i<all;i++)for(let k=0;k<3;k++){ways[3*i+k]=push[i]*N[3*i+k];p[3*i+k]+=ways[3*i+k]}
   const put=(s,way)=>{const to=s.g.attributes.position,q=to.array;for(let i=0;i<all;i++){const d=way(i);for(let k=0;k<3;k++)q[3*i+k]=p[3*i+k]+d*N[3*i+k]}to.needsUpdate=true;s.g.computeVertexNormals()}
   if(see.skin>0)put(skin,()=>0)
   if(see.fat>0)put(fatty,i=>-Math.min(2,.35*fat[i]))
   if(on)put(cloth,i=>1.8+lift[i])
   return ways
  }}
}
