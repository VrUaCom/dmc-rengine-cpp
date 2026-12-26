// The scanned skeleton (skeleton.json, made by skeleton.py) fitted to the current DNA profile.
// BodyParts3D, © The Database Center for Life Science licensed under CC Attribution 4.0 International
import {Matrix4,Quaternion,Triangle,Vector3} from 'three'
import scan from './skeleton.json'
const V=(...a)=>new Vector3(...a)
const bytes=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0)).buffer
const index=new Uint16Array(bytes(scan.tri)),cache={}
export const credit=scan.source
const points=sex=>cache[sex]??=Float32Array.from(new Int16Array(bytes(scan[sex])),x=>x*scan.unit)
// Bones outside the thickness gene: it describes the trunk and limbs, not the head.
const plain=b=>b.seg==='skull'||b.kind!=='bone'

function normals(p,tri){
 const n=new Float32Array(p.length)
 for(let f=0;f<tri.length;f+=3){
  const [a,b,c]=[tri[f]*3,tri[f+1]*3,tri[f+2]*3]
  const x=p[b]-p[a],y=p[b+1]-p[a+1],z=p[b+2]-p[a+2],u=p[c]-p[a],v=p[c+1]-p[a+1],w=p[c+2]-p[a+2]
  const q=[y*w-z*v,z*u-x*w,x*v-y*u]
  for(const i of [a,b,c])for(let h=0;h<3;h++)n[i+h]+=q[h]
 }
 for(let i=0;i<n.length;i+=3){const l=Math.hypot(n[i],n[i+1],n[i+2])||1;for(let h=0;h<3;h++)n[i+h]/=l}
 return n
}
/** Every bone of the body in millimetres. Paired bones are stored once and mirrored. */
export function skeleton({sex,warp,scale,thick}){
 const src=points(sex),guides=scan[sex+'Guides'],out=[]
 let at=0,face=0
 for(const b of scan.bones){
  const base=src.subarray(at*3,(at+b.n)*3),faces=index.subarray(face,face+b.t*3);at+=b.n;face+=b.t*3
  const paired=b.id.endsWith('L')
  for(const side of paired?[1,-1]:[0]){
   const d=side||1,id=paired?b.id.slice(0,-1)+(d>0?'L':'R'):b.id
   const pos=new Float32Array(base.length),tri=faces.slice()
   for(let i=0;i<pos.length;i+=3)pos.set(warp([d*base[i],base[i+1],base[i+2]]),i)
   if(d<0)for(let f=0;f<tri.length;f+=3){const t=tri[f];tri[f]=tri[f+1];tri[f+1]=t}
   const g=guides[b.id],k=plain(b)?1:thick,grow=(k-1)*Math.min(12,Math.min(...g.r))*scale
   if(grow){const n=normals(pos,tri);for(let i=0;i<pos.length;i++)pos[i]+=n[i]*grow}
   out.push({id,name:d<0?b.name.replace(/Л$/,'П'):b.name,seg:b.seg,kind:b.kind,side,pos,tri,nor:normals(pos,tri),
    path:g.path.map(([x,y,z])=>warp([d*x,y,z])),r:g.r.map(r=>r*scale*k)})
  }
 }
 return out
}
/** Closest point on the surface of a bone. */
export function nearest(bone,p){
 const {pos,tri}=bone,q=V(),hit=V(),t=new Triangle();let best=Infinity
 for(let f=0;f<tri.length;f+=3){
  // A corner farther than the best distance plus the longest edge cannot win.
  const i=tri[f]*3,far=Math.hypot(pos[i]-p.x,pos[i+1]-p.y,pos[i+2]-p.z)
  if(far-(bone.edge??=longest(bone))>best)continue
  t.a.fromArray(pos,i);t.b.fromArray(pos,tri[f+1]*3);t.c.fromArray(pos,tri[f+2]*3)
  t.closestPointToPoint(p,q);const d=q.distanceTo(p)
  if(d<best){best=d;hit.copy(q)}
 }
 return hit
}
function longest({pos,tri}){
 let m=0
 for(let f=0;f<tri.length;f+=3)for(let h=0;h<3;h++){
  const a=tri[f+h]*3,b=tri[f+(h+1)%3]*3;m=Math.max(m,Math.hypot(pos[a]-pos[b],pos[a+1]-pos[b+1],pos[a+2]-pos[b+2]))
 }
 return m
}
const about=(p,q)=>new Matrix4().makeTranslation(p.x,p.y,p.z).multiply(new Matrix4().makeRotationFromQuaternion(q)).multiply(new Matrix4().makeTranslation(-p.x,-p.y,-p.z))
const turn=m=>new Quaternion().setFromRotationMatrix(m)
/** Bone matrices for the segment matrices of motion.js pose(): trunk, then thigh, shank, foot, upper arm and forearm per side. */
export function drive(rig,mats){
 const torso=mats[0],inverse=torso.clone().invert()
 const sides=rig.sides.map((s,i)=>{
  const [thigh,shank,foot,upper,fore]=mats.slice(1+5*i,6+5*i)
  // The patellar ligament does not stretch, so the kneecap follows the tibia around the knee.
  const bend=turn(thigh.clone().invert().multiply(shank))
  const patella=thigh.clone().multiply(about(s.K,new Quaternion().slerp(bend,.7)))
  // The scapula takes part of the arm's motion and keeps its socket at the shoulder joint.
  const lift=turn(inverse.clone().multiply(upper))
  const scapula=torso.clone().multiply(about(s.S,new Quaternion().slerp(lift,.2)))
  return {thigh,shank,foot,upper,fore,hand:fore,patella,scapula}
 })
 return bone=>{
  if(!bone.side)return torso
  const m=sides[bone.side>0?0:1]
  return /^pat[LR]$/.test(bone.id)?m.patella:/^sc[LR]$/.test(bone.id)?m.scapula:m[bone.seg]??torso
 }
}
