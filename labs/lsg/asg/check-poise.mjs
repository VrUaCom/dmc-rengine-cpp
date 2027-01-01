// A body in its stance: another shape is carried into the same pose.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {load} from './check-load.mjs'
import {learn,carry} from './poise.js'
const {normals}=await load("export {normals} from './bones.js'"),{v,tri}=JSON.parse(readFileSync(new URL('ada.json',import.meta.url))),n=v.length/3,near=Array.from({length:n},()=>new Set())
for(let i=0;i<tri.length;i+=3)for(let k=0;k<3;k++){near[tri[i+k]].add(tri[i+(k+1)%3]);near[tri[i+(k+1)%3]].add(tri[i+k])}
const graph=near.map(s=>[...s]),rest=Float32Array.from(v),shade=p=>normals(p,tri).slice()
// The whole body bends sideways, the more the higher up.
const bend=p=>{const o=new Float32Array(p.length);for(let i=0;i<p.length;i+=3){const a=.6*p[i+1]/1700,R=1700/.6;o[i]=R-(R-p[i])*Math.cos(a);o[i+1]=(R-p[i])*Math.sin(a);o[i+2]=p[i+2]}return o}
const pose=bend(rest),known=learn(rest,shade(rest),pose,shade(pose),graph),off=(a,b)=>{let m=0;for(let i=0;i<a.length;i+=3)m+=Math.hypot(a[i]-b[i],a[i+1]-b[i+1],a[i+2]-b[i+2]);return m/(a.length/3)}
assert(off(carry(known,rest),pose)<1e-3,'the same shape comes out as it was')
const wide=rest.map((x,i)=>i%3===1?x:x*1.12),right=bend(wide),got=carry(known,wide),plain=pose.map((x,i)=>x+wide[i]-rest[i])
assert(off(got,right)<1.5&&off(got,right)<.4*off(plain,right),'a wider one: '+off(got,right)+' '+off(plain,right))
console.log('a body stands: a wider one carried into the pose is off by',off(got,right).toFixed(2),'mm')
