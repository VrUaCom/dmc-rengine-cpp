import male from './male.json'
import ada from './ada.json'
import {muscleGroups} from './atlas.js'
import {busted,forms,formGenes,sheet,walled} from './form.js'
export const ranges=[
 ['height','Зріст',145,210,171,' см'],
 ['pelvis','Ширина таза',80,125,100,'%'],
 ['legs','Пропорція ніг',90,110,100,'%'],
 ['arms','Довжина рук',85,115,100,'%'],
 ['width','Ширина грудної клітки',82,125,100,'%'],
 ['depth','Глибина грудної клітки',80,130,100,'%'],
 ['thick','Товщина кісток',75,130,100,'%'],
 ['density','Відносна щільність',65,140,100,'%'],
 ['fat','Підшкірний жир · усе тіло',0,100,20,'%','fat'],
 ['inner','Внутрішній жир · живіт',0,100,0,'%','fat'],
 ...muscleGroups.map(([id,name])=>['f_'+id,'Жир: '+name.toLowerCase(),30,250,100,'%','fat']),
 ['tight','Натяг шкіри',0,100,50,'%','skin'],
 ['muscle','М’язистість',45,185,100,'%','muscles'],
 ['tone','Рельєф м’язів',0,100,50,'%','muscles'],
 ...muscleGroups.map(([id,name])=>['m_'+id,name+' · об’єм',50,180,100,'%','muscles']),
 ...formGenes]
export const defaults=Object.fromEntries(ranges.map(([k,,, ,v])=>[k,v]))
export const D={...defaults,sex:'ada'}
export function load(o){
 if(o)o={...defaults,...o}                          // saved before a gene was known: it is as usual
 if(!o||!['ada','male'].includes(o.sex)||ranges.some(([k,,a,b])=>!Number.isFinite(o[k])||o[k]<a||o[k]>b))return false
 for(let k in D)D[k]=o[k]
 return true
}
try{load(JSON.parse(localStorage.asgDNA02))}catch{}
export const model=()=>D.sex==='male'?male:ada
const smooth=(a,b,x)=>{let t=Math.min(1,Math.max(0,(x-a)/(b-a)));return t*t*(3-2*t)}
const bell=(x,c,w)=>Math.exp(-(((x-c)/w)**2))
export const scale=()=>D.height*10/(D.sex==='male'?1723.89:1713.4)
export function warp([x,y,z],template=false){
 let u=Math.abs(x),s=Math.sign(x),m=D.sex==='male',k=scale()
 let arm=smooth(136,220,u)*smooth(760,915,y),ch=smooth(1020,1240,y)*(1-smooth(1410,1540,y)),hip=bell(y,914,203)
 if(template&&m){
   z-=54-25*smooth(1100,1620,y)
   x+=s*(ch* Math.min(1,u/160)*25+arm*35*(1-ch))
   y+=24*hip*(1-arm)
 }
 const sh=model().J['l-shoulder'],f=arm*(D.arms/100-1)
 x+=s*((D.pelvis/100-1)*Math.min(u,166)*hip*(1-arm)+(D.width/100-1)*(ch*Math.min(u,sh[0])*(1-arm)+arm*sh[0]))
 x+=s*f*(u-sh[0]);z+=f*(z-sh[2])+(D.depth/100-1)*(z+(m?112:70))*ch*(1-arm)
 y+=f*(y-sh[1])
 let floor=m?20.98:30.46,yy=y-floor,leg=D.legs/100-1
 yy+=leg*(Math.min(yy,890)-890*smooth(890,1480,yy))
 return [x*k,yy*k,z*k]
}
// Offsets along vertex normals can cross in folds (armpits, crotch, ears). Wherever a triangle
// would turn over (against `was`, or the base), pull its offsets toward each other and toward zero until none does.
export function unfold(base,normals,gain,tri,passes=60,was=null){
 const at=(i,k,g)=>base[3*i+k]+normals[3*i+k]*g*gain[i],a=[0,0,0],b=[0,0,0]
 function cross(f,g,out){
  const [i,j,k]=[tri[f],tri[f+1],tri[f+2]]
  const x=at(j,0,g)-at(i,0,g),y=at(j,1,g)-at(i,1,g),z=at(j,2,g)-at(i,2,g)
  const u=at(k,0,g)-at(i,0,g),v=at(k,1,g)-at(i,1,g),w=at(k,2,g)-at(i,2,g)
  out[0]=y*w-z*v;out[1]=z*u-x*w;out[2]=x*v-y*u
 }
 let folded=0
 for(let pass=0;pass<=passes;pass++){
  folded=0
  for(let f=0;f<tri.length;f+=3){
   cross(f,0,a);cross(f,1,b)
   if(was){const [i,j,k]=[3*tri[f],3*tri[f+1],3*tri[f+2]],e=[0,1,2].map(c=>was[j+c]-was[i+c]),h=[0,1,2].map(c=>was[k+c]-was[i+c]);a[0]=e[1]*h[2]-e[2]*h[1];a[1]=e[2]*h[0]-e[0]*h[2];a[2]=e[0]*h[1]-e[1]*h[0]}
   if(a[0]*b[0]+a[1]*b[1]+a[2]*b[2]>0)continue
   folded++
   if(pass===passes)continue
   const mean=(gain[tri[f]]+gain[tri[f+1]]+gain[tri[f+2]])/3
   for(let k=0;k<3;k++)gain[tri[f+k]]=.9*(.5*gain[tri[f+k]]+.5*mean)
  }
  if(!folded)break
 }
 return folded
}
/** Size of the muscles under every point, 1 as usual: the whole body's times that of the group. */
export function muscleSize(atlas){
 const out=new Float32Array(atlas.overlap.length).fill(D.muscle/100)
 muscleGroups.forEach(([id],g)=>{const more=D['m_'+id]/100-1;if(more)atlas.shares[g].forEach((s,i)=>{out[i]+=D.muscle/100*more*s})})
 return out
}
/** The fat over every point on the scale of D.fat, 0..1: the whole body's times that of the zone, never without end.
 *  A zone can lay fat on a lean body too, so growth does not start from nothing. */
export function fatUnder(atlas){
 const f=D.fat/100,out=new Float32Array(atlas.overlap.length).fill(1)
 muscleGroups.forEach(([id],g)=>{const more=D['f_'+id]/100-1;if(more)atlas.shares[g].forEach((s,i)=>{out[i]+=more*s})})
 return out.map(k=>{const more=(k>1?f+.3:f)*(k-1);return Math.max(0,f+(more>0?more/(1+.6*more):more))})
}
// The skin as a sheet. Drawn tight it spans the hollows between the forms; loose, the fat under it hangs.
function drape(p,normals,atlas,tissue,hold,tri,src){
 const pull=(D.tight-50)/50,{graph}=atlas,n=graph.length;if(!pull)return
 let way=new Float32Array(n),next=new Float32Array(n)
 const even=passes=>{for(let pass=0;pass<passes;pass++){for(let i=0;i<n;i++){let s=0;for(const j of graph[i])s+=way[j];next[i]=.4*way[i]+.6*s/(graph[i].length||1)}[way,next]=[next,way]}}
 let along=normals
 if(pull<0){
  for(let i=0;i<n;i++)way[i]=-pull*hold[i]*Math.min(26,.75*tissue[i])*(1-Math.abs(normals[3*i+1]))*scale()
  even(10);along=new Float32Array(3*n);for(let i=0;i<n;i++)along[3*i+1]=-1
 }else{
  const q=p.slice()
  for(let pass=0;pass<24;pass++){
   for(let i=0;i<n;i++){
    next[i]=0;if(hold[i]<=0)continue
    let out=0;const near=graph[i];for(const j of near)for(let k=0;k<3;k++)out+=(q[3*j+k]-q[3*i+k])*normals[3*i+k]
    // Out of a hollow easily; what stands out is pressed in only a little.
    next[i]=pull*hold[i]*(out>0?.7:.12)*out/near.length
   }
   for(let i=0;i<n;i++){const d=Math.max(-3*scale()-way[i],Math.min(14*scale()-way[i],next[i]));way[i]+=d;for(let k=0;k<3;k++)q[3*i+k]+=d*normals[3*i+k]}
  }
  even(3)
 }
 for(let i=0;i<n;i++)way[i]*=Math.min(1,2*hold[i])
 unfold(p,along,way,tri,60,src)
 for(let i=0;i<3*n;i++)p[i]+=along[i]*way[Math.floor(i/3)]
}
function normalsOf(p,tri){
 const N=new Float32Array(p.length)
 for(let f=0;f<tri.length;f+=3){
  const a=3*tri[f],b=3*tri[f+1],c=3*tri[f+2],x=p[b]-p[a],y=p[b+1]-p[a+1],z=p[b+2]-p[a+2],u=p[c]-p[a],v=p[c+1]-p[a+1],w=p[c+2]-p[a+2],q=[y*w-z*v,z*u-x*w,x*v-y*u]
  for(const i of [a,b,c])for(let k=0;k<3;k++)N[i+k]+=q[k]
 }
 for(let i=0;i<N.length;i+=3){const l=Math.hypot(N[i],N[i+1],N[i+2])||1;for(let k=0;k<3;k++)N[i+k]/=l}
 return N
}
function beneath(bind,src,aim,normals,wanted,depth,graph,female,breast){
 const under=new Float32Array(src.length);for(let i=0;i<src.length;i++)under[i]=normals[i]*depth[Math.floor(i/3)]
 if(!female)return under
 const wall=walled(src,ada.v,graph,true),tri=model().tri,full=9*Math.sqrt(D.muscle*D.m_chest)/100
 // The wall comes from a scan with breasts, so its relief is smoothed; what lies on it changes as gently.
 const n=graph.length,here=Float32Array.from({length:n},(_,i)=>smooth(0,14,Math.max(breast[i],Math.hypot(src[3*i]-wall[3*i],src[3*i+1]-wall[3*i+1],src[3*i+2]-wall[3*i+2]))))
 let out=Float32Array.from({length:n},(_,i)=>(wanted[i]+full*here[i]*sheet(D,Math.abs(wall[3*i]),wall[3*i+1],wall[3*i+2]))*scale()-depth[i]),flat=normalsOf(wall,tri)
 for(let pass=0;pass<16;pass++){
  const o=out.slice(),f=flat.slice()
  for(let i=0;i<n;i++){if(!here[i])continue;const near=graph[i];let s=0;for(const j of near)s+=o[j];out[i]=o[i]+.6*here[i]*(s/near.length-o[i]);for(let k=0;k<3;k++){let q=0;for(const j of near)q+=f[3*j+k];flat[3*i+k]=f[3*i+k]+.6*here[i]*(q/near.length-f[3*i+k])}}
 }
 for(let i=0;i<n;i++){const l=Math.hypot(flat[3*i],flat[3*i+1],flat[3*i+2])||1;for(let k=0;k<3;k++)flat[3*i+k]/=l}
 for(let i=0;i<src.length;i+=3){
  const usual=Math.hypot(src[i]-wall[i],src[i+1]-wall[i+1],src[i+2]-wall[i+2]),far=Math.max(breast[i/3],usual,Math.hypot(aim[i]-wall[i],aim[i+1]-wall[i+1],aim[i+2]-wall[i+2]));if(far<.05)continue
  // From the edge of the breast inwards the muscle has the form of the wall, a little fuller where the muscle is thick.
  const on=smooth(0,14,far),w=warp([wall[i],wall[i+1],wall[i+2]])
  for(let k=0;k<3;k++)under[i+k]+=on*(bind[i+k]-w[k]-flat[i+k]*out[i/3]-under[i+k])
 }
 // No ledge where the wall meets the flank and the armpit: the surface runs on smoothly over some fingers' width.
 let ring=here.slice();for(let pass=0;pass<7;pass++){const r=ring;ring=r.map((x,i)=>{let m=x;for(const j of graph[i])m=Math.max(m,.86*r[j]);return m})}
 const own=[];for(let i=0;i<n;i++)if(ring[i]>.3)own.push(i)
 const at=under.map((x,i)=>bind[i]-x),to=at.slice()
 for(let pass=0;pass<30;pass++){
  for(const i of own){const near=graph[i],w=.6*smooth(.3,.8,ring[i]);for(let k=0;k<3;k++){let q=0;for(const j of near)q+=at[3*j+k];to[3*i+k]=at[3*i+k]+w*(q/near.length-at[3*i+k])}}
  for(const i of own)for(let k=0;k<3;k++)at[3*i+k]=to[3*i+k]
 }
 for(const i of own)for(let k=0;k<3;k++)under[3*i+k]=bind[3*i+k]-at[3*i+k]
 return under
}
/** layerDepth: mm of skin and fat over the muscle, without the breast. The result has the breast apart, and `under`: the way from
 *  the skin to the muscle at every point, through the breast to the wall of the chest. */
export function reshape(bind,normals,atlas,layerDepth){
 const {v:src,tri}=model(),female=D.sex!=='male',{aim,breast}=busted(D,src,ada.v,atlas.graph,female,tri),anew=aim.some((x,i)=>x!==src[i])
 if(anew)normals=normalsOf(aim,tri)
 const gains=new Float32Array(src.length/3),wanted=new Float32Array(src.length/3),size=muscleSize(atlas),fats=fatUnder(atlas),soft=new Float32Array(src.length/3),hold=new Float32Array(src.length/3)
 // A muscle of twice the volume is as long as before, so it is thicker by the root of two.
 const thicker=muscleGroups.map(([id,,mm])=>mm*(Math.sqrt(D.muscle*D['m_'+id])/100-Math.sqrt(D.muscle/100)))
 for(let i=0;i<src.length;i+=3){
  let x=src[i],y=src[i+1],z=src[i+2],u=Math.abs(x)
  let p=warp([aim[i],aim[i+1],aim[i+2]]),arm=smooth(160,226,u)*smooth(790,945,y),leg=1-smooth(790,960,y)
  let mask=smooth(85,240,y)*(1-smooth(1380,1510,y))*(1-arm*smooth(365,462,u))
  let bulk=D.muscle/100-1
  let belly=bell(y,1040,155)*(1-arm),chest=bell(y,1300,81)*(1-arm)
  // The fat offset and the smoothing of muscle detail are independent effects.
  let f=fats[i/3],coarse=atlas.overlap[i/3],edge=atlas.shade[i/3]
  let thickness=(arm*14+(1-arm)*(23+29*belly+12*bell(y,864,148)-12*leg))*mask
  let base=(arm*5+(1-arm)*8)*mask
  let tissue=base+thickness*f
  let relief=(edge*.78+coarse*.22)*mask*(2.5+7*D.tone/100)*size[i/3]**.76
  let visible=Math.exp(-3.1*f)
  let gain=(f-.2)*thickness+relief*visible+bulk*(6+9*coarse)*mask+5*(D.thick/100-1)*mask
  // Up to the jaw and down to the wrist and the ankle.
  const flesh=smooth(85,240,y)*(1-smooth(1530,1600,y))*(1-arm*smooth(420,475,u))
  // Fat around the bowels pushes the wall of the belly out from within: the muscles and the layer over them stay as they are.
  if(D.inner)gain+=D.inner/100*78*smooth(925,1040,y)*(1-smooth(1085,1235,y))*(1-arm)*smooth(-.45,.75,normals[i+2])
  soft[i/3]=tissue;hold[i/3]=flesh
  thicker.forEach((mm,g)=>{if(mm)gain+=mm*atlas.shares[g][i/3]*flesh})
  layerDepth[i/3]=(1.15+Math.max(0,tissue-relief*(1-visible)*.42))*scale()
  gains[i/3]=gain*scale();wanted[i/3]=gain
  for(let j=0;j<3;j++)bind[i+j]=p[j]
 }
 unfold(bind,normals,gains,tri,60,anew?aim:null)
 for(let i=0;i<src.length;i++)bind[i]+=normals[i]*gains[Math.floor(i/3)]
 // Places of attachment and forms: ways of their own, not along the normals.
 const form=forms(D,src,ada.v,atlas.graph,female,normals),one=new Float32Array(src.length/3).fill(scale())
 if(form.way.some(x=>x)){unfold(bind,form.way,one,tri,90,aim);for(let i=0;i<src.length;i++)bind[i]+=form.way[i]*one[Math.floor(i/3)]}
 drape(bind,normals,atlas,soft,hold,tri,aim)
 return {hold,aim,under:beneath(bind,src,aim,normals,wanted,layerDepth,atlas.graph,female,breast),breast:breast.map(x=>x*scale()),glute:form.glute.map(x=>x*scale())}
}
