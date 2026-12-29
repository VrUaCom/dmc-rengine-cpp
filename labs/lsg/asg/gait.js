// Walking and running from the angles of the joints over one stride, the way they go in people: thigh against the upright,
// bend of the knee, foot against the shin (toes up is plus), in degrees. 0 is the moment the foot meets the ground.
// The curves are typical ones, drawn by hand after what gait studies describe; they are not a recording of a person.
import {roll} from './flex.js'
const {sin,cos,max,min,sqrt,PI}=Math,rad=PI/180,clip=x=>max(0,min(1,x)),smooth=x=>clip(x)**2*(3-2*clip(x))
/** A smooth closed curve through [time, value]; value and slope in time. */
export function closed(points){
 const n=points.length,t=points.map(p=>p[0]),v=points.map(p=>p[1]),T=i=>t[(i+n)%n]+Math.floor(i/n),Q=i=>v[(i+n)%n]
 const slope=v.map((_,i)=>{
  const a=(Q(i)-Q(i-1))/(T(i)-T(i-1)),b=(Q(i+1)-Q(i))/(T(i+1)-T(i)),h=T(i)-T(i-1),H=T(i+1)-T(i)
  return a*b<=0?0:3*(h+H)/((2*H+h)/a+(H+2*h)/b)            // no overshoot: a turning point stays one
 })
 return x=>{
  x-=Math.floor(x);let i=n-1;while(i>=0&&t[i]>x)i--
  const h=T(i+1)-T(i),u=(x-T(i))/h,a=slope[(i+n)%n]*h,b=slope[(i+1)%n]*h,p=Q(i),q=Q(i+1)
  return p+u*(a+u*(3*(q-p)-2*a-b+u*(2*(p-q)+a+b)))
 }
}
// stance: share of the stride on the ground. wide: ankle from the middle, mm. The rest is of the trunk and the arms, in radians and mm.
export const table={
 walk:{stance:.61,wide:78,lean:.056,sway:20,drop:.055,turn:.075,chest:.075,arm:[-.06,.3],elbow:[.3,.14],inward:.1,
  hip:[[0,28],[.1,24],[.3,6],[.5,-10],[.6,-5],[.73,17],[.86,31],[.95,30]],
  knee:[[0,4],[.07,9],[.14,15],[.24,12],[.39,4],[.5,10],[.6,35],[.71,62],[.8,50],[.9,14],[.97,3]],
  ankle:[[0,0],[.06,-6],[.15,1],[.3,6],[.45,11],[.52,6],[.62,-17],[.72,-4],[.82,1],[.93,0]]},
 run:{stance:.36,wide:55,lean:.2,sway:10,drop:.07,turn:.1,chest:.2,arm:[-.32,.62],elbow:[1.62,.16],inward:.34,
  hip:[[0,29],[.15,21],[.36,-7],[.42,-10],[.55,12],[.75,46],[.87,41]],
  knee:[[0,15],[.14,40],[.3,22],[.37,16],[.5,58],[.65,98],[.78,75],[.92,20]],
  ankle:[[0,-2],[.14,19],[.26,12],[.37,-22],[.5,-12],[.7,0],[.9,2]]},
 sprint:{stance:.27,wide:45,lean:.345,sway:6,drop:.06,turn:.14,chest:.24,arm:[-.2,.98],elbow:[1.5,.35],inward:.3,
  hip:[[0,30],[.12,10],[.27,-15],[.33,-17],[.5,25],[.68,74],[.82,62],[.92,42]],
  knee:[[0,22],[.12,32],[.27,16],[.4,80],[.55,124],[.7,96],[.85,34],[.94,20]],
  ankle:[[0,-10],[.1,14],[.27,-26],[.4,-18],[.6,0],[.85,2]]},
 knees:{stance:.4,wide:80,lean:.03,sway:14,drop:.05,turn:.05,chest:.12,arm:[-.2,.6],elbow:[1.55,.15],inward:.25,
  hip:[[0,10],[.15,8],[.3,2],[.4,1],[.58,58],[.73,94],[.88,46]],
  knee:[[0,18],[.13,26],[.3,9],[.4,9],[.58,88],[.73,104],[.88,58]],
  ankle:[[0,-10],[.13,18],[.3,7],[.4,-20],[.55,-12],[.75,0],[.9,-6]]},
 march:{stance:.6,wide:80,lean:.02,sway:18,drop:.045,turn:.05,chest:.08,arm:[.05,.62],elbow:[.16,.05],inward:.04,
  hip:[[0,23],[.1,19],[.3,4],[.5,-9],[.6,-3],[.75,64],[.84,58],[.94,30]],
  knee:[[0,3],[.1,7],[.26,4],[.42,2],[.52,14],[.62,50],[.75,88],[.84,58],[.94,10]],
  ankle:[[0,0],[.1,-9],[.3,0],[.45,9],[.55,-6],[.65,-14],[.8,0]]}}
for(const g of Object.values(table))for(const k of ['hip','knee','ankle'])g[k]=closed(g[k])
/** A leg on the ground is never straighter than this. */
export const STRETCH=.996
export const gaits=Object.keys(table)

/** Sideways, turn and lean of the pelvis at time p of the stride. */
export function pelvis(g,p){const t=2*PI*p;return {side:g.sway*sin(t+.35),tilt:g.drop*sin(t+.35),turn:-g.turn*cos(t),yaw:g.chest*cos(t)}}
/** torso(height, p): matrix of the pelvis; hip(i): the joint at rest. Everything a stride needs, once for a tempo. */
export function stride(rig,mode,tempo,torso){
 const g=table[mode],{sides,marks}=rig,N=100,reach=min(1.12,.62+.38*tempo),k=rig.leg
 const foot=(i,q)=>{
  // A slow step is a small one. On the ground a foot that is nearly flat is flat.
  const s=sides[i],u=clip((q-g.stance)/(1-g.stance)),free=smooth(u/.3)*smooth((1-u)/.3)
  const h=g.hip(q)*rad*(mode==='knees'?1:reach),b=g.knee(q)*rad*(1+.55*(reach-1)*free),raw=b-h-g.ankle(q)*rad
  const pitch=Math.sign(raw)*max(0,Math.abs(raw)-.06*(1-free)),r=roll(marks.sides[i],s.A,pitch)
  return {pitch,z:s.th*sin(h)+s.shin*sin(h-b)-r.z,y:-s.th*cos(h)-s.shin*cos(h-b)-r.y}
 }
 // How the foot goes under the hip while it stands: as near to the angles as an even ground allows.
 let S=0,c=0,xx=0,x0=0,zz=0,xz=0,n=0
 for(let i=0;i<=40;i++){const q=g.stance*i/40,u=1-2*q/g.stance,z=foot(0,q).z;n++;xx+=u*u;x0+=u;zz+=z;xz+=u*z}
 S=(n*xz-x0*zz)/(n*xx-x0*x0);c=(zz-S*x0)/n
 if(mode==='knees'){S=0}
 const ground=q=>c+S*(1-2*q/g.stance),flat=i=>sides[i].A.y,rest=(sides[0].H.y+sides[1].H.y)/2
 // The height of the hips: what the standing leg asks for, both legs in turn, and a free fall between the steps of a run.
 const need=q=>flat(0)-foot(0,q).y-rest,own=q=>q<g.stance?smooth(q/.11)*smooth((g.stance-q)/.11):0
 let high=new Float64Array(N)
 const known=Array.from({length:N},(_,j)=>{const p=j/N,a=own(p),q=(p+.5)%1,b=own(q);if(a+b<.02)return false;high[j]=((a?a*need(p):0)+(b?b*need(q):0))/(a+b);return true})
 for(let j=0;j<N;j++)if(!known[j]){let a=j;while(!known[(a+N)%N])a--;let b=j;while(!known[b%N])b++;const u=(j-a)/(b-a),time=(b-a)/N/rig.pace(mode)/tempo;high[j]=high[(a+N)%N]*(1-u)+high[b%N]*u+9810/2*time*time*u*(1-u)}
 const even=()=>{for(let pass=0;pass<14;pass++)high=high.map((h,j)=>.5*h+.25*(high[(j+1)%N]+high[(j+N-1)%N]))}
 even()
 // No leg is asked for more than its length.
 const target=(i,q,z,raise,pitch)=>{const s=sides[i],r=roll(marks.sides[i],s.A,pitch);return s.A.clone().set(s.d*g.wide*k,s.A.y+raise+r.y,rig.center.z+z+r.z)}
 const over=high.map((h,j)=>{
  const p=j/N;let less=0
  for(const i of [0,1]){const q=(p+.5*i)%1;if(q>=g.stance)continue
   const s=sides[i],a=target(i,q,ground(q),0,foot(i,q).pitch),m=torso(h,p),H=s.H.clone().applyMatrix4(m),far=STRETCH*(s.th+s.shin),wide=(H.x-a.x)**2+(H.z-a.z)**2
   less=max(less,H.y-a.y-sqrt(max(0,far*far-wide)))}
  return less
 })
 // The hips give way smoothly: the largest want of the neighbours first, then its mean.
 const R=6,span=(a,f)=>a.map((_,j)=>f(Array.from({length:2*R+1},(_,i)=>a[(j+i-R+N)%N])))
 const give=span(span(over,a=>max(...a)),a=>a.reduce((s,x,i)=>s+x*(1+cos(PI*(i-R)/(R+1))),0)/(2*R+2))
 high=high.map((h,j)=>h-give[j])
 const height=p=>{const x=(p-Math.floor(p))*N,j=Math.floor(x),f=x-j;return high[j%N]*(1-f)+high[(j+1)%N]*f}
 const lastly=foot(0,g.stance-1e-6).pitch
 /** Ankle, turn of the foot and of the toes. phase of the stride p, side i. */
 function step(i,p){
  const q=(p+.5*i)%1,f=foot(i,q)
  if(q<g.stance)return {q,contact:true,raise:0,pitch:f.pitch,toe:max(0,f.pitch),at:target(i,q,ground(q),0,f.pitch)}
  // Through the air by the angles; the ends meet the ground where it is.
  const u=(q-g.stance)/(1-g.stance),up=(i,q,p)=>rest+height(p)+foot(i,q).y-flat(i),w=smooth(u)
  const leave=foot(i,g.stance-1e-6),land=foot(i,0),t0=p-(q-g.stance),t1=p+1-q
  const z=f.z+(1-w)*(ground(g.stance)-leave.z)+w*(ground(0)-land.z)
  const y=up(i,q,p)+(1-w)*-(rest+height(t0)+leave.y-flat(i))+w*-(rest+height(t1)+land.y-flat(i))
  const pitch=f.pitch
  const least=14*k*sin(PI*u)**2,raise=y>2*least?y:least+max(0,y)**2/(4*least+1e-6)
  return {q,contact:false,raise,pitch,toe:max(0,lastly)*(1-smooth(u/.35))+max(0,land.pitch)*smooth((u-.8)/.2),at:target(i,q,z,raise,pitch)}
 }
 return {g,height,step,length:2*S/g.stance}
}
