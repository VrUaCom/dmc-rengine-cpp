// The surface of bones, worked out by formulas in the shader at the very point where the look meets the bone:
// relief, beds of vessels, rooms with real depth and a shadow in them, colour. No pictures. The formulas: ../bones-rs/matter.glsl
import {BufferAttribute,Vector3} from 'three'
import formulas from '../bones-rs/matter.glsl'

const number=id=>{let h=7;for(const c of id)h=Math.imul(h^c.charCodeAt(0),0x2C9277B5)>>>0,h^=h>>>13;return h%4096}
const step=(a,b,x)=>{const t=Math.min(1,Math.max(0,(x-a)/(b-a)));return t*t*(3-2*t)}
/** What the shader has to know of a bone, at every corner: its long way in xyz, its number and the nearness of a joint in w.
 *  Anything but a bone gets no way: w is 0 for cartilage, 1 for teeth, 2 for what keeps the plain colour. */
export function grain(geometry,id,kind='bone'){
 const p=geometry.getAttribute('position'),out=new Float32Array(p.count*4)
 if(kind!=='bone')for(let i=0;i<p.count;i++)out[4*i+3]=kind==='tooth'?1:kind==='plain'?2:0
 else{
  // The way of the greatest spread, by turning a vector with the spread of the points.
  const c=new Vector3(),q=new Vector3();for(let i=0;i<p.count;i++)c.add(q.fromBufferAttribute(p,i));c.divideScalar(p.count)
  const m=[0,0,0,0,0,0];for(let i=0;i<p.count;i++){q.fromBufferAttribute(p,i).sub(c);m[0]+=q.x*q.x;m[1]+=q.x*q.y;m[2]+=q.x*q.z;m[3]+=q.y*q.y;m[4]+=q.y*q.z;m[5]+=q.z*q.z}
  const a=new Vector3(.3,.8,.5);for(let k=0;k<24;k++)a.set(m[0]*a.x+m[1]*a.y+m[2]*a.z,m[1]*a.x+m[3]*a.y+m[4]*a.z,m[2]*a.x+m[4]*a.y+m[5]*a.z).normalize()
  let low=Infinity,high=-Infinity,wide=0;for(let i=0;i<p.count;i++){q.fromBufferAttribute(p,i).sub(c);const s=q.dot(a);low=Math.min(low,s);high=Math.max(high,s);wide=Math.max(wide,q.lengthSq()-s*s)}
  const long=high-low>2.6*2*Math.sqrt(wide),n=number(id)
  for(let i=0;i<p.count;i++){const s=q.fromBufferAttribute(p,i).sub(c).dot(a),ends=long?step(.6,.93,Math.abs(2*(s-low)/(high-low)-1)):.7
   out.set([a.x,a.y,a.z,n+.004+.99*ends],4*i)}
 }
 geometry.setAttribute('grain',new BufferAttribute(out,4))
}
/** Nearer bones first, so that what they hide is not worked out: all bones share one place at rest, and three.js sorts by that place. */
export function nearFirst(renderer,at=new Vector3()){
 renderer.setOpaqueSort((a,b)=>a.groupOrder-b.groupOrder||a.renderOrder-b.renderOrder||(a.object.userData.far??a.z)-(b.object.userData.far??b.z)||a.id-b.id)
 return (camera,groups)=>{for(const group of groups)if(group.visible)for(const m of group.children)if(m.isMesh&&m.visible){
  m.geometry.boundingSphere??m.geometry.computeBoundingSphere();m.userData.far=at.copy(m.geometry.boundingSphere.center).applyMatrix4(m.matrixWorld).project(camera).z}}
}
/** Lets a standard material draw it. The colour of the material stays for what is no bone. */
export function living(material){
 material.onBeforeCompile=s=>{
  s.vertexShader=s.vertexShader.replace('#include <common>','#include <common>\nattribute vec4 grain;varying vec4 vGrain;varying vec3 vRest,vRestN,vLook;')
   .replace('#include <project_vertex>','#include <project_vertex>\nvGrain=grain;vRest=position;vRestN=normal;vLook=(projectionMatrix[2][3]==0.?vec3(0.,0.,-1.):mvPosition.xyz+vec3(0.,0.,projectionMatrix[3][3]/projectionMatrix[2][3]))*mat3(modelViewMatrix);')
  s.fragmentShader=s.fragmentShader.replace('#include <common>','#include <common>\nvarying vec4 vGrain;varying vec3 vRest,vRestN,vLook;uniform mat3 normalMatrix;\n'+formulas)
   .replace('#include <color_fragment>',`#include <color_fragment>
BoneMatter bone;bool isBone=dot(vGrain.xyz,vGrain.xyz)>.25;
if(isBone){
 vec3 n=normalize(vRestN),v=normalize(vLook),l=n;if(dot(n,v)>0.)n=-n;
 #if NUM_DIR_LIGHTS>0
 l=normalize(directionalLights[0].direction*normalMatrix);
 #endif
 float pix=max(length(dFdx(vRest)),length(dFdy(vRest)));
 bone=boneMatter(vRest,n,v,l,normalize(vGrain.xyz),clamp((fract(vGrain.w)-.004)/.99,0.,1.),uint(vGrain.w)*64u,pix);
 diffuseColor.rgb=bone.tone*bone.tone*1.12*(.35+.65*bone.light);
}else if(vGrain.w<.5){float u=boneNoise(vRest*.5,5u).w;diffuseColor.rgb=mix(vec3(.45,.58,.58),vec3(.64,.68,.58),u);}
else if(vGrain.w<1.5){float u=boneNoise(vRest*.4,6u).w;diffuseColor.rgb=mix(vec3(.87,.82,.68),vec3(.74,.62,.38),.5*u);}`)
   .replace('#include <roughnessmap_fragment>','#include <roughnessmap_fragment>\nif(isBone)roughnessFactor=bone.rough;else if(vGrain.w<1.5)roughnessFactor=vGrain.w<.5?.38:.22;')
   .replace('#include <normal_fragment_maps>','#include <normal_fragment_maps>\nif(isBone)normal=normalize(normalMatrix*bone.n);')
 }
 material.customProgramCacheKey=()=>'bone-surface'
 return material
}
