import {Vector3,Matrix4,Quaternion} from 'three'
import {travel} from './surface.js'
import {column,fingers,toes,roll,skinning,rot,SPINE,CHEST} from './flex.js'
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
const LUNGE=560,X=V(1,0,0),Y=V(0,1,0),Z=V(0,0,1)
// Part of the forward lean made by the hips; the lumbar spine bends for the rest.
const HIPS={walk:.3,run:.55,sprint:.55,knees:.3,march:.3,sit:.8,chair:.8,squat:.85,lunge:.6,jump:.8,bend:.58,box:.4}
const CURL={idle:0,walk:.3,run:.72,sprint:.1,knees:.6,march:.85,sit:.18,chair:.18,squat:.12,lunge:.35,jump:.3,bounce:.25,bend:.25,sway:.28,arms:.05,box:1}
/** joint(name) gives body joints; marks are the landmarks() of the skeleton in the same space. */
export function makeRig(joint,k,marks){
 const sides=[1,-1].map(d=>{
  const j=name=>V(...joint((d>0?'l-':'r-')+name))
  const H=j('upper-leg'),K=j('knee'),A=j('ankle'),S=j('shoulder'),E=j('elbow'),W=j('hand')
  return {d,H,K,A,S,E,W,th:H.distanceTo(K),shin:K.distanceTo(A),upper:S.distanceTo(E),lower:E.distanceTo(W)}
 })
 const center=sides[0].H.clone().lerp(sides[1].H,.5)
 // Leg movements are set for a leg of 810 mm and grow with the real one.
 const leg=k*sides.reduce((s,a)=>s+a.th+a.shin,0)/(2*810*k)
 return {sides,center,k,leg,marks}
}
export function pose(rig,mode,phase,tempo){
 const {sides,center,leg,marks}=rig, p=phase%1,t=p*tau,u=.5-.5*cos(t),g=gait.includes(mode),fast=mode==='run'||mode==='sprint',sprint=mode==='sprint'
 const stride=(sprint?303:fast?242:mode==='knees'?38:mode==='march'?134:167)*min(1.18,.63+.37*tempo)
 let down=0,back=0,lean=0,side=0,yaw=0,turn=0,tilt=0,up=0,lift=0,reach=0,heel=0,point=0
 if(g){
  down=fast?(sprint?117:92)+46*sin(2*t+.45):36+14*cos(2*t)
  lean=sprint?.34:fast?.21:.07;
  // Weight goes over the standing leg, the other hip drops, and the chest turns against the pelvis.
  side=(fast?13:24)*sin(t+.4);tilt=.055*sin(t+.4);turn=-.09*cos(t);yaw=.105*cos(t)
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
  back=down*.4;lean=down*.002;lift=flight?1.66*sin(Math.PI*(p-.32)/.4):0;point=flight?.55*sin(Math.PI*(p-.32)/.4):0
 }
 if(mode==='bounce'){heel=.62*u;const d=roll(marks.sides[0],sides[0].A,heel);up=d.y/leg;back=-d.z/leg}
 if(mode==='bend'){lean=u*1.3;back=144*u;down=54*u}
 if(mode==='sway'){side=94*sin(t);down=36*sin(t)**2;tilt=-.09*sin(t)}
 if(mode==='arms')lift=2.85*u
 if(mode==='box'){yaw=-.46*sin(t);turn=-.17*sin(t);down=65;lean=.14}
 const root=center.clone().add(V(side,up-down,-back).multiplyScalar(leg))
 const hips=HIPS[mode]??.5,arch=mode==='arms'?-.12*u:mode==='jump'?-.09*lift:0
 const torso=transform(center,root,rot(Y,turn).multiply(rot(Z,tilt)).multiply(rot(X,lean*hips)))
 // The head keeps looking ahead; in a deep bend it only partly comes up.
 const look=max(-.8,-lean*(mode==='bend'?.25:.8)-arch)
 const spine=column(marks.spine,torso,[lean*(1-hips)+arch,yaw-turn,-tilt*(mode==='sway'?2:1.1)],[look,-yaw*.9,mode==='sway'?.5*tilt:0])
 const chest=spine[CHEST-SPINE],mats=[torso],feet=[],forces=[],hands=[],tips=[]
 for(let i=0;i<2;i++){
  const {d,H,K,A,S,E,W,th,shin,upper,lower}=sides[i]
  let q=(p+.5*i)%1,stance=fast?.37:.61,sw=clip((q-stance)/(1-stance))
  let footZ=0,footY=0,pitch=heel,toe=heel
  if(g){
   footZ=stride*(q<stance?1-2*q/stance:-cos(Math.PI*sw))
   footY=(sprint?315:fast?234:mode==='knees'?279:mode==='march'?120:62)*sin(Math.PI*sw)**1.55
   // Heel strike, flat foot, then the heel rises over the ball of the foot.
   const push=sprint?.85:fast?.75:mode==='knees'?.45:mode==='march'?.5:.62,strike=mode==='walk'||mode==='march'?.28:0
   if(q<stance){pitch=push*smooth((q/stance-.58)/.42)-strike*(1-smooth(q/.1));toe=max(0,pitch)}
   else {pitch=push*(1-smooth(sw/.55))-strike*smooth((sw-.55)/.45);toe=push*(1-smooth(sw/.35))}
   if(fast){footZ-=110*sin(tau*sw);pitch+=.35*sin(Math.PI*sw)**2}
   if(mode==='knees')footZ+=170*sin(Math.PI*sw)**2
  }
  if(mode==='lunge'&&i===ahead){footZ=LUNGE*step;footY=70*max(0,sin(Math.PI*clip(half/.3)),sin(Math.PI*clip((half-.7)/.3)))}
  if(mode==='lunge'&&i!==ahead)pitch=toe=.8*step
  if(mode==='jump'){footY=up;pitch=point}
  const hip=H.clone().applyMatrix4(torso),ank=A.clone().add(V(0,footY,footZ).multiplyScalar(leg))
  if(!point)ank.add(roll(marks.sides[i],A,pitch))
  // Analytic two-link IK, knee pole points anteriorly.
  let line=ank.clone().sub(hip),length=line.length(),dir=line.normalize()
  let d1=min(th+shin-.001,max(Math.abs(th-shin)+.001,length))
  const along=(th*th-shin*shin+d1*d1)/(2*d1)
  let pole=V(.055*d,0,1);pole.addScaledVector(dir,-pole.dot(dir)).normalize()
  let knee=hip.clone().addScaledVector(dir,along).addScaledVector(pole,sqrt(max(0,th*th-along*along)))
  if(length>d1)ank.copy(hip).addScaledVector(dir,d1)
  const foot=transform(A,ank,rot(X,pitch))
  mats.push(orient(H,K,hip,knee),orient(K,A,knee,ank),foot);tips.push(toes(marks.sides[i],foot,toe))
  feet.push({ank,hip,knee,contact:g?q<stance:footY<.1,raise:footY,ball:marks.sides[i].ball.clone().applyMatrix4(foot),heel:marks.sides[i].heel.clone().applyMatrix4(foot)})
  forces.push(clip(.09+down/545+footY/540+(fast?.23:0)+(g?.35*max(0,1-q*7):0)))
  let armSwing=g?-(fast?1.04:.56)*d*cos(t):reach,elbow=g?(fast?1.34:.39):.22
  if(mode==='box'){let punch=.5+.5*d*sin(t);armSwing=.18+1.39*punch;elbow=2.1*(1-punch)}
  if(mode==='chair'||mode==='sit')elbow=.25
  const shoulder=S.clone().applyMatrix4(chest),spread=.16+lift
  function aim(a){return V(d*sin(spread),-cos(spread)*cos(a),cos(spread)*sin(a))}
  const mid=shoulder.clone().addScaledVector(aim(armSwing),upper)
  const wrist=mid.clone().addScaledVector(aim(armSwing+elbow),lower)
  const fore=orient(E,W,mid,wrist)
  mats.push(orient(S,E,shoulder,mid),fore)
  hands.push(...fingers(marks.sides[i],W,fore,(CURL[mode]??.2)*(g&&!fast?1+.2*d*cos(t):1),mode==='box'||mode==='idle'?0:-.12-(g?.1*d*sin(t):0)))
 }
 mats.push(...spine,...hands,...tips)
 return {mats,feet,forces,root,chest}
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
  muscle[j]=rig.k*(mass[j]??mass)*(2+18*field.overlap[j]+11*deepWeight[j])
  const c=coefficients(fat[j],muscle[j],0);bulk[j]=c.bulk;tissue[j]=c.gain
 }
 const {index,weight}=skinning(rig,rest,graph,part,blend)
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
   const i=3*j,x=rest[i],y=rest[i+1],z=rest[i+2],p0=normals[i],p1=normals[i+1],p2=normals[i+2]
   let ox=0,oy=0,oz=0,nx=0,ny=0,nz=0
   for(let h=4*j;h<4*j+4;h++){
    const w=weight[h];if(!w)break
    const e=m[index[h]]
    ox+=w*(e[0]*x+e[4]*y+e[8]*z+e[12]);oy+=w*(e[1]*x+e[5]*y+e[9]*z+e[13]);oz+=w*(e[2]*x+e[6]*y+e[10]*z+e[14])
    nx+=w*(e[0]*p0+e[4]*p1+e[8]*p2);ny+=w*(e[1]*p0+e[5]*p1+e[9]*p2);nz+=w*(e[2]*p0+e[6]*p1+e[10]*p2)
   }
   out[i]=ox;out[i+1]=oy;out[i+2]=oz;nor[i]=nx;nor[i+1]=ny;nor[i+2]=nz
   let l=Math.hypot(nor[i],nor[i+1],nor[i+2])||1
   nor[i]/=l;nor[i+1]/=l;nor[i+2]/=l
  }
  return {p,active,arm,response,events,count,clock}
 }
 return {rig,part,animate,feet,out,nor,bulk,muscle,fat,which,tissue,heels,index,weight}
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
