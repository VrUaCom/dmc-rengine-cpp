import {Vector3,Matrix4,Quaternion} from 'three'
import {travel} from './surface.js'
import {stride,pelvis,gaits,table,STRETCH} from './gait.js'
import {column,fingers,toes,roll,skinning,rot,SPINE,CHEST} from './flex.js'
const V=(...a)=>new Vector3(...a),tau=2*Math.PI,{sin,cos,max,min,exp,sqrt}=Math
const clip=x=>max(0,min(1,x)),smooth=x=>clip(x)**2*(3-2*clip(x))
export const modes={
 idle:['Спокій',0],stand:['Природна стійка',8],walk:['Ходьба',108],run:['Біг',166],sprint:['Спринт',236],
 knees:['Високі коліна',148],march:['Марш',102],sit:['Сісти й встати',14],chair:['Сидіння',0],
 squat:['Присідання',22],deep:['Глибокий присід',12],lunge:['Випади',30],jump:['Стрибки',46],bounce:['Підйоми на носки',50],
 bend:['Нахили',20],sway:['Перенесення ваги',30],arms:['Підйоми рук',28],box:['Удари руками',72]
}
const gait=gaits,LAND=.66,AIR=.34                   // a jump: when the feet leave and when they are back
const transform=(from,to,q)=>new Matrix4().makeTranslation(...to.toArray()).multiply(new Matrix4().makeRotationFromQuaternion(q)).multiply(new Matrix4().makeTranslation(...from.clone().negate().toArray()))
const orient=(a,b,c,d)=>transform(a,c,new Quaternion().setFromUnitVectors(b.clone().sub(a).normalize(),d.clone().sub(c).normalize()))
const LUNGE=560,X=V(1,0,0),Y=V(0,1,0),Z=V(0,0,1)
// Part of the forward lean made by the hips; the lumbar spine bends for the rest.
const HIPS={walk:.3,run:.55,sprint:.55,knees:.3,march:.3,sit:.8,chair:.8,squat:.85,deep:.6,lunge:.6,jump:.8,bend:.58,box:.4}
const CURL={idle:.22,stand:.32,walk:.3,run:.62,sprint:.2,knees:.5,march:.8,sit:.15,chair:.15,squat:.12,deep:.2,lunge:.35,jump:.3,bounce:.25,bend:.25,sway:.28,arms:.05,box:1}
const bump=(p,a,b,c,d)=>smooth((p-a)/(b-a))*(1-smooth((p-c)/(d-c)))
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
 return {sides,center,k,leg,marks,pace:m=>rate(m),strides:new Map()}
}
/** The stride of one body at one tempo, kept until another is asked for. */
function strideOf(rig,mode,tempo){
 const key=mode+tempo.toFixed(2);let s=rig.strides.get(key)
 if(!s){if(rig.strides.size>12)rig.strides.clear();s=stride(rig,mode,+tempo.toFixed(2),(height,p)=>trunk(rig,s0(mode),p,height));rig.strides.set(key,s)}
 return s
}
const s0=mode=>table[mode]
// Pelvis of a stride. The hips take part of the lean.
function trunk(rig,g,p,height){
 const b=pelvis(g,p),root=rig.center.clone().add(V(b.side*rig.leg,height,0))
 return transform(rig.center,root,rot(Y,b.turn).multiply(rot(Z,b.tilt)).multiply(rot(X,g.lean*.4)))
}
/** Quiet standing. The line of weight falls 47 mm before the ankles and wanders there by 18 mm, as measured on people:
 https://www.frontiersin.org/articles/10.3389/fphys.2019.00625/pdf. weights: of the parts, from the engine. The hips go where that asks for. */
export function stand(rig,phase=0,weights=null){
 const by=new Vector3(),t=phase*tau,goal=V(4*sin(t),0,rig.sides[0].A.z+(47+7*sin(2*t)+2*sin(5*t))*rig.leg);let p=pose(rig,'stand',phase,1,by)
 if(weights)for(let i=0;i<5;i++){const c=weight(p.mats,weights);by.x+=goal.x-c.x;by.z+=goal.z-c.z;p=pose(rig,'stand',phase,1,by)}
 return p
}
/** Where the weight of the whole body hangs in a pose. */
export function weight(mats,weights){
 const sum=new Vector3(),v=new Vector3();let whole=0
 mats.forEach((m,j)=>{const k=weights[4*j];if(!(k>0))return;whole+=k;sum.addScaledVector(v.set(weights[4*j+1],weights[4*j+2],weights[4*j+3]).applyMatrix4(m),k)})
 return sum.divideScalar(whole)
}
export function pose(rig,mode,phase,tempo,by=null){
 const {sides,center,leg,marks}=rig, p=phase%1,t=p*tau,u=.5-.5*cos(t),g=gait.includes(mode),walking=g?strideOf(rig,mode,tempo):null
 let down=0,back=0,lean=0,side=0,yaw=0,turn=0,tilt=0,up=0,lift=0,reach=0,heel=0,bent=.22,spread=.15,inward=.1
 if(g){const b=pelvis(walking.g,p);lean=walking.g.lean;side=b.side;tilt=b.tilt;turn=b.turn;yaw=b.yaw}
 if(mode==='sit'||mode==='chair'){
  // The trunk leans over the feet first, then the hips go down and back; the hands come to rest on the thighs.
  let s=mode==='chair'?1:smooth((u-.08)/.7);down=402*s;back=385*s;lean=.09*s+.72*sin(Math.PI*s)**1.2;reach=.3*s+.08*sin(Math.PI*s);bent=.22+.42*s;inward=.1+.12*s
 }
 if(mode==='deep'){down=590*u;back=245*u;lean=.8*u;reach=1.15*u;bent=.22+.25*u}
 if(mode==='squat'){down=405*u;back=197*u;lean=.63*u;reach=1.5*u;bent=.22-.1*u}
 // Lunge: each half cycle one foot steps out, holds and returns while the other stays planted.
 const half=2*p%1,step=mode==='lunge'?smooth(half/.38)-smooth((half-.62)/.38):0,ahead=p<.5?0:1
 if(mode==='lunge'){down=265*step;back=-LUNGE*.5*step;lean=.1*step;bent=.22+.5*step;reach=.12*step}
 if(mode==='jump'){
  // Down slowly, up fast, the arms swing back and then up in front; the fall is a free one.
  const fly=p>=AIR&&p<LAND,w=(p-AIR)/(LAND-AIR),time=(LAND-AIR)/rate('jump')/tempo
  up=fly?min(330,9810/8*time*time)*4*w*(1-w):0
  down=p<AIR?235*smooth(p/.2)*(1-smooth((p-.2)/(AIR-.2))):p>=LAND?190*smooth((p-LAND)/.09)*(1-smooth((p-LAND-.09)/(.98-LAND-.09))):0
  heel=.75*(p<AIR?smooth((p-.27)/(AIR-.27)):fly?1-.35*smooth((w-.5)/.5):.65*(1-smooth((p-LAND)/.05)))
  lean=down*.0026;back=down*.42
  reach=-.85*bump(p,.02,.17,.2,.3)+2.75*bump(p,.2,.47,.5,.84);bent=.3+.5*bump(p,.2,.27,.3,.4)+.25*bump(p,.6,.7,.75,.95)
 }
 if(mode==='bounce')heel=.62*u
 if(heel){const d=roll(marks.sides[0],sides[0].A,heel);up+=d.y/leg;back-=d.z/leg}
 if(mode==='bend'){lean=u*1.45;back=150*u;down=26*u;reach=.1*u}
 if(mode==='sway'){side=82*sin(t);down=16*sin(t)**2;tilt=-.06*sin(t);yaw=.05*sin(t)}
 if(mode==='arms')lift=2.85*u
 // Boxing: the hands guard the chin; a straight from the left, one from the right, each out fast and back at once.
 const blow=mode==='box'?[bump(p,.06,.17,.2,.36),bump(p,.52,.64,.67,.86)]:[0,0]
 if(mode==='box'){yaw=.2-.3*blow[0]+.62*blow[1]-.0;turn=.12-.06*blow[0]+.26*blow[1];down=52+10*(blow[0]+blow[1]);lean=.13+.05*(blow[0]+blow[1]);back=-14*(blow[0]+blow[1])}
 const root=center.clone().add(V(side,up-down,-back).multiplyScalar(leg)),still=mode==='stand'
 // Standing: the feet under the hips and the knees not quite straight, so high are the hips then.
 const narrow=A=>.55*A.x+.45*Math.sign(A.x)*center.distanceTo(sides[0].H)
 if(still){
  root.add(by??V(0,0,40*leg)) // of the usual body, when its parts are not weighed
  root.y=Math.min(...sides.map(({H,A,th,shin})=>A.y+sqrt((.9985*(th+shin))**2-(root.x+H.x-center.x-narrow(A))**2-(root.z+H.z-center.z-A.z)**2)-(H.y-center.y)))
 }
 const hips=HIPS[mode]??.5,arch=mode==='arms'?-.12*u:mode==='jump'?-.1*bump(p,.3,.4,.5,.62):0
 const torso=g?trunk(rig,walking.g,p,walking.height(p)):transform(center,root,rot(Y,turn).multiply(rot(Z,tilt)).multiply(rot(X,lean*hips)))
 if(g)root.copy(center).applyMatrix4(torso)
 // The head keeps looking ahead; in a deep bend it only partly comes up.
 const look=max(-.8,-lean*(mode==='bend'?.25:.8)-arch)
 const spine=column(marks.spine,torso,[lean*(1-hips)+arch,yaw-turn,-tilt*(mode==='sway'?2:1.1)],[look,-yaw*.9,mode==='sway'?.5*tilt:0])
 const chest=spine[CHEST-SPINE],mats=[torso],feet=[],forces=[],hands=[],tips=[]
 for(let i=0;i<2;i++){
  const {d,H,K,A,S,E,W,th,shin,upper,lower}=sides[i]
  let footZ=0,footY=0,pitch=heel,toe=heel,contact,ank
  if(g){const s=walking.step(i,p);({pitch,toe,contact}=s);footY=s.raise;ank=s.at}
  else{
   if(mode==='lunge'&&i===ahead){footZ=LUNGE*step;footY=70*max(0,sin(Math.PI*clip(half/.38)),sin(Math.PI*clip((half-.62)/.38)))}
   if(mode==='lunge'&&i!==ahead)pitch=toe=.8*step
   if(mode==='jump'){const fly=p>=AIR&&p<LAND;footY=fly?up-roll(marks.sides[0],sides[0].A,heel).y/leg:0;toe=heel*(fly?1-.7*sin(Math.PI*(p-AIR)/(LAND-AIR)):1)}
   if(mode==='box')footZ=130*d
   contact=footY<.1
   ank=A.clone();if(still)ank.x=narrow(A)
   ank.add(V(0,footY,footZ).multiplyScalar(leg)).add(roll(marks.sides[i],A,pitch))
  }
  const hip=H.clone().applyMatrix4(torso)
  // Analytic two-link IK, knee pole points anteriorly.
  let line=ank.clone().sub(hip),length=line.length(),dir=line.normalize()
  // The last of the reach comes slowly, so a knee does not snap straight.
  if(g){const a=STRETCH*(th+shin),b=.9985*(th+shin)-a;if(length>a)length=a+b*(1-Math.exp((a-length)/b))}
  let d1=min(th+shin-.001,max(Math.abs(th-shin)+.001,length))
  const along=(th*th-shin*shin+d1*d1)/(2*d1)
  let pole=V((g?.02:mode==='deep'?.055+.45*u:.055)*d,0,1).applyAxisAngle(Y,g?turn*.5:0);pole.addScaledVector(dir,-pole.dot(dir)).normalize()
  let knee=hip.clone().addScaledVector(dir,along).addScaledVector(pole,sqrt(max(0,th*th-along*along)))
  if(length>d1||g)ank.copy(hip).addScaledVector(dir,d1)
  const foot=transform(A,ank,still?rot(Y,.1*d):rot(X,pitch))
  mats.push(orient(H,K,hip,knee),orient(K,A,knee,ank),foot);tips.push(toes(marks.sides[i],foot,toe))
  feet.push({ank,hip,knee,contact,raise:footY,ball:marks.sides[i].ball.clone().applyMatrix4(foot),heel:marks.sides[i].heel.clone().applyMatrix4(foot)})
  const q=(p+.5*i)%1,st=walking?.g.stance
  forces.push(clip(g?.12+(q<st?.6*sin(Math.PI*q/st)**.7*(mode==='walk'?.7:1):.2*sin(Math.PI*(q-st)/(1-st))):.09+down/545+.7*blow[i]+footY/540))
  let swing=reach,elbow=bent,fan=spread+lift,fold=inward
  // Arms go against the legs; the elbow opens behind and closes in front.
  if(g){const {arm,elbow:e,inward:w}=walking.g,c=-d*cos(t-.12),k=min(1.15,.55+.45*tempo);swing=arm[0]+arm[1]*k*c;elbow=e[0]+e[1]*c;fan=.14;fold=w*(.6+.4*c)}
  if(still){swing=-.02;elbow=.24;fan=.2;fold=.1}
  if(mode==='arms'){elbow=.22*(1-.6*u);fold=0}
  if(mode==='box'){const b=blow[i];swing=.55+.98*b;elbow=2.05*(1-b)+.06;fan=.2-.22*b;fold=.42*(1-b)+.05}
  const shoulder=S.clone().applyMatrix4(chest)
  const aim=(a,out)=>V(d*sin(out),-cos(out)*cos(a),cos(out)*sin(a)),carry=g?yaw*.5:mode==='box'?yaw*.35:0
  const mid=shoulder.clone().addScaledVector(aim(swing+lean*(mode==='bend'?0:.25),fan).applyAxisAngle(Y,carry),upper)
  const wrist=mid.clone().addScaledVector(aim(swing+elbow+lean*(mode==='bend'?0:.25),fan-fold).applyAxisAngle(Y,carry),lower)
  const fore=orient(E,W,mid,wrist)
  mats.push(orient(S,E,shoulder,mid),fore)
  hands.push(...fingers(marks.sides[i],W,fore,CURL[mode]??.25,mode==='box'?0:-.06-(g?.06*d*sin(t):0)))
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
  for(let n=Math.floor(from-LAND)+1;n<=Math.floor(to-LAND);n++)for(let leg of [0,1])hits.push({leg,p:n+LAND})
 }
 return hits
}
export function prepare(rig,canonical,rest,normals,graph,depths,meat,mass){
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
  muscle[j]=rig.k*(mass[j]??mass)*Math.max(2,meat[j])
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
 /** The movement of the skeleton, and of the skin unless `bare`: then that is known better already. */
 function animate(mode,prev,phase,dt,tempo,tension,clock,bare=false){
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
  if(!bare)for(let j=0;j<n;j++){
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
