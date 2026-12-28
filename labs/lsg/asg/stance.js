// A pose for the engine: twelve numbers for each of its seventy joints, in the measures of the scan. Longer limbs are the engine's matter.
import {Vector3,Matrix4} from 'three'
import {makeRig,pose} from './motion.js'
import {landmarks,about,rot,hand} from './flex.js'
import {skeleton} from './bones.js'
import ada from './ada.json'
let rig=null
const usual=()=>rig??=makeRig(n=>ada.J[n],1,landmarks(skeleton({sex:'ada',warp:p=>p,scale:1,thick:1})))
export const JOINTS=70
/** mode and moment (0..1) of an exercise, or for mode 'idle' both arms: out to the side and bent, in degrees. */
export function stance({mode='idle',moment=0,tempo=1,arm=0,bend=0}={}){
 const r=usual();let mats
 if(mode!=='idle')mats=pose(r,mode,moment,tempo).mats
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
