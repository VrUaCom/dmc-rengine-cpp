// Moves the skeleton of a loaded model by the poses of our own, whatever its proportions are; chains of a second model (a coat) hang and swing.
import {Vector3,Quaternion,Matrix4} from 'three'
import {limbs} from './mod-file.js'
import {stance,joints as ours} from './stance.js'
import {hand,SPINE,CHEST,HEAD,TOES} from './flex.js'
const V=(...a)=>new Vector3(...a),between=(a,b)=>new Quaternion().setFromUnitVectors(a.clone().normalize(),b.clone().normalize())
/** null when the first model is no body with four limbs. */
export function puppet(file){
 const body=file.models[0],L=limbs(body.joints);if(!L)return null
 const rest=body.joints.map(j=>V(...j.pos)),rig=ours(),N=rest.length,by=new Int16Array(N).fill(-1),turn=rest.map(()=>new Quaternion()),{arms,legs}=L
 // The trunk: hips with the pelvis, chest with the chest, and what lies between or above on the vertebrae.
 const ups=k=>{const p=[];while(k>=0){p.push(k);k=body.joints[k].up}return p},line=ups(arms.both).reverse(),low=line.indexOf(legs.both)
 line.forEach((k,i)=>by[k]=i<=low?0:k===arms.both?CHEST:SPINE+Math.round(6*(i-low)/(line.length-1-low)))
 const top=rest.reduce((b,p,k)=>p.y>rest[b].y?k:b,0),neck=ups(top).reverse().filter(k=>L.of[k]==='head')
 neck.forEach((k,i)=>by[k]=i?HEAD:SPINE+19)
 for(const [side,i] of [['l',0],['r',1]]){
  const o=5*i,s=rig.sides[i],a=arms[side],g=legs[side],[S,E,W]=a.slice(-3),[H,K,A]=g,dir=(p,q)=>rest[q].clone().sub(rest[p])
  for(const k of a.slice(0,-3))by[k]=CHEST
  by[S]=4+o;by[E]=5+o;by[W]=hand(i);by[H]=1+o;by[K]=2+o;by[A]=3+o;for(const k of g.slice(3))by[k]=TOES+i
  // At rest its limbs point elsewhere than ours: turned first onto ours, each joint after the one above it.
  const chain=(p,q,r,from,to1,to2)=>{turn[p]=between(dir(p,q),to1);turn[q]=between(dir(q,r).applyQuaternion(turn[p]),to2).multiply(turn[p])}
  chain(S,E,W,0,s.E.clone().sub(s.S),s.W.clone().sub(s.E));turn[W]=turn[E].clone();chain(H,K,A,0,s.K.clone().sub(s.H),s.A.clone().sub(s.K))
 }
 const order=body.joints.order,at=rest.map(p=>p.clone()),rot=rest.map(()=>new Quaternion()),leg=i=>[...legs[i?'r':'l']]
 const span=(p,q)=>rest[p].distanceTo(rest[q]),size=[0,1].reduce((s,i)=>s+span(leg(i)[0],leg(i)[1])+span(leg(i)[1],leg(i)[2]),0)/rig.sides.reduce((s,a)=>s+a.th+a.shin,0)
 const move=(m,j,p)=>V(...[0,4,8].map(r=>m[12*j+r]*p.x+m[12*j+r+1]*p.y+m[12*j+r+2]*p.z+m[12*j+r+3]))
 const spin=(m,j)=>{const o=12*j;return new Quaternion().setFromRotationMatrix(new Matrix4().set(m[o],m[o+1],m[o+2],0,m[o+4],m[o+5],m[o+6],0,m[o+8],m[o+9],m[o+10],0,0,0,0,1))}
 function put(m){
  if(!m){rest.forEach((p,k)=>{at[k].copy(p);rot[k].identity()});return}
  for(const k of order){const up=body.joints[k].up
   if(by[k]>=0)rot[k].copy(spin(m,by[k])).multiply(turn[k]);else if(up>=0)rot[k].copy(rot[up]);else rot[k].identity()
   if(up<0)at[k].copy(rest[k]);else at[k].copy(rest[k]).sub(rest[up]).applyQuaternion(rot[up]).add(at[up])}
  // The hips go as ours do, by the length of the legs; then the lower foot stands where ours stands.
  const c=rig.center,goal=move(m,0,c).sub(c).multiplyScalar(size).add(rest[legs.both]),shift=goal.sub(at[legs.both])
  const own=Math.min(...[0,1].map(i=>at[leg(i)[2]].y-rest[leg(i)[2]].y)),our=Math.min(...rig.sides.map((s,i)=>move(m,3+5*i,s.A).y-s.A.y))*size
  shift.y=our-own;for(const p of at)p.add(shift)
 }
 // The rest of the models hang on the chest. A chain: joints that follow one another below the root.
 const host=arms.both,hung=file.models.slice(1).map(m=>{
  const home=m.joints.map(j=>V(...j.pos).add(rest[host])),up=m.joints.map(j=>j.up),n=home.length,held=home.map((_,k)=>up[k]<0||up[up[k]]<0),deep=home.map((_,k)=>{let d=0;while(up[k]>=0){k=up[k];d++}return d})
  const next=home.map((_,k)=>up.findIndex((u,q)=>u===k&&home[q].distanceTo(home[k])>1e-3)),ties=[]
  for(let k=0;k<n;k++)if(!held[k])home.map((p,q)=>[p.distanceTo(home[k]),q]).filter(([,q])=>q!==k&&deep[q]===deep[k]).sort((a,b)=>a[0]-b[0]).slice(0,2).forEach(([d,q])=>{if(!ties.some(t=>t[0]===q&&t[1]===k))ties.push([k,q,d])})
  // Down to the hips it is worn, and keeps its form; below them it hangs.
  const waist=rest[legs.both].y,firm=home.map(p=>{const t=Math.max(0,Math.min(1,(p.y-waist+.06*(rest[host].y-waist))/(.35*(rest[host].y-waist))));return .012+.4*t})
  return {firm,order:m.joints.order??[],home,up,held,next,ties,now:home.map(p=>p.clone()),was:home.map(p=>p.clone()),rot:home.map(()=>new Quaternion())}})
 // Legs and hips as rounded rods, as thick as the points they carry; nothing is pushed further out than it hangs at rest.
 const rods=[0,1].flatMap(i=>{const [H,K,A]=leg(i);return [[H,K],[K,A]]}).map(([a,b])=>{
  const far=[],w=rest[b].clone().sub(rest[a]),l=w.lengthSq(),p=V();for(const o of body.objects)for(let v=0;v<o.pos.length/3;v++)for(let h=0;h<3;h++)if(o.joint[3*v+h]===a&&o.share[3*v+h]>.6){p.fromArray(o.pos,3*v).sub(rest[a]);const t=p.dot(w)/l;if(t>.15&&t<.85)far.push(p.addScaledVector(w,-t).length())}
  far.sort((x,y)=>x-y);return {a,b,r:(far[Math.floor(far.length*.95)]??0)*1.12}})
 // The trunk is no round rod, but what hung before it at rest must not sink into it either.
 rods.push({a:legs.both,b:host,r:Infinity})
 const nearest=(p,a,b)=>{const w=b.clone().sub(a),t=Math.max(0,Math.min(1,p.clone().sub(a).dot(w)/w.lengthSq()));return a.clone().addScaledVector(w,t)}
 for(const h of hung)h.room=h.home.map(p=>rods.map(q=>Math.min(q.r,p.distanceTo(nearest(p,rest[q.a],rest[q.b])))))
 const tall=Math.max(1e-3,rest[top].y-Math.min(...rest.map(p=>p.y))),G=981*tall/170,STEP=1/90
 const placed=(h,k)=>h.home[k].clone().sub(rest[host]).applyQuaternion(rot[host]).add(at[host])
 function swing(h,dt){
  const aim=h.home.map((_,k)=>placed(h,k))
  if(!dt){aim.forEach((p,k)=>{h.now[k].copy(p);h.was[k].copy(p)})}
  for(let n=Math.min(6,Math.ceil(dt/STEP-1e-6));n>0;n--){
   h.now.forEach((p,k)=>{if(h.held[k]){p.copy(aim[k]);h.was[k].copy(p);return}const v=p.clone().sub(h.was[k]).multiplyScalar(.965);h.was[k].copy(p);p.add(v);p.y-=G*STEP*STEP;p.addScaledVector(aim[k].clone().sub(p),h.firm[k])})
   for(let r=0;r<6;r++){
    for(const [a,b,d] of h.ties){const w=h.now[b].clone().sub(h.now[a]),l=w.length();if(l>1e-6){w.multiplyScalar((l-d)/l*(l>d?.2:.05));if(!h.held[a])h.now[a].add(w);if(!h.held[b])h.now[b].sub(w)}}
    h.now.forEach((p,k)=>{if(h.held[k])return;rods.forEach((q,i)=>{const c=nearest(p,at[q.a],at[q.b]),w=p.clone().sub(c),l=w.length(),d=h.room[k][i];if(l<d&&l>1e-6)p.addScaledVector(w,(d-l)/l)})})
    for(const k of h.order)if(!h.held[k]){const a=h.now[h.up[k]],w=h.now[k].clone().sub(a),l=w.length();if(l>1e-6)h.now[k].copy(a).addScaledVector(w,h.home[k].distanceTo(h.home[h.up[k]])/l)}
   }
  }
  for(const k of h.order){const c=h.next[k],u=h.up[k];if(c<0||h.held[c]){h.rot[k].copy(c<0&&u>=0?h.rot[u]:rot[host]);continue}
   const w=h.home[c].clone().sub(h.home[k]).applyQuaternion(rot[host]);h.rot[k].copy(between(w,h.now[c].clone().sub(h.now[k]))).multiply(rot[host])}
 }
 const matrices=(home,now,turned,off)=>{const out=new Float32Array(12*home.length),m=new Matrix4();home.forEach((p,k)=>{m.makeRotationFromQuaternion(turned[k]);const e=m.elements,q=p.clone().applyQuaternion(turned[k]),t=now[k].clone().sub(q).toArray(),b=off?off.clone().applyQuaternion(turned[k]).toArray():[0,0,0];for(let r=0;r<3;r++){for(let c=0;c<3;c++)out[12*k+4*r+c]=e[4*c+r];out[12*k+4*r+3]=t[r]+b[r]}});return out}
 return {rest,at,host,limbs:L,hung,
  /** The matrices of all models for a moment of a movement; dt 0 lays the chains anew. */
  frame(mode,moment,dt=0){
   put(mode==='rest'?null:stance({mode,moment}));const out=[matrices(rest,at,rot)]
   for(const h of hung){swing(h,mode==='rest'?0:dt);out.push(matrices(h.home,h.now,h.rot,rest[host]))}
   return out}}
}
/** Points and normals of one part carried by its joints. */
export function carry(o,pos,m,out,nor){
 for(let i=0;i<pos.length;i+=3){let x=0,y=0,z=0,a=0,b=0,c=0
  for(let h=0;h<3;h++){const s=o.share[i+h];if(!s)continue;const k=12*o.joint[i+h],p=pos[i],q=pos[i+1],r=pos[i+2],u=o.nor[i],v=o.nor[i+1],w=o.nor[i+2]
   x+=s*(m[k]*p+m[k+1]*q+m[k+2]*r+m[k+3]);y+=s*(m[k+4]*p+m[k+5]*q+m[k+6]*r+m[k+7]);z+=s*(m[k+8]*p+m[k+9]*q+m[k+10]*r+m[k+11])
   a+=s*(m[k]*u+m[k+1]*v+m[k+2]*w);b+=s*(m[k+4]*u+m[k+5]*v+m[k+6]*w);c+=s*(m[k+8]*u+m[k+9]*v+m[k+10]*w)}
  out[i]=x;out[i+1]=y;out[i+2]=z;const l=Math.hypot(a,b,c)||1;nor[i]=a/l;nor[i+1]=b/l;nor[i+2]=c/l}
}
