import {Vector3,Matrix4,Quaternion} from 'three'
import {travel} from './surface.js'
const V=(...a)=>new Vector3(...a),tau=2*Math.PI,{sin,cos,max,min,exp,sqrt}=Math
const clip=x=>max(0,min(1,x)),smooth=x=>clip(x)**2*(3-2*clip(x))
export const modes={
 idle:['Спокій',0],walk:['Ходьба',108],run:['Біг',166],sprint:['Спринт',200],
 knees:['Високі коліна',128],march:['Марш',102],sit:['Сісти й встати',14],chair:['Сидіння',0],
 squat:['Присідання',22],lunge:['Випади',30],jump:['Стрибки',46],bounce:['Підйоми на носки',50],
 bend:['Нахили',20],sway:['Перенесення ваги',30],arms:['Підйоми рук',28],box:['Удари руками',72]
}
const gait=['walk','run','sprint','knees','march']
const transform=(from,to,q)=>new Matrix4().makeTranslation(...to.toArray()).multiply(new Matrix4().makeRotationFromQuaternion(q)).multiply(new Matrix4().makeTranslation(...from.clone().negate().toArray()))
const orient=(a,b,c,d)=>transform(a,c,new Quaternion().setFromUnitVectors(b.clone().sub(a).normalize(),d.clone().sub(c).normalize()))
const rot=(axis,angle)=>new Quaternion().setFromAxisAngle(axis,angle)
const LUNGE=560,X=V(1,0,0),Y=V(0,1,0),Z=V(0,0,1)
export function makeRig(joint,k){
 const sides=[1,-1].map(d=>{
  const j=name=>V(...joint((d>0?'l-':'r-')+name))
  const H=j('upper-leg'),K=j('knee'),A=j('ankle'),S=j('shoulder'),E=j('elbow'),W=j('hand')
  return {d,H,K,A,S,E,W,th:H.distanceTo(K),shin:K.distanceTo(A),upper:S.distanceTo(E),lower:E.distanceTo(W)}
 })
 const center=sides[0].H.clone().lerp(sides[1].H,.5)
 return {sides,center,k}
}
export function pose(rig,mode,phase,tempo){
 const {sides,center,k}=rig, p=phase%1,t=p*tau,u=.5-.5*cos(t),g=gait.includes(mode),fast=mode==='run'||mode==='sprint',sprint=mode==='sprint'
 const stride=(sprint?303:fast?242:mode==='knees'?38:mode==='march'?134:167)*min(1.18,.63+.37*tempo)
 let down=0,back=0,lean=0,side=0,yaw=0,up=0,lift=0,reach=0
 if(g){
  down=fast?(sprint?117:92)+46*sin(2*t+.45):36+14*cos(2*t)
  lean=sprint?.34:fast?.21:.07;side=-(fast?13:24)*sin(t+.4);yaw=.105*cos(t)
 }
 if(mode==='sit'||mode==='chair'){let s=mode==='chair'?1:smooth((u-.04)/.73);down=402*s;back=385*s;lean=.09*s+.5*sin(Math.PI*s);reach=.82*s}
 if(mode==='squat'){down=405*u;back=197*u;lean=.63*u;reach=1.48*u}
 // Lunge: each half cycle one foot steps out, holds and returns while the other stays planted.
 const half=2*p%1,step=mode==='lunge'?smooth(half/.3)-smooth((half-.7)/.3):0,ahead=p<.5?0:1
 if(mode==='lunge'){down=265*step;back=-LUNGE*.5*step;lean=.12*step}
 if(mode==='jump'){
  let flight=p>=.32&&p<.72
  up=flight?218*4*(p-.32)*(.72-p)/.16:0
  down=p<.32?208*sin(Math.PI*p/.32)**2:p>=.72?181*sin(Math.PI*(p-.72)/.28)**2:0
  back=down*.4;lean=down*.002;lift=flight?1.66*sin(Math.PI*(p-.32)/.4):0
 }
 if(mode==='bounce')up=58*u
 if(mode==='bend'){lean=u*1.14;back=144*u;down=54*u}
 if(mode==='sway'){side=94*sin(t);down=36*sin(t)**2}
 if(mode==='arms')lift=2.85*u
 if(mode==='box'){yaw=.43*sin(t);down=65;lean=.14}
 const root=center.clone().add(V(side,up-down,-back).multiplyScalar(k))
 const torso=transform(center,root,rot(Y,yaw).multiply(rot(X,lean)))
 const mats=[torso],feet=[],forces=[]
 for(let i=0;i<2;i++){
  const {d,H,K,A,S,E,W,th,shin,upper,lower}=sides[i]
  let q=(p+.5*i)%1,stance=fast?.37:.61,sw=clip((q-stance)/(1-stance))
  let footZ=0,footY=0,pitch=0
  if(g){
   footZ=stride*(q<stance?1-2*q/stance:-cos(Math.PI*sw))
   footY=(sprint?315:fast?234:mode==='knees'?279:mode==='march'?133:90)*sin(Math.PI*sw)**1.55
   if(fast){footZ-=110*sin(tau*sw);pitch=.85*sin(Math.PI*sw)**2}
   if(mode==='knees')footZ+=170*sin(Math.PI*sw)**2
  }
  if(mode==='lunge'&&i===ahead){footZ=LUNGE*step;footY=70*max(0,sin(Math.PI*clip(half/.3)),sin(Math.PI*clip((half-.7)/.3)))}
  if(mode==='bounce'){pitch=.35*u;footY=up}
  if(mode==='jump')footY=up
  const hip=H.clone().applyMatrix4(torso),ank=A.clone().add(V(0,footY,footZ).multiplyScalar(k))
  // Analytic two-link IK, knee pole points anteriorly.
  let line=ank.clone().sub(hip),length=line.length(),dir=line.normalize()
  let d1=min(th+shin-.001,max(Math.abs(th-shin)+.001,length))
  const along=(th*th-shin*shin+d1*d1)/(2*d1)
  let pole=V(.055*d,0,1);pole.addScaledVector(dir,-pole.dot(dir)).normalize()
  let knee=hip.clone().addScaledVector(dir,along).addScaledVector(pole,sqrt(max(0,th*th-along*along)))
  if(length>d1)ank.copy(hip).addScaledVector(dir,d1)
  mats.push(orient(H,K,hip,knee),orient(K,A,knee,ank),transform(A,ank,rot(X,pitch)))
  feet.push({ank,hip,knee,contact:g?q<stance:footY<.1,raise:footY})
  forces.push(clip(.09+down/545+footY/540+(fast?.23:0)+(g?.35*max(0,1-q*7):0)))
  let armSwing=g?-(fast?1.04:.56)*d*cos(t):reach,elbow=g?(fast?1.34:.39):.22
  if(mode==='box'){let punch=.5+.5*d*sin(t);armSwing=.18+1.39*punch;elbow=2.1*(1-punch)}
  if(mode==='chair'||mode==='sit')elbow=.25
  const shoulder=S.clone().applyMatrix4(torso),spread=.16+lift
  function aim(a){return V(d*sin(spread),-cos(spread)*cos(a),cos(spread)*sin(a))}
  const mid=shoulder.clone().addScaledVector(aim(armSwing),upper)
  const wrist=mid.clone().addScaledVector(aim(armSwing+elbow),lower)
  mats.push(orient(S,E,shoulder,mid),orient(E,W,mid,wrist))
 }
 return {mats,feet,forces,root}
}
export function coefficients(fat,muscle,activation){
 const bulk=clip((fat+muscle*.57)/46)
 return {gain:.25+bulk*1.28,loss:1/(260+bulk*570),decay:3.3+4.4*(1-bulk)+7*activation,bulk}
}
export function spring(state,dt,accel,activation){
 const sub=Math.max(1,Math.ceil(dt*120)),h=dt/sub
 for(let j=0;j<sub;j++){
  state.v+=h*(-accel-(182+activation*340)*state.x-(8+activation*33)*state.v)
  state.x+=state.v*h
 }
 return state.x
}
export function crossings(mode,from,to){
 let hits=[]
 if(gait.includes(mode)){
  for(let n=Math.floor(2*from)+1;n<=Math.floor(2*to);n++)hits.push({leg:n%2,p:n/2})
 }else if(mode==='jump'){
  for(let n=Math.floor(from-.72)+1;n<=Math.floor(to-.72);n++)for(let leg of [0,1])hits.push({leg,p:n+.72})
 }
 return hits
}
export function prepare(rig,canonical,rest,normals,graph,depths,field,deepWeight,mass){
 const n=graph.length,part=new Uint8Array(n),blend=new Float32Array(n),which=new Uint8Array(n)
 const muscle=new Float32Array(n),fat=new Float32Array(n),bulk=new Float32Array(n),tissue=new Float32Array(n)
 let heels=[0,0],best=[Infinity,Infinity]
 // Surface distance from the body midline. Both legs start with zero weight there, so the
 // crotch cannot be torn between two bones, and the inner thighs blend in along the skin.
 const mid=travel(graph,rest,Array.from({length:n},(_,j)=>j).filter(j=>Math.abs(canonical[3*j])<1).map(j=>[j,0])).dist
 for(let j=0;j<n;j++){
  const i=j*3,x=Math.abs(canonical[i]),y=canonical[i+1],s=canonical[i]<0?1:0,o=5*s
  which[j]=s
  const isArm=y>875&&x>153+max(0,1340-y)*.34
  let a=0,b=0,f=0
  if(isArm){
   let u=smooth((x-155-max(0,1340-y)*.34)/54)
   if(x<254){a=0;b=4+o;f=u}
   else {a=4+o;b=5+o;f=smooth((x-288)/82)}
  }else if(y<962){
   if(y>621){a=0;b=1+o;f=smooth((954-y)/178)*smooth(mid[j]/(115*rig.k))}
   else if(y>203){a=1+o;b=2+o;f=smooth((590-y)/151)}
   else {a=2+o;b=3+o;f=smooth((145-y)/71)}
  }
  part[j]=a*12+b;blend[j]=f
  const A=rig.sides[s].A
  let d=(rest[i]-A.x)**2+rest[i+1]**2+(rest[i+2]-A.z+16)**2
  if(d<best[s]){best[s]=d;heels[s]=j}
  fat[j]=max(0,depths[j]-1.15*rig.k)
  muscle[j]=rig.k*mass*(2+18*field.overlap[j]+11*deepWeight[j])
  const c=coefficients(fat[j],muscle[j],0);bulk[j]=c.bulk;tissue[j]=c.gain
 }
 // Smooth skin weights along connected edges only, retaining the segment pair.
 for(let pass=0;pass<4;pass++){
  let old=blend.slice()
  for(let i=0;i<n;i++){
   let total=old[i]*2,count=2
   for(let j of graph[i])if(part[j]===part[i]){total+=old[j];count++}
   blend[i]=total/count
  }
 }
 const feet=heels.map(j=>{const b=travel(graph,rest,[[j,0]]);return {dist:b.dist,gain:transmission(b,bulk)}})
 const out=rest.slice(),nor=normals.slice(),states=[0,1].map(()=>({x:0,v:0,velocity:0,prev:null}))
 let events=[],count=0
 const armStates=[0,1].map(()=>({x:0,v:0,velocity:0,prev:null}))
 function lag(st,y,dt,activation){
  const vel=st.prev===null?0:(y-st.prev)/dt
  const accel=min(14000,max(-14000,(vel-st.velocity)/dt))
  st.prev=y;st.velocity=vel
  return spring(st,dt,accel*.32,activation)
 }
 function animate(mode,prev,phase,dt,tempo,tension,clock){
  const p=pose(rig,mode,phase,tempo)
  let response=[0,0],arm=[0,0],active=p.forces.map(v=>clip(tension+v*.78))
  for(let i=0;i<2;i++){
   let st=states[i],y=p.feet[i].knee.y*.65+p.root.y*.35
   response[i]=lag(st,y,dt,active[i])
   const hand=rig.sides[i].W.clone().applyMatrix4(p.mats[5+5*i])
   arm[i]=lag(armStates[i],.6*hand.y+.4*hand.z,dt,active[i])
  }
  for(let e of crossings(mode,prev,phase)){
   let force=(mode==='sprint'?20:mode==='run'?15:mode==='jump'?23:8)*tempo**1.4
   events.push({leg:e.leg,time:clock-(phase-e.p)*dt/(phase-prev),force});count++
  }
  events=events.filter(e=>clock-e.time<1.38)
  const m=p.mats.map(v=>v.elements)
  for(let j=0;j<n;j++){
   let i=3*j,a=m[Math.floor(part[j]/12)],b=m[part[j]%12],f=blend[j],x=rest[i],y=rest[i+1],z=rest[i+2]
   for(let h=0;h<3;h++){
    let u=a[h]+f*(b[h]-a[h]),v=a[h+4]+f*(b[h+4]-a[h+4]),w=a[h+8]+f*(b[h+8]-a[h+8])
    out[i+h]=u*x+v*y+w*z+a[h+12]+f*(b[h+12]-a[h+12])
    nor[i+h]=u*normals[i]+v*normals[i+1]+w*normals[i+2]
   }
   let l=Math.hypot(nor[i],nor[i+1],nor[i+2])||1
   nor[i]/=l;nor[i+1]/=l;nor[i+2]/=l
  }
  return {p,active,arm,response,events,count,clock}
 }
 return {rig,part,animate,feet,out,nor,bulk,muscle,fat,which,tissue,heels}
}
export const rate=m=>modes[m][1]/(gait.includes(m)?120:60)
export function transmission({dist,prev},bulk){
 const gain=new Float32Array(dist.length)
 for(const i of Array.from(dist.keys()).sort((a,b)=>dist[a]-dist[b])){
  const j=prev[i],len=dist[i]-(j<0?0:dist[j])
  gain[i]=(j<0?1:gain[j])*exp(-len/(260+285*(bulk[i]+bulk[j<0?i:j])))
 }
 return gain
}
export function ripple(distance,time,force,bulk,activation){
 const t=time-distance/1100
 if(t<0||t>1.3)return 0
 return force*sin(29*t)*exp(-t*(7.7-4.4*bulk+7*activation))
}
