import {BufferAttribute,BufferGeometry,Mesh,MeshStandardMaterial} from 'three'
// A plain training suit over the grown body: a taut film that lies on what stands out and spans what is hollow.
const clip=x=>Math.max(0,Math.min(1,x))
/** mm from p to the line a-b, both ends round. */
function line(p,a,b){
 const d=b.map((x,i)=>x-a[i]),v=p.map((x,i)=>x-a[i]),t=clip((v[0]*d[0]+v[1]*d[1]+v[2]*d[2])/(d[0]**2+d[1]**2+d[2]**2))
 return Math.hypot(...v.map((x,i)=>x-t*d[i]))
}
/** For every vertex, by its place at rest among the joints: mm inside the edge of the suit, below 0 outside it. The man wears shorts. */
export function suitEdge(v,joint,shorts=false){
 const shoulder=joint['l-shoulder'],elbow=joint['l-elbow'],hand=joint['l-finger-3-4'],neck=joint.neck,knee=joint['l-knee']
 return Float32Array.from({length:v.length/3},(_,i)=>{
  const p=[Math.abs(v[3*i]),v[3*i+1],v[3*i+2]]
  const arm=Math.min(line(p,shoulder,elbow)-72,line(p,elbow,hand)-130),throat=line(p,neck,[0,neck[1]+300,neck[2]])-105
  if(shorts)return Math.max(-60,Math.min(60,p[1]-knee[1]-150,joint['l-upper-leg'][1]+88-p[1],arm))
  return Math.max(-60,Math.min(60,p[1]-knee[1]-170,neck[1]-p[1],arm,throat))
 })
}
/** What a mannequin keeps plain once its suit is off: the middle of the pelvis, and the chest of the woman. Everything else is the skin as it grew,
 *  so nothing that the cloth pressed stays pressed. mm inside that place, as above. */
export function plainEdge(v,joint,cloth,man=false){
 const hip=joint['l-upper-leg'],chest=joint['l-shoulder'][1]
 return Float32Array.from(cloth,(d,i)=>{
  const x=Math.abs(v[3*i]),y=v[3*i+1],z=v[3*i+2],groin=Math.min((z>hip[2]-20?58:32)-x,hip[1]+45-y,y-hip[1]+140)
  return Math.max(-60,Math.min(d,Math.max(groin,man?-60:Math.min(z-hip[2]-10,chest+10-y,y-chest+230))))
 })
}
/** 1 on the trunk, where the cloth goes around as one; 0 on the legs, by the place at rest. */
export const suitTrunk=(v,joint)=>Float32Array.from({length:v.length/3},(_,i)=>clip((v[3*i+1]-joint['l-upper-leg'][1]-10)/90))
/** ms until flesh that was held lies as it did. */
export const GRIP=5000
/** What is left of the hold t seconds after the clothes are off: the muscles spring back at once and swing, the print in skin and fat fades slowly. */
export const recover=t=>t*1000>=GRIP?0:.72*Math.exp(-t/.16)*Math.cos(14*t)+.28*Math.exp(-t/1.1)*(1-t*1000/GRIP)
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
export function dress(position,normal,edge,trunk,graph,taut=45,even=20,shape=null){
 // Where the cloth is cut to a form (shape, 0..1) it lies closer to that form: evened, but not spanned from side to side.
 // Below what stands out furthest it hangs free.
 const near=shape&&position.slice();if(near)mannequin(near,normal,edge,graph)
 cover(position,normal,edge,trunk,graph,taut,even)
 if(!near)return
 const top=[0,1].map(side=>{let best=-1;for(let i=0;i<shape.length;i++)if(shape[i]>.3&&near[3*i]<0===!side&&(best<0||near[3*i+2]>near[3*best+2]))best=i;return near[3*best+1]??0})
 let close=shape.map((s,i)=>s*clip(edge[i]/30)*clip((near[3*i+1]-top[near[3*i]<0?0:1]+15)/50))
 for(let pass=0;pass<8;pass++)close=close.map((c,i)=>{if(!shape[i])return 0;let s=0;for(const j of graph[i])s+=close[j];return .5*c+.5*s/graph[i].length})
 for(let i=0;i<edge.length;i++){const k=close[i];if(k>0)for(let a=3*i;a<3*i+3;a++)position[a]+=k*(near[a]-position[a])}
 cover(position,normal,edge,null,graph,0,12)
 iron(position,shape,edge,graph)
}
/** Cloth under tension has no creases: where the ways to the neighbours are bent sharply back it is drawn even, only there. */
function iron(position,shape,edge,graph){
 const ids=[];edge.forEach((d,i)=>{if(d>0&&shape[i]>0)ids.push(i)})
 const bent=new Float32Array(edge.length),next=new Float32Array(3*ids.length)
 for(let pass=0;pass<80;pass++){
  const now=new Float32Array(edge.length);let any=false
  for(const i of ids){
   // The mean of the neighbours lies far from a point only where the cloth is folded over.
   let x=0,y=0,z=0,l=0;for(const j of graph[i]){const a=position[3*j]-position[3*i],b=position[3*j+1]-position[3*i+1],c=position[3*j+2]-position[3*i+2];x+=a;y+=b;z+=c;l+=Math.hypot(a,b,c)}
   if(Math.hypot(x,y,z)>.2*l){now[i]=1;any=true}
  }
  if(!any&&pass>0)break
  for(let ring=0;ring<2;ring++){const was=now.slice();for(const i of ids)if(!was[i])for(const j of graph[i])if(was[j])now[i]=Math.max(now[i],was[j]*.6)}
  for(const i of ids)bent[i]=Math.max(.8*bent[i],now[i])
  ids.forEach((i,n)=>{for(let a=0;a<3;a++){let s=0;for(const j of graph[i])s+=position[3*j+a];next[3*n+a]=position[3*i+a]+.7*bent[i]*(s/graph[i].length-position[3*i+a])}})
  ids.forEach((i,n)=>{for(let a=0;a<3;a++)position[3*i+a]=next[3*n+a]})
 }
}
function cover(position,normal,edge,trunk,graph,taut,even){
 const ids=[];edge.forEach((d,i)=>{if(d>0)ids.push(i)})
 if(trunk)span(position,ids,edge,trunk,graph)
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
/** Without the suit the body is a mannequin: its forms and volume, but no small detail where the suit was. */
export function mannequin(position,normal,edge,graph){
 // Where the points stand close together there is only detail: that skin is drawn flat between its surroundings.
 const ids=[],wide=i=>{let l=0;for(const j of graph[i])l+=Math.hypot(position[3*j]-position[3*i],position[3*j+1]-position[3*i+1],position[3*j+2]-position[3*i+2]);return l/graph[i].length}
 edge.forEach((d,i)=>{if(d>0)ids.push(i)})
 const l=ids.map(wide),usual=l.slice().sort((a,b)=>a-b)[l.length>>1],fine=ids.map((i,n)=>[i,clip(3.2-5*l[n]/usual)*clip(edge[i]/15)]).filter(f=>f[1]>0)
 for(let pass=0;pass<150;pass++)for(const [i,k] of fine)for(let a=0;a<3;a++){let s=0;for(const j of graph[i])s+=position[3*j+a];position[3*i+a]+=k*(s/graph[i].length-position[3*i+a])}
 cover(position,normal,edge,null,graph,0,60)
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
/** The cloth as a clear sheet of its own over the bare body. take() learns how it lies, follow() keeps it so on the moving body. */
export function overlay(body,edge,graph){
 let ids=[];const n=edge.length,lies=new Float32Array(3*n),on=new Int32Array(n),cut=()=>{ids=[];edge.forEach((d,i)=>{if(d>-59)ids.push(i)})};cut()
 const geometry=new BufferGeometry(),place=new BufferAttribute(new Float32Array(3*n),3),normal=new BufferAttribute(new Float32Array(3*n),3)
 geometry.setAttribute('position',place);geometry.setAttribute('normal',normal);geometry.setAttribute('suit',new BufferAttribute(edge,1));geometry.setIndex(body.index)
 const material=new MeshStandardMaterial({color:0xffffff,transparent:true,opacity:.38,depthWrite:false,roughness:.55,polygonOffset:true,polygonOffsetFactor:-6,polygonOffsetUnits:-600});sew(material,{value:1})
 const paint=material.onBeforeCompile;material.onBeforeCompile=s=>{paint(s);s.fragmentShader=s.fragmentShader.replace('#include <color_fragment>','if(vSuit<0.)discard;\n#include <color_fragment>').replace('vec3(.085,.16,.27)','vec3(1.,.55,.16)').replace('vec3(.3,.5,.56)','vec3(1.,.9,.7)')}
 const mesh=new Mesh(geometry,material);mesh.frustumCulled=false;mesh.renderOrder=4;mesh.visible=false
 // At a point of the body: out of the skin, along it to a neighbour, and across.
 const F=new Float32Array(9)
 function frame(i){
  const p=body.attributes.position.array,N=body.attributes.normal.array,j=3*graph[i][0],q=3*i
  let x=N[q],y=N[q+1],z=N[q+2],a=p[j]-p[q],b=p[j+1]-p[q+1],c=p[j+2]-p[q+2];const d=a*x+b*y+c*z;a-=d*x;b-=d*y;c-=d*z;const l=Math.hypot(a,b,c)||1;a/=l;b/=l;c/=l
  F[0]=x;F[1]=y;F[2]=z;F[3]=a;F[4]=b;F[5]=c;F[6]=y*c-z*b;F[7]=z*a-x*c;F[8]=x*b-y*a
 }
 return {mesh,cut(){cut();geometry.attributes.suit.needsUpdate=true},
  // Each point of the cloth goes with the point of the body nearest to it, so the gap is the true one.
  take(cloth){
   const p=body.attributes.position.array;let out=0,press=0
   for(const i of ids){
    const x=cloth[3*i],y=cloth[3*i+1],z=cloth[3*i+2];let best=Infinity
    for(const j of ids){const a=p[3*j]-x,b=p[3*j+1]-y,c=p[3*j+2]-z,d=a*a+b*b+c*c;if(d<best){best=d;on[i]=j}}
    const q=3*on[i],a=x-p[q],b=y-p[q+1],c=z-p[q+2];frame(on[i])
    for(let k=0;k<3;k++)lies[3*i+k]=a*F[3*k]+b*F[3*k+1]+c*F[3*k+2]
    if(edge[i]>0){out=Math.max(out,lies[3*i]);press=Math.max(press,-lies[3*i])}
   }
   return {out,press}
  },
  follow(){
   if(!mesh.visible)return
   const p=body.attributes.position.array,x=place.array
   // Where the cloth presses the body in it is drawn right on the skin, or the skin would hide it.
   for(const i of ids){const q=3*on[i],h=Math.max(2.5,lies[3*i]);frame(on[i]);for(let a=0;a<3;a++)x[3*i+a]=p[q+a]+h*F[a]+lies[3*i+1]*F[3+a]+lies[3*i+2]*F[6+a]}
   place.needsUpdate=true;geometry.computeVertexNormals()
  }}
}
/** How far the cloth is cut to the chest: a little more than half over the breasts, nothing elsewhere. */
export const suitCut=(v,female)=>Float32Array.from({length:v.length/3},(_,i)=>{const x=Math.abs(v[3*i]),y=v[3*i+1];return female&&v[3*i+2]>-60?.6*clip((y-1140)/90)*clip((1420-y)/70)*clip((215-x)/40):0})
