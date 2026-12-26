// Joints inside the spine, hands and feet: where they are, how far each exercise bends them,
// and which of them carries each point of the skin.
import {Vector3,Matrix4,Quaternion} from 'three'
const {sin,cos,max,min}=Math,V=(...a)=>new Vector3(...a)
const clip=x=>max(0,min(1,x)),smooth=x=>clip(x)**2*(3-2*clip(x))
export const rot=(axis,angle)=>new Quaternion().setFromAxisAngle(axis,angle)
export const about=(p,q)=>new Matrix4().makeTranslation(p.x,p.y,p.z).multiply(new Matrix4().makeRotationFromQuaternion(q)).multiply(new Matrix4().makeTranslation(-p.x,-p.y,-p.z))
const X=V(1,0,0),Y=V(0,1,0),Z=V(0,0,1)

// Matrix list of one pose. 0 is the pelvis; 1 to 10 are thigh, shank, foot, upper arm and forearm per side.
export const LINKS=25,SPINE=11,CHEST=SPINE+12,HEAD=SPINE+24,HAND=SPINE+LINKS,TOES=HAND+32,COUNT=TOES+2
export const hand=side=>HAND+16*side
export const finger=(side,i,k)=>hand(side)+1+3*i+k

/** Joint centres of the scanned skeleton. Link i of the spine is vertebra sp{i}; link 24 is the head. */
export function landmarks(bones){
 const get=Object.fromEntries(bones.map(b=>[b.id,b])),P=a=>V(...a),first=id=>P(get[id].path[0]),last=id=>P(get[id].path.at(-1))
 const spine=Array.from({length:24},(_,i)=>first('sp'+i));spine.push(last('sp23'))
 const sides=['L','R'].map(s=>{
  const chains=Array.from({length:5},(_,i)=>i?[first('f'+i+1+s),first('f'+i+2+s),first('f'+i+3+s),last('f'+i+3+s)]:[first('mc0'+s),first('f01'+s),first('f02'+s),last('f02'+s)])
  const roots=Array.from({length:5},(_,i)=>first('mc'+i+s))
  const e=c=>c[1].clone().sub(c[0]).normalize(),across=chains[1][0].clone().sub(chains[4][0]).normalize()
  // The resting fingers already curve towards the palm, which gives the direction of flexion.
  const curve=V();for(const c of chains.slice(1))curve.add(c[3].clone().sub(c[2]).normalize()).sub(e(c))
  if(across.clone().cross(e(chains[2])).dot(curve)<0)across.negate()
  const palm=across.clone().cross(e(chains[2])).normalize()
  const goal=chains[4][0].clone().addScaledVector(palm,.25*chains[2][0].distanceTo(roots[2]))
  const axes=chains.map((c,i)=>i?across.clone().addScaledVector(e(c),-across.dot(e(c))).normalize():e(c).cross(goal.clone().sub(c[1])).normalize())
  const heads=[1,2,3,4,5].map(i=>last('mt'+i+s)),ball=heads.reduce((a,b)=>a.add(b),V()).multiplyScalar(.2)
  const line=last('mt5'+s).sub(last('mt1'+s)).setY(0).normalize();if(line.x<0)line.negate()
  const c=get['calc'+s].pos;let heel=V(),low=Infinity
  for(let i=0;i<c.length;i+=3)if(c[i+1]+.35*c[i+2]<low){low=c[i+1]+.35*c[i+2];heel=V(c[i],c[i+1],c[i+2])}
  return {chains,roots,axes,across,palm,ball,line,heel}
 })
 return {spine,sides}
}

// Share of the bend taken by each joint from the sacrum to the skull. Ribs keep the chest almost stiff.
const thorax=v=>Array(10).fill(v)
const BEND=[.19,.2,.18,.15,.12,.07,.05,...thorax(.004)],TWIST=[.08,.08,.1,.14,.18,.2,.14,...thorax(.008)]
const NOD=[.12,.11,.12,.12,.12,.11,.12,.18],TURN=[.05,.06,.07,.08,.09,.1,.5,.05]
/** Chain of 25 matrices above the pelvis. bend and neck are [forward, twist, side] angles in radians. */
export function column(joints,pelvis,bend,neck){
 const out=[];let m=pelvis
 for(let i=0;i<LINKS;i++){
  const [f,t,s,b]=i<17?[BEND[i],TWIST[i],BEND[i],bend]:[NOD[i-17],TURN[i-17],NOD[i-17],neck]
  m=m.clone().multiply(about(joints[i],rot(Y,b[1]*t).multiply(rot(Z,b[2]*s)).multiply(rot(X,b[0]*f))))
  out.push(m)
 }
 return out
}
const FIST=[1.3,1.65,.95],THUMB=[.32,.6,.85]
/** Hand and 15 finger matrices. curl: 0 as scanned, 1 a fist. */
export function fingers(marks,wrist,fore,curl,flex){
 const h=fore.clone().multiply(about(wrist,rot(marks.across,flex))),out=[h]
 marks.chains.forEach((c,i)=>{
  let m=h
  for(let k=0;k<3;k++){m=m.clone().multiply(about(c[k],rot(marks.axes[i],(i?FIST:THUMB)[k]*curl*(i?.88+.04*i:1))));out.push(m)}
 })
 return out
}
export const toes=(marks,foot,angle)=>foot.clone().multiply(about(marks.ball,rot(marks.line,-angle)))
/** Movement of the ankle when the foot rolls over the ball (pitch > 0) or over the heel (pitch < 0). */
export function roll(marks,ankle,pitch){
 const c=pitch>0?marks.ball:marks.heel
 return ankle.clone().sub(c).applyQuaternion(rot(X,pitch)).add(c).sub(ankle)
}

/** Up to four matrices for every skin point, smoothed along the surface. */
export function skinning(rig,rest,graph,part,blend){
 const n=graph.length,{marks,k}=rig,h=marks.spine.map(p=>p.y),mid=h.map((y,i)=>i<24?(y+h[i+1])/2:y+16*k);mid.unshift(h[0]-26*k)
 const link=i=>i<0?0:SPINE+i,p=V()
 const depth=y=>{let i=0;while(i<23&&h[i+1]<y)i++;return marks.spine[i].z}
 function torso(j){
  const y=rest[3*j+1],z=rest[3*j+2]
  // Jaw and face hang in front of the neck vertebrae but belong to the head.
  const l=y+.42*(z-depth(y))*smooth((y-h[17]+30*k)/(70*k))
  let i=0;while(i<mid.length&&mid[i]<l)i++
  if(!i)return [[0,1]];if(i===mid.length)return [[link(24),1]]
  const f=(l-mid[i-1])/(mid[i]-mid[i-1])
  return [[link(i-2),1-f],[link(i-1),f]]
 }
 const near=(p,a,b)=>{const u=b.clone().sub(a),t=clip(p.clone().sub(a).dot(u)/u.lengthSq());return p.distanceTo(a.clone().addScaledVector(u,t))}
 function arm(j,s){
  const side=rig.sides[s],m=marks.sides[s],o=5*s,dir=m.chains[2][0].clone().sub(side.W).normalize()
  p.fromArray(rest,3*j)
  const t=p.clone().sub(side.W).dot(dir)/k,f=smooth((t+20)/40)
  if(t<14)return f>0?[[5+o,1-f],[hand(s),f]]:null
  let best=Infinity,i=0
  m.chains.forEach((c,q)=>{const line=q?[m.roots[q],...c]:c;for(let a=1;a<line.length;a++){const d=near(p,line[a-1],line[a]);if(d<best){best=d;i=q}}})
  const c=m.chains[i];let at=[[hand(s),1]]
  for(let q=0;q<3;q++){
   const before=q?c[q-1]:i?m.roots[i]:side.W,along=c[q+1].clone().sub(c[q]).normalize().add(c[q].clone().sub(before).normalize()).normalize()
   const w=(q?5:i?8:13)*k,g=smooth((p.clone().sub(c[q]).dot(along)+w)/(2*w))
   if(g>0){const a=q?finger(s,i,q-1):hand(s);at=g<1?[[a,1-g],[finger(s,i,q),g]]:[[finger(s,i,q),1]]}
  }
  return at
 }
 let weights=Array.from({length:n},(_,j)=>{
  const a=Math.floor(part[j]/12),b=part[j]%12,f=blend[j],s=a>5||b>5?1:0
  if(b===5+5*s){const w=f>.999&&arm(j,s);if(w)return new Map(w)}
  if(b===3+5*s&&f>.5){
   const m=marks.sides[s],g=smooth((p.fromArray(rest,3*j).sub(m.ball).dot(m.line.clone().cross(Y))/k+12)/24)
   if(g>0)return new Map([[b,1-g],[TOES+s,g]])
  }
  const w=new Map()
  for(const [i,q] of a?[[a,1]]:b===4+5*s&&b?chestward(torso(j),f):torso(j))w.set(i,(w.get(i)??0)+q*(1-f))
  if(f)w.set(b,(w.get(b)??0)+f)
  return w
 })
 // Towards the arm the skin follows the rib cage, whatever its height.
 function chestward(w,f){const u=smooth(f*2);return [...w.map(([i,q])=>[i,q*(1-u)]),[CHEST,u]]}
 for(let pass=0;pass<8;pass++)weights=weights.map((own,i)=>{
  if(pass>3&&[...own.keys()].some(a=>a>=HAND))return own // keep fingers and toes apart
  const sum=new Map(),t=1/(2+graph[i].length)
  for(const [a,w] of own)sum.set(a,2*w*t)
  for(const j of graph[i])for(const [a,w] of weights[j])sum.set(a,(sum.get(a)??0)+w*t)
  return sum
 })
 const index=new Uint8Array(4*n),weight=new Float32Array(4*n)
 weights.forEach((w,j)=>{
  const best=[...w].sort((a,b)=>b[1]-a[1]).slice(0,4),sum=best.reduce((s,x)=>s+x[1],0)
  best.forEach(([a,q],i)=>{index[4*j+i]=a;weight[4*j+i]=q/sum})
 })
 return {index,weight}
}

/** Which matrix carries a bone, or two matrices for a disc between vertebrae. */
export function link({id,seg,side}){
 const s=side<0?1:0,o=5*s;let m
 if(m=/^sp(\d+)/.exec(id))return SPINE+ +m[1]
 if(m=/^disc(\d+)/.exec(id))return [SPINE+22-m[1],m[1]==='22'?0:SPINE+21-m[1]]
 if(m=/^rib(\d+)/.exec(id))return SPINE+16-m[1]
 if(seg==='skull')return HEAD
 if(id==='hyoid')return SPINE+20
 if(/^(ilium|sac)/.test(id))return 0
 if(seg==='trunk'||seg==='girdle')return CHEST
 if(m=/^toe/.exec(id))return TOES+s
 if(seg==='hand'){
  if(id.startsWith('mc0'))return finger(s,0,0)
  if(m=/^f(\d)(\d)/.exec(id))return finger(s,+m[1],+m[1]?m[2]-1:+m[2])
  return hand(s)
 }
 return {thigh:1,shank:2,foot:3,upper:4,fore:5}[seg]+o
}
