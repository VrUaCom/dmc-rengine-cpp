// Where muscles hold on: the last fibres of every muscle, from its end to the bone or the sinew they go into.
// Every fibre is noise in the shader, on one band of triangles for each end, so all of them cost one call and need no blending.
import * as T from 'three'

const HEAD=`attribute vec3 tone;attribute vec3 way;varying vec3 vTone,vWay,vEye;
void main(){vTone=tone;vWay=way;vec4 p=modelViewMatrix*vec4(position,1.);vEye=p.xyz;gl_Position=projectionMatrix*p;}`
const FIBRE=`uniform vec3 sinew;uniform float unseen;varying vec3 vTone,vWay,vEye;
float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
void main(){
 // vWay: across the fibres, along them (0 at the flesh, 1 at the hold), and the muscle's own number
 float bend=.35*sin(vWay.y*5.+vWay.z*3.),across=vWay.x*4.+bend,id=floor(across),in1=abs(fract(across)-.5)*2.;
 float fine=clamp(1.-fwidth(across)*1.2,0.,1.),own=hash(vec2(id,vWay.z)),open=sin(vWay.y*3.14159);
 if(unseen>.5){ // what flesh or bone covers: a grain, one point of four at the most
  if(hash(floor(gl_FragCoord.xy/2.)+vWay.z)>.16+.26*step(.45,own))discard;
  gl_FragColor=vec4(mix(sinew,vec3(.45,.95,1.),.55),1.);return;
 }
 if(fine>0.&&in1>1.-fine*open*(.25+.6*own))discard;
 vec3 n=normalize(cross(dFdx(vEye),dFdy(vEye)));
 float light=.42+.58*abs(n.z)+fine*(.16*(own-.5)-.22*in1*in1);
 gl_FragColor=vec4(vTone*light,1.);
 #include <colorspace_fragment>
}`

// A film is seen through: every other point or so.
const FILM=FIBRE.replace(/ if\(fine>0\.[^\n]*/,' if(hash(gl_FragCoord.xy)>.8)discard;')
/** What each kind of sinew looks like when one looks at it: a tendon, one of several muscles, a broad sheet, a ligament, a ring, a web.
 *  All that is sinew is blue, fascia is a rosy white. */
export const KINDS=[['Сухожилок',0x6cc4f7],['Спільний сухожилок',0x2f8fe6],['Широкий сухожилок (апоневроз)',0xb4e2fb],['Зв’язка',0x7fa9c4],['Кільце-утримувач',0x4fd8e2],['Фасція між пучками',0xfbd5dc]]
export function roots(sinew){
 const make=unseen=>new T.ShaderMaterial({vertexShader:HEAD,fragmentShader:FIBRE,side:T.DoubleSide,uniforms:{sinew:{value:sinew},unseen:{value:unseen?1:0}},
  ...(unseen?{depthFunc:T.GreaterDepth,depthWrite:false}:{polygonOffset:true,polygonOffsetFactor:-1,polygonOffsetUnits:-2})})
 const seen=new T.Mesh(new T.BufferGeometry(),make(false)),hidden=new T.Mesh(seen.geometry,make(true));hidden.renderOrder=2;seen.frustumCulled=hidden.frustumCulled=false
 let at=null,list=[],tint=null
 const film=(frag,more={})=>{const m=new T.Mesh(new T.BufferGeometry(),new T.ShaderMaterial({vertexShader:HEAD,fragmentShader:frag,side:T.DoubleSide,uniforms:{sinew:{value:sinew},unseen:{value:0}},...more}));m.frustumCulled=false;return m}
 const webs=film(FILM),rings=film(FILM);let pairs=[],TURNS=32
 return {
  seen,hidden,webs,rings,
  /** The pieces of sinew of this body, as engine-core.js lists them. */
  know(sinews){list=sinews;tint=new Map();for(const s of list)if(s.kind<3)for(const e of s.ends)tint.set(e,new T.Color(KINDS[s.kind][1]))},
  get known(){return list},
  /** Triangles for the muscles in sight. Each end is a band of R+1 pairs, and a cap on the hold. */
  weave(frame,count,visible){
   const {rays:R,sections:S}=frame,each=2*(R+1)+1,n=2*count*each,idx=[],way=new Float32Array(3*n)
   for(let e=0;e<2*count;e++){
    const m=e>>1,o=e*each;for(let j=0;j<=R;j++)for(let k=0;k<2;k++)way.set([j,k,m%97],3*(o+2*j+k))
    way.set([0,1,m%97],3*(o+each-1));if(!visible(m))continue
    for(let j=0;j<R;j++){const a=o+2*j;idx.push(a,a+1,a+2,a+1,a+3,a+2,a+1,o+each-1,a+3)}
   }
   const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(new Float32Array(3*n),3));g.setAttribute('tone',new T.BufferAttribute(new Float32Array(3*n),3));g.setAttribute('way',new T.BufferAttribute(way,3));g.setIndex(new T.BufferAttribute(Uint32Array.from(idx),1))
   seen.geometry.dispose();seen.geometry=hidden.geometry=g;at={R,S,each,count}
   // Webs: a strip along both bundles. Rings: a strip around.
   const strip=(mesh,rows,cols,closed,tone,wave)=>{
    const v=rows*2*cols,idx=[],w=new Float32Array(3*v),c=new Float32Array(3*v)
    for(let r=0;r<rows;r++)for(let i=0;i<cols;i++){for(let k=0;k<2;k++){w.set([wave?i:k,wave?k:i/(cols-1),r%89],3*(2*(r*cols+i)+k));tone(r).toArray(c,3*(2*(r*cols+i)+k))}
     if(i+1<cols||closed){const a=2*(r*cols+i),b=2*(r*cols+(i+1)%cols);idx.push(a,a+1,b,a+1,b+1,b)}}
    const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(new Float32Array(3*v),3));g.setAttribute('way',new T.BufferAttribute(w,3));g.setAttribute('tone',new T.BufferAttribute(c,3));g.setIndex(idx);mesh.geometry.dispose();mesh.geometry=g
   }
   pairs=list.filter(s=>s.kind===5).map(s=>s.ends.map(e=>e>>1)).filter(p=>p.every(visible));const pale=new T.Color(KINDS[5][1]),mint=new T.Color(KINDS[4][1])
   strip(webs,pairs.length,S,false,()=>pale,false);strip(rings,frame.bands.length/(6*TURNS),TURNS,true,()=>mint,true)
  },
  /** color: of the points of the muscles, as they are drawn. */
  dye(color){
   const {R,S,each,count}=at,to=seen.geometry.attributes.tone.array,own=S*R+2
   for(let e=0;e<2*count;e++){const from=3*((e>>1)*own+(e&1?(S-1)*R:0));const dyed=tint?.get(e)?.toArray();for(let i=0;i<each;i++)for(let h=0;h<3;h++)to[3*(e*each+i)+h]=dyed&&(i%2||i===each-1)?dyed[h]:color[from+h]}
   seen.geometry.attributes.tone.needsUpdate=true
  },
  /** points: of the muscles; ends: where their last fibres hold; bands: the rings. */
  move(points,{ends,bands}){
   const {R,S,each,count}=at,to=seen.geometry.attributes.position,p=to.array,own=S*R+2
   for(let e=0;e<2*count;e++){
    const from=3*((e>>1)*own+(e&1?(S-1)*R:0)),hold=3*e*R,o=3*e*each,mid=o+3*(each-1);p[mid]=p[mid+1]=p[mid+2]=0
    for(let j=0;j<=R;j++)for(let h=0,k=3*(j%R);h<3;h++){p[o+6*j+h]=points[from+k+h];p[o+6*j+3+h]=ends[hold+k+h];if(j<R)p[mid+h]+=ends[hold+k+h]/R}
   }
   to.needsUpdate=true;seen.geometry.boundingSphere=null
   if(webs.visible){
    const q=webs.geometry.attributes.position,x=q.array,c=(m,s,h)=>{let v=0;for(let r=0;r<R;r++)v+=points[3*(m*own+s*R+r)+h];return v/R}
    pairs.forEach(([a,b],i)=>{for(let s=0;s<S;s++){
     const A=[0,1,2].map(h=>c(a,s,h)),B=[0,1,2].map(h=>c(b,s,h)),d=B.map((v,h)=>v-A[h]),l=Math.hypot(...d)||1,o=[(A[0]+B[0])/2,0,(A[2]+B[2])/2+70],k=Math.hypot(...o)||1
     for(const [side,m,sign] of [[0,a,1],[1,b,-1]]){ // the place that looks at the other bundle, a little to the outside
      let best=-Infinity,at=0;for(let r=0;r<R;r++){const j=3*(m*own+s*R+r),v=(points[j]*d[0]+points[j+1]*d[1]+points[j+2]*d[2])*sign/l+.7*(points[j]*o[0]+points[j+2]*o[2])/k;if(v>best){best=v;at=j}}
      for(let h=0;h<3;h++)x[3*(2*(i*S+s)+side)+h]=points[at+h]
     }
     if(l>75)for(let h=0;h<3;h++)x[3*(2*(i*S+s)+1)+h]=x[3*2*(i*S+s)+h]
    }});q.needsUpdate=true
   }
   const q=rings.geometry.attributes.position,x=q.array;for(let i=0;i<bands.length/3;i++){const r=Math.floor(i/(2*TURNS)),edge=Math.floor(i/TURNS)%2,k=i%TURNS;for(let h=0;h<3;h++)x[3*(2*(r*TURNS+k)+edge)+h]=bands[3*i+h]}q.needsUpdate=true
  }}
}
