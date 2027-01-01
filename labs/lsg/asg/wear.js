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
/** What the cloth holds in: from the skin as it grew to the cloth, as far as that lies deeper. hard: 0..1, how firmly the stuff holds. */
export function pressed(position,normal,skin,laid,edge,hard){
 for(let i=0;i<edge.length;i++)if(edge[i]>0){let d=0;for(let k=0;k<3;k++)d+=(laid[3*i+k]-skin[3*i+k])*normal[3*i+k];d=hard*Math.max(-14,Math.min(0,d));for(let k=0;k<3;k++)position[3*i+k]+=d*normal[3*i+k]}
}
/** Under cloth a breast is a plain form: what is smaller than some 15 mm is evened out there. shape: where, 0..1; k: the size of the body. */
export function plainly(position,shape,k=1){
 const ids=[];shape.forEach((s,i)=>{if(s>.02)ids.push(i)});const next=new Float32Array(3*ids.length),reach=(38*k)**2,wide=2*(15*k)**2,crowd=new Float32Array(position.length/3)
 // Points stand close together where the scan has detail; each counts by the skin it stands for.
 for(const i of ids)for(const j of ids)if((position[3*j]-position[3*i])**2+(position[3*j+1]-position[3*i+1])**2+(position[3*j+2]-position[3*i+2])**2<(9*k)**2)crowd[i]++
 ids.forEach((i,n)=>{let x=0,y=0,z=0,w=0;for(const j of ids){const a=position[3*j]-position[3*i],b=position[3*j+1]-position[3*i+1],c=position[3*j+2]-position[3*i+2],d=a*a+b*b+c*c;if(d>reach)continue;const q=Math.exp(-d/wide)/crowd[j];x+=q*a;y+=q*b;z+=q*c;w+=q}const m=Math.min(1,3*shape[i])/w;next[3*n]=m*x;next[3*n+1]=m*y;next[3*n+2]=m*z})
 ids.forEach((i,n)=>{for(let a=0;a<3;a++)position[3*i+a]+=next[3*n+a]})
}
/** Skin well under the cloth is not drawn, and at its edge it is drawn a little deeper: so it never looks through. */
export function hide(material,show){
 material.onBeforeCompile=s=>{
  s.uniforms.suitShown=show
  s.vertexShader='attribute float suit;uniform float suitShown;varying float vSuit;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvSuit=suit;transformed-=objectNormal*suitShown*(6.*smoothstep(-2.,10.,suit)+9.*smoothstep(7.,20.,suit));')
  s.fragmentShader='varying float vSuit;uniform float suitShown;\n'+s.fragmentShader.replace('#include <color_fragment>','if(suitShown>.5&&vSuit>24.)discard;\n#include <color_fragment>')
 }
}
/** How far the cloth is cut to the chest: a little more than half over the breasts, nothing elsewhere. */
export const suitCut=(v,female)=>Float32Array.from({length:v.length/3},(_,i)=>{const x=Math.abs(v[3*i]),y=v[3*i+1];return female&&v[3*i+2]>-60?.6*clip((y-1140)/90)*clip((1420-y)/70)*clip((215-x)/40):0})
