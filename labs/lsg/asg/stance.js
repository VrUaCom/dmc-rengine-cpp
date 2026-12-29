// A pose for the engine: twelve numbers for each of its seventy joints, in the measures of the scan. Longer limbs are the engine's matter.
import {Vector3,Matrix4} from 'three'
import {makeRig,pose,stand} from './motion.js'
import {landmarks,about,rot,hand} from './flex.js'
import {skeleton} from './bones.js'
import ada from './ada.json'
import male from './male.json'
import {D} from './dna.js'
/** The engine keeps the man this far to the front, so that the axes of both chests meet: `away` of body/male.mould. */
export const away=()=>D.sex==='male'?55:0
const rigs={}
const usual=()=>rigs[D.sex]??=(()=>{const z=away(),warp=([x,y,q])=>[x,y,q+z],J=(D.sex==='male'?male:ada).J;return makeRig(n=>warp(J[n]),1,landmarks(skeleton({sex:D.sex,warp,scale:1,thick:1})))})()
/** The joints at rest that the numbers of stance() start from. */
export const joints=()=>usual()
export const JOINTS=70
/** mode and moment (0..1) of an exercise, or for mode 'idle' both arms: out to the side and bent, in degrees. */
export function stance({mode='idle',moment=0,tempo=1,arm=0,bend=0,weights=null}={}){
 const r=usual();let mats
 if(mode==='still')mats=stand(r,0,weights).mats       // the natural stance, without breath or sway
 else if(mode==='stand')mats=stand(r,moment,weights).mats
 else if(mode!=='idle')mats=pose(r,mode,moment,tempo).mats
 else{
  if(!arm&&!bend)return null
  mats=Array.from({length:JOINTS},()=>new Matrix4());const rad=Math.PI/180
  r.sides.forEach(({d,S,E},i)=>{
   const upper=about(S,rot(new Vector3(0,0,1),d*arm*rad)),fore=upper.clone().multiply(about(E,rot(new Vector3(.75,d*.66,0).normalize(),-bend*rad)))
   mats[4+5*i]=upper;mats[5+5*i]=fore;for(let k=0;k<16;k++)mats[hand(i)+k]=fore
  })
 }
 const out=new Float32Array(12*JOINTS)
 mats.forEach(({elements:e},j)=>{for(let row=0;row<3;row++)for(let c=0;c<4;c++)out[12*j+4*row+c]=e[4*c+row]})
 return out
}
