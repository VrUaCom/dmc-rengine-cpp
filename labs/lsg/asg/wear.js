// A plain training suit over the grown body: a taut film that lies on what stands out and spans what is hollow.
const clip=x=>Math.max(0,Math.min(1,x))
/** mm from p to the line a-b, both ends round. */
function line(p,a,b){
 const d=b.map((x,i)=>x-a[i]),v=p.map((x,i)=>x-a[i]),t=clip((v[0]*d[0]+v[1]*d[1]+v[2]*d[2])/(d[0]**2+d[1]**2+d[2]**2))
 return Math.hypot(...v.map((x,i)=>x-t*d[i]))
}
/** For every vertex, by its place at rest among the joints: mm inside the edge of the suit, below 0 outside it. */
export function suitEdge(v,joint){
 const shoulder=joint['l-shoulder'],elbow=joint['l-elbow'],hand=joint['l-finger-3-4'],neck=joint.neck,knee=joint['l-knee']
 return Float32Array.from({length:v.length/3},(_,i)=>{
  const p=[Math.abs(v[3*i]),v[3*i+1],v[3*i+2]]
  const arm=Math.min(line(p,shoulder,elbow)-72,line(p,elbow,hand)-130),throat=line(p,neck,[0,neck[1]+300,neck[2]])-105
  return Math.max(-60,Math.min(60,p[1]-knee[1]-170,neck[1]-p[1],arm,throat))
 })
}
/** 1 on the trunk, where the cloth goes around as one; 0 on the legs, by the place at rest. */
export const suitTrunk=(v,joint)=>Float32Array.from({length:v.length/3},(_,i)=>clip((v[3*i+1]-joint['l-upper-leg'][1]-10)/90))
const turns=72,tall=12,slope=.45
/** Around the trunk cloth never follows a hollow: each level is its convex outline, and below a rise it comes back slowly.
 *  All points of the trunk then lie on that outline, which is evened first, so nothing small shows through. */
function span(position,ids,edge,trunk,graph){
 const on=ids.filter(i=>trunk[i]>0);if(!on.length)return
 let low=Infinity,high=-Infinity,z=0
 for(const i of on){low=Math.min(low,position[3*i+1]);high=Math.max(high,position[3*i+1]);z+=position[3*i+2]/on.length}
 const levels=Math.ceil((high-low)/tall)+2,far=Array.from({length:levels},()=>new Float32Array(turns).fill(-Infinity))
 const angle=Array.from({length:turns},(_,k)=>[Math.cos(2*Math.PI*k/turns),Math.sin(2*Math.PI*k/turns)])
 for(const i of on){const l=Math.floor((position[3*i+1]-low)/tall);for(let k=0;k<turns;k++){const d=position[3*i]*angle[k][0]+(position[3*i+2]-z)*angle[k][1];for(const m of [l,l+1])far[m][k]=Math.max(far[m][k],d)}}
 const reach=far.map(f=>Float32Array.from({length:turns},(_,k)=>{let r=Infinity;for(let q=-turns/6;q<=turns/6;q++){const h=f[(k+q+turns)%turns];r=Math.min(r,h/Math.cos(2*Math.PI*q/turns))}return Number.isFinite(r)?r:0}))
 for(let l=1;l<levels;l++)for(let k=0;k<turns;k++)reach[l][k]=Math.max(reach[l][k],reach[l-1][k]-tall)
 for(let l=levels-2;l>=0;l--)for(let k=0;k<turns;k++)reach[l][k]=Math.max(reach[l][k],reach[l+1][k]-tall*slope)
 for(let pass=0;pass<30;pass++){
  const was=reach.map(r=>r.slice())
  for(let l=0;l<levels;l++)for(let k=0;k<turns;k++)reach[l][k]=(4*was[l][k]+2*was[l][(k+1)%turns]+2*was[l][(k+turns-1)%turns]+was[Math.max(0,l-1)][k]+was[Math.min(levels-1,l+1)][k])/10
 }
 const next=new Float32Array(3*on.length)
 const lay=()=>{for(const i of on){
  const x=position[3*i],w=position[3*i+2]-z,r=Math.hypot(x,w);if(r<1)continue
  const a=(Math.atan2(w,x)/(2*Math.PI)*turns+turns)%turns,h=Math.max(0,Math.min(levels-1.01,(position[3*i+1]-low)/tall)),k=Math.floor(a)%turns,l=Math.floor(h),s=a-Math.floor(a),t=h-l
  const at=m=>reach[m][k]*(1-s)+reach[m][(k+1)%turns]*s,out=1+trunk[i]*clip((edge[i]-10)/40)*(at(l)*(1-t)+at(l+1)*t-r)/r
  position[3*i]=x*out;position[3*i+2]=z+w*out
 }}
 // Skin that was folded under a rise lies open under the cloth.
 lay()
 for(let round=0;round<30;round++){
  on.forEach((i,n)=>{const k=.7*trunk[i]*clip((edge[i]-10)/40);for(let a=0;a<3;a++){let sum=0;for(const j of graph[i])sum+=position[3*j+a];next[3*n+a]=position[3*i+a]+k*(sum/graph[i].length-position[3*i+a])}})
  on.forEach((i,n)=>{for(let a=0;a<3;a++)position[3*i+a]=next[3*n+a]})
  if(round%3===2)lay()
 }
}
/** Puts the points under the suit where the cloth is: around the trunk first, then as a film over the hollows, then evened without loss of volume. */
export function dress(position,normal,edge,trunk,graph,taut=45,even=20){
 const ids=[];edge.forEach((d,i)=>{if(d>0)ids.push(i)})
 span(position,ids,edge,trunk,graph)
 const next=new Float32Array(3*ids.length)
 for(let pass=0;pass<taut+2*even;pass++){
  const film=pass<taut,step=film?.8:(pass-taut)%2?-.63:.6
  for(let n=0;n<ids.length;n++){
   const i=3*ids[n],near=graph[ids[n]],k=step*clip(edge[ids[n]]/25);let x=0,y=0,z=0
   for(const j of near){x+=position[3*j];y+=position[3*j+1];z+=position[3*j+2]}
   x=x/near.length-position[i];y=y/near.length-position[i+1];z=z/near.length-position[i+2]
   if(film){const out=Math.max(0,x*normal[i]+y*normal[i+1]+z*normal[i+2]);x=out*normal[i];y=out*normal[i+1];z=out*normal[i+2]}
   next[3*n]=position[i]+k*x;next[3*n+1]=position[i+1]+k*y;next[3*n+2]=position[i+2]+k*z
  }
  for(let n=0;n<ids.length;n++)for(let a=0;a<3;a++)position[3*ids[n]+a]=next[3*n+a]
 }
}
/** Draws the suit in the pixel, so that its edge is a clean line and not a blur over a triangle. */
export function sew(material,show){
 material.onBeforeCompile=s=>{
  s.uniforms.suitShown=show
  s.vertexShader='attribute float suit;varying float vSuit;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvSuit=suit;')
  s.fragmentShader='varying float vSuit;uniform float suitShown;\n'+s.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
   float w=max(fwidth(vSuit),.001),cloth=suitShown*smoothstep(-w,w,vSuit),hem=cloth*(1.-smoothstep(5.-w,5.+w,vSuit));
   diffuseColor.rgb=mix(mix(diffuseColor.rgb,vec3(.085,.16,.27),cloth),vec3(.3,.5,.56),hem);`)
 }
}
