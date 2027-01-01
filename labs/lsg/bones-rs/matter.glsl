// What a bone is made of, as a formula of the place in it. No pictures: every number comes from the point, the bone's own
// number and the size of a pixel. The same formulas in Rust: src/matter.rs; matter.points holds the values both must give.
// Lengths are millimetres in the frame in which the bone was grown, so the pattern moves with the bone.
uint boneMix(uint h){ h^=h>>15; h*=0x2C9277B5u; h^=h>>13; h*=0x5F356495u; h^=h>>16; return h; }
uint boneCell(ivec3 c,uint seed){ return boneMix(uint(c.x)*0x9E3779B1u^boneMix(uint(c.y)*0x85EBCA77u^boneMix(uint(c.z)*0xC2B2AE3Du^seed))); }
float boneRnd(uint h){ return float(h>>8)/16777216.; }
// Turned away from the axes, so that no edge of the noise's own grid shows.
const mat3 BONE_TURN=mat3(.36,.48,.8,-.8,.6,0.,-.48,-.64,.6);
// Smooth noise from 0 to 1 in w, its slope in xyz.
vec4 boneNoise(vec3 p,uint seed){
  vec3 f=floor(p),t=p-f; ivec3 c=ivec3(f); vec3 u=t*t*t*(t*(t*6.-15.)+10.),s=30.*t*t*(t*(t-2.)+1.); float v[8];
  for(int i=0;i<8;i++) v[i]=boneRnd(boneCell(c+ivec3(i&1,(i>>1)&1,i>>2),seed));
  float a=v[0],b=v[1]-v[0],d=v[2]-v[0],e=v[4]-v[0],k=v[0]-v[1]-v[2]+v[3],l=v[0]-v[2]-v[4]+v[6],m=v[0]-v[1]-v[4]+v[5],n=-v[0]+v[1]+v[2]-v[3]+v[4]-v[5]-v[6]+v[7];
  return vec4(s*vec3(b+k*u.y+m*u.z+n*u.y*u.z,d+l*u.z+k*u.x+n*u.z*u.x,e+m*u.x+l*u.y+n*u.x*u.y),a+b*u.x+d*u.y+e*u.z+k*u.x*u.y+l*u.y*u.z+m*u.z*u.x+n*u.x*u.y*u.z); }
// A round room in the bone, one at most in a cell and never across its walls. Middle in xyz, radius in w, 0 where there is none.
vec4 boneRoom(vec3 p,float cell,float least,float most,float share,uint seed){
  ivec3 c=ivec3(floor(p/cell)); uint h=boneCell(c,seed); if(boneRnd(h)>=share) return vec4(0.);
  float a=boneRnd(boneMix(h+1u)),r=least+(most-least)*a*a*a; vec3 j=vec3(boneRnd(boneMix(h+2u)),boneRnd(boneMix(h+3u)),boneRnd(boneMix(h+4u)));
  return vec4((vec3(c)+.5)*cell+(j-.5)*(cell-2.*r),r); }
struct BoneMatter { vec3 at,n,tone; float rough,light,deep; };
// p: point of the smooth surface, n: its normal, v: the way of the look, l: the way to the light, all in the frame of the bone.
// axis: the long way of the bone. ends: 0 in the middle of a shaft, 1 at a joint or in a flat or short bone. pix: a pixel in mm.
BoneMatter boneMatter(vec3 p,vec3 n,vec3 v,vec3 l,vec3 axis,float ends,uint seed,float pix){
  // A layer leaves the picture before its grains grow smaller than a pixel.
  #define SEEN(size) (1.-smoothstep(.3,.9,pix/(size)))
  vec3 q=p+dot(p,axis)*axis*(-.86); vec3 g=vec3(0.);
  vec3 w=BONE_TURN*p; vec4 wide=boneNoise(w/9.,seed+11u),wear=boneNoise(w/23.,seed+12u),hold=boneNoise(p/2.1,seed+13u);
  g+=wide.xyz*BONE_TURN*(.55/9.);
  float grip=smoothstep(.5,.75,wear.w)*(.35+.65*ends); g+=hold.xyz*(.3/2.1)*grip*SEEN(2.1);
  float k=SEEN(.5); float fibre=.5;
  if(k>0.){ vec4 f=boneNoise(q/.5,seed+14u); fibre=mix(.5,f.w,k); vec3 s=f.xyz/.5; s+=dot(s,axis)*axis*(-.86); g+=s*.026*k*(1.-.6*ends); }
  // Beds of the small vessels: lines where a slow noise passes its middle value.
  float bed=0.; k=SEEN(.8)*smoothstep(.3,.55,wear.w); if(k>0.) k*=smoothstep(.45,.62,boneNoise(w.zxy/10.,seed+19u).w);
  if(k>0.){ vec4 way=boneNoise(w/15.+boneNoise(p/5.,seed+15u).xyz*.09,seed+16u); way.xyz=way.xyz*BONE_TURN; float off=(way.w-.5)*15./max(length(way.xyz),.25);
   if(abs(off)<.45){ float x=off/.45,y=1.-x*x; bed=y*y*k; g+=way.xyz/max(length(way.xyz),.25)*(4.*x*y*.17/.45)*k; } }
  // Hairlines of dry bone.
  float line=0.; k=SEEN(.16); if(k>0.){ vec4 w=boneNoise(q/6.+vec3(hold.w*.12),seed+17u); float x=abs(w.w-.5)*6./max(length(w.xyz),.3); line=(1.-smoothstep(.02,.1,x))*k*smoothstep(.55,.7,boneNoise(p/7.,seed+18u).w); }
  vec3 m=normalize(n-(g-n*dot(g,n)));
  // The rooms: where the surface cuts one, the look goes in and meets its far wall. One equation, no steps.
  vec4 room[3]; float seen[3];
  seen[0]=SEEN(1.); seen[1]=SEEN(.45); seen[2]=SEEN(.16);
  room[0]=room[1]=room[2]=vec4(0.);
  if(seen[0]>0.) room[0]=boneRoom(p,11.,.45,1.5,.45,seed+21u); if(seen[1]>0.) room[1]=boneRoom(p+3.1,2.4,.12,.75,mix(.22,.85,ends),seed+22u); if(seen[2]>0.) room[2]=boneRoom(p-1.7,.85,.05,.24,mix(.4,.9,ends),seed+23u);
  room[1].xyz-=3.1; room[2].xyz+=1.7;
  vec3 at=p,wall=m; float part=0.;
  for(int turn=0;turn<2;turn++) for(int i=0;i<3;i++) if(room[i].w>0.&&seen[i]>0.){
    vec3 d=at-room[i].xyz; float in2=room[i].w*room[i].w-dot(d,d); if(in2<=0.) continue;
    // the rim is softened over a pixel
    if(turn==0) part=max(part,seen[i]*clamp((room[i].w-length(d))/max(pix,.03),0.,1.));
    float b=dot(d,v); at+=v*(sqrt(b*b+in2)-b); wall=(room[i].xyz-at)/room[i].w; }
  float deep=max(0.,dot(p-at,n)),lit=1.;
  if(deep>0.){ float up=dot(l,n); lit=0.;
    if(up>.02){ vec3 o=at+l*(deep/up); for(int i=0;i<3;i++) if(room[i].w>0.) lit=max(lit,smoothstep(-.08,.08,(room[i].w-length(o-room[i].xyz))/room[i].w)); } }
  // Colour: from yellow to pale ivory by slow noise, darker where the bone is rough, dark brown in its rooms.
  float far=.4*wide.w+.4*wear.w+.2*hold.w; vec3 tone=mix(vec3(.85,.755,.585),vec3(.93,.88,.785),smoothstep(.2,.75,far));
  tone=mix(tone,vec3(.71,.55,.36),.5*grip*(1.-hold.w)); tone*=.965+.07*fibre; tone=mix(tone,tone*vec3(.78,.62,.52),.55*bed); tone=mix(tone,vec3(.25,.17,.11),.6*line);
  // What is too small to be seen still darkens the whole.
  tone*=1.-.10*ends*(1.-seen[1])-.05*(1.-seen[2]);
  vec3 hole=mix(vec3(.47,.30,.19),vec3(.20,.085,.055),clamp(deep/1.2,0.,1.));
  BoneMatter o; o.at=mix(p,at,part); o.n=normalize(mix(m,wall,part*step(1e-4,deep))); o.tone=mix(tone,hole,part*clamp(deep/.25,0.,1.));
  o.light=mix(1.,lit*(1.-.3*clamp(deep,0.,1.)),part); o.rough=clamp(.50+.22*grip+.12*(fibre-.5)+.3*part-.1*wear.w,.3,.95); o.deep=deep*part; return o; }
// Under the crust: struts and marrow rooms. depth: how far under the smooth surface. Below 0 is bone; for a cut or a broken edge.
float boneInside(vec3 p,float depth,float ends,uint seed){
  float crust=mix(4.2,1.1,ends)*(.8+.4*boneNoise(p/8.,seed+31u).w); if(depth<crust) return max(-depth,depth-crust);
  vec3 q=(p+(vec3(boneNoise(p/2.7,seed+32u).w,boneNoise(p/2.7,seed+33u).w,boneNoise(p/2.7,seed+34u).w)-.5)*2.2)*3.3;
  float g=abs(dot(sin(q),cos(q.yzx)))-mix(.62,.40,smoothstep(0.,6.,depth-crust))*smoothstep(0.,1.,ends*1.6+.55-(depth-crust)*(1.-ends)*.35);
  return g/(3.3*1.5); }
