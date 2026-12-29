// Fat, loose muscle and skin lag behind the bones. Every vertex is a damped oscillator with an exact step, as Inertia of the
// living body (src/skin_contact.cpp), but it knows two ways: along the skin a layer shears, across it the layer has to flow aside.
//   along:  a quarter of a shear wave stands in the layers, so the shift under the same push grows with the square of the
//           thickness: the more fat, the easier it goes sideways.
//   across: fat hardly changes its volume, so a thin layer is many times stiffer than along; a thick one gives way more.
const {max,min,sqrt,exp,sin,cos,tanh,PI}=Math
/** How springy the pad of breast and buttock is at each point against the usual one, 1 where there is none. */
export const padFirm=(pads,genes)=>Float32Array.from(pads.breast,(b,i)=>{const g=.45*pads.glute[i];return b+g>.01?(b*genes.b_firm+g*genes.g_firm)/(b+g)/100:1})
/** The same for all the fat, with how soft the genes make it: below 1 it is soft, above 1 it springs back. */
export const fatFirm=(pads,genes)=>padFirm(pads,genes).map(k=>100*k/genes.p_fat)
export class Tissue{
 constructor(graph){
  const n=this.n=graph.length;this.first=new Int32Array(n+1);graph.forEach((g,i)=>this.first[i+1]=this.first[i]+g.length);this.near=new Int32Array(this.first[n]);graph.forEach((g,i)=>this.near.set(g,this.first[i]))
  for(const k of ['fat','meat','pad','firm','hold'])this[k]=new Float32Array(n)
  for(const k of ['place','speed','offset','rate','next','rest','restN'])this[k]=new Float32Array(3*n)
  this.ready=0;this.moving=0
 }
 /** Layers in mm: fat, muscle, pad (breast, buttock) with its firmness; hold 0..1, how much of it may move. rest: positions and normals. */
 set({fat,meat,pad,firm,hold,rest,normals,genes,tight,density=1}){
  this.fat.set(fat);this.meat.set(meat);this.pad.set(pad);this.firm.set(firm);this.hold.set(hold);this.rest.set(rest);this.restN.set(normals)
  this.soft=genes.p_fat/100;this.side=genes.p_side/100;this.muscle=genes.p_muscle/100;this.skin=genes.p_skin/100;this.damp=genes.p_damp/100;this.tight=tight;this.density=density
  this.reset()
 }
 reset(){this.ready=0;this.moving=0;this.offset.fill(0);this.rate.fill(0)}
 /** rad/s along and across the skin, and how far it may go: also what the checks ask. */
 at(i,tense){
  const fat=this.fat[i],meat=this.meat[i],pad=this.pad[i],weight=sqrt(this.density)
  const base=fat*sqrt(this.soft)/1.3,m=meat/((2+6*tense)*sqrt(this.muscle)),p=pad*sqrt(this.soft)/(1.05*sqrt(this.firm[i])),deep=fat+pad
  const along=.001*weight*max(4,base*sqrt(this.side)+m+p*sqrt(this.side)),across=.001*weight*max(4,base+m+p)
  // Skin drawn over the layers holds them back, the taut one more.
  const sheet=(12*sqrt(this.skin)*(.4+1.2*this.tight))**2
  return {along:sqrt((PI/(2*along))**2+sheet),across:sqrt((PI/(2*across)*(1.25+26/(deep+7)))**2+sheet),most:(.35*fat+.14*meat*(1-tense)+.5*pad)*min(1.5,.6+.4/sqrt(this.skin))+.2}
 }
 /** x: the skin as the bones carry it. tense(i) 0..1. shake: mm/s2 felt by the tissue on top. */
 step(x,normals,dt,tense,shake=null){
  const {n,place,speed,offset,rate,first,near,rest,restN,hold}=this
  if(!(dt>0))return
  if(!this.ready){place.set(x);speed.fill(0);offset.fill(0);rate.fill(0);this.ready=1;this.moving=0;return}
  dt=min(dt,.12);const push=[0,0,0],gravity=9810
  for(let v=0;v<n;v++){
   const i=3*v
   for(let k=0;k<3;k++){const s=(x[i+k]-place[i+k])/dt;push[k]=this.ready>1?(speed[i+k]-s)/dt:0;place[i+k]=x[i+k];speed[i+k]=s}
   if(hold[v]<=.01)continue
   if(shake)for(let k=0;k<3;k++)push[k]+=shake[k]
   const a=normals[i],b=normals[i+1],c=normals[i+2],A=restN[i],B=restN[i+1],C=restN[i+2],j=3*near[first[v]]
   // Gravity is part of the resting shape. When the body turns, tissue hangs a new way.
   {let ux=x[j]-x[i],uy=x[j+1]-x[i+1],uz=x[j+2]-x[i+2],q=ux*a+uy*b+uz*c;ux-=q*a;uy-=q*b;uz-=q*c;let l=sqrt(ux*ux+uy*uy+uz*uz)||1;ux/=l;uy/=l;uz/=l
    let Ux=rest[j]-rest[i],Uy=rest[j+1]-rest[i+1],Uz=rest[j+2]-rest[i+2];q=Ux*A+Uy*B+Uz*C;Ux-=q*A;Uy-=q*B;Uz-=q*C;l=sqrt(Ux*Ux+Uy*Uy+Uz*Uz)||1;Ux/=l;Uy/=l;Uz/=l
    const g=gravity,wy=c*ux-a*uz,Wy=C*Ux-A*Uz,wx=b*uz-c*uy,wz=a*uy-b*ux
    push[0]+=g*(B*a+Uy*ux+Wy*wx);push[1]+=g*(B*b+Uy*uy+Wy*wy)-g;push[2]+=g*(B*c+Uy*uz+Wy*wz)}
   let X=push[0],Y=push[1],Z=push[2];const s=sqrt(X*X+Y*Y+Z*Z);if(s>60000){const q=60000/s;X*=q;Y*=q;Z*=q}
   const t=min(1,max(0,tense(v))),{along,across,most}=this.at(v,t),loss=min(.95,(.2+.25*t)*this.damp),free=sqrt(1-loss*loss)
   // Exact answer of an oscillator for a push that is constant during the frame: once along the skin, once across it.
   const pn=X*a+Y*b+Z*c,ox=offset[i],oy=offset[i+1],oz=offset[i+2],on=ox*a+oy*b+oz*c,rx=rate[i],ry=rate[i+1],rz=rate[i+2],rn=rx*a+ry*b+rz*c
   const d=loss*along,o=free*along,f=exp(-d*dt),co=f*cos(o*dt),si=f*sin(o*dt),g=1/(along*along)
   const D=loss*across,O=free*across,F=exp(-D*dt),Co=F*cos(O*dt),Si=F*sin(O*dt),G=pn/(across*across),E=on-G,H=(rn+E*D)/O
   let cross=G+E*Co+H*Si,fast=H*O*Co-E*O*Si-(E*Co+H*Si)*D
   // Across the skin there is less way: the layer is pressed or thinned, not sheared.
   const end=most*hold[v],lim=.21*end;if(Math.abs(cross)>lim){const to=Math.sign(cross)*(lim+lim*tanh((Math.abs(cross)-lim)/lim));fast*=to/cross;cross=to}
   let len=0
   for(let k=0;k<3;k++){
    const n=k===0?a:k===1?b:c,goal=((k===0?X:k===1?Y:Z)-pn*n)*g,e=(k===0?ox:k===1?oy:oz)-on*n-goal,h=((k===0?rx:k===1?ry:rz)-rn*n+e*d)/o,w=e*co+h*si
    const q=goal+w+cross*n;offset[i+k]=q;rate[i+k]=h*o*co-e*o*si-w*d+fast*n;len+=q*q
   }
   // Tissue gets stiffer as it stretches.
   len=sqrt(len);if(len>.5*end){const q=(.5*end+.5*end*tanh((len-.5*end)/(.5*end)))/len;for(let k=0;k<3;k++){offset[i+k]*=q;rate[i+k]*=q}}
  }
  // Neighbours pull each other, so waves travel and a soft part moves as one.
  const even=.6*(1-exp(-45*dt*sqrt(this.skin)))
  for(const name of ['offset','rate'])for(let pass=0;pass<2;pass++){
   const from=this[name],to=this.next
   for(let v=0;v<n;v++){const i=3*v;if(hold[v]<=.01){to[i]=to[i+1]=to[i+2]=0;continue}
    let X=0,Y=0,Z=0;const e=first[v+1],m=e-first[v];for(let h=first[v];h<e;h++){const j=3*near[h];X+=from[j];Y+=from[j+1];Z+=from[j+2]}
    to[i]=from[i]*(1-even)+X*even/m;to[i+1]=from[i+1]*(1-even)+Y*even/m;to[i+2]=from[i+2]*(1-even)+Z*even/m}
   this[name]=to;this.next=from
  }
  let fast=0;for(let i=0;i<3*n;i++)fast=max(fast,Math.abs(this.rate[i]))
  this.moving=fast;this.ready=2
 }
 /** A blow: speed in mm/s given to the tissue around a point; share(i) 0..1. */
 kick(share,x,y,z){for(let v=0;v<this.n;v++){const s=share(v)*this.hold[v];if(s>.01){this.rate[3*v]+=s*x;this.rate[3*v+1]+=s*y;this.rate[3*v+2]+=s*z}}this.moving=1e3}
}
