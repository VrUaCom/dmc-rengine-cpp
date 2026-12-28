import male from './male.json'
import ada from './ada.json'
import {muscleGroups} from './atlas.js'
export const ranges=[
 ['height','Зріст',145,210,171,' см'],
 ['pelvis','Ширина таза',80,125,100,'%'],
 ['legs','Пропорція ніг',90,110,100,'%'],
 ['arms','Довжина рук',85,115,100,'%'],
 ['width','Ширина грудної клітки',82,125,100,'%'],
 ['depth','Глибина грудної клітки',80,130,100,'%'],
 ['thick','Товщина кісток',75,130,100,'%'],
 ['density','Відносна щільність',65,140,100,'%'],
 ['fat','Підшкірний жир · шкала',0,100,20,'%'],
 ['muscle','М’язистість',45,185,100,'%','muscles'],
 ['tone','Рельєф м’язів',0,100,50,'%','muscles'],
 ...muscleGroups.map(([id,name])=>['m_'+id,name+' · об’єм',50,180,100,'%','muscles'])]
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
// would turn over, pull its offsets toward each other and toward zero until none does.
export function unfold(base,normals,gain,tri,passes=60){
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
export function reshape(bind,normals,atlas,layerDepth){
 const {v:src,tri}=model(),gains=new Float32Array(src.length/3),size=muscleSize(atlas)
 // A muscle of twice the volume is as long as before, so it is thicker by the root of two.
 const thicker=muscleGroups.map(([id,,mm])=>mm*(Math.sqrt(D.muscle*D['m_'+id])/100-Math.sqrt(D.muscle/100)))
 for(let i=0;i<src.length;i+=3){
  let x=src[i],y=src[i+1],z=src[i+2],u=Math.abs(x)
  let p=warp([x,y,z]),arm=smooth(160,226,u)*smooth(790,945,y),leg=1-smooth(790,960,y)
  let mask=smooth(85,240,y)*(1-smooth(1380,1510,y))*(1-arm*smooth(365,462,u))
  let fat=(D.fat-20)/80,bulk=D.muscle/100-1,definition=(D.tone-50)/50*(1-D.fat/100)
  let belly=bell(y,1040,155)*(1-arm),chest=bell(y,1300,81)*(1-arm)
  // The fat offset and the smoothing of muscle detail are independent effects.
  let f=D.fat/100,coarse=atlas.overlap[i/3],edge=atlas.shade[i/3]
  let thickness=(arm*14+(1-arm)*(23+29*belly+12*bell(y,864,148)-12*leg))*mask
  let base=(arm*5+(1-arm)*8)*mask
  let tissue=base+thickness*f
  let relief=(edge*.78+coarse*.22)*mask*(2.5+7*D.tone/100)*size[i/3]**.76
  let visible=Math.exp(-3.1*f)
  let gain=(f-.2)*thickness+relief*visible+bulk*(6+9*coarse)*mask+5*(D.thick/100-1)*mask
  // Up to the jaw and down to the wrist and the ankle.
  const flesh=smooth(85,240,y)*(1-smooth(1530,1600,y))*(1-arm*smooth(420,475,u))
  thicker.forEach((mm,g)=>{if(mm)gain+=mm*atlas.shares[g][i/3]*flesh})
  layerDepth[i/3]=(1.15+Math.max(0,tissue-relief*(1-visible)*.42))*scale()
  gains[i/3]=gain*scale()
  for(let j=0;j<3;j++)bind[i+j]=p[j]
 }
 unfold(bind,normals,gains,tri)
 for(let i=0;i<src.length;i++)bind[i]+=normals[i]*gains[Math.floor(i/3)]
}
