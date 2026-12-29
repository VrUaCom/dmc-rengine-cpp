// Physics of the soft layers: what gives way, how much, and that it comes to rest whatever the frame rate.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {Tissue} from './tissue.js'
import {topology} from './surface.js'
import {usualForm} from './form.js'
import {load} from './check-load.mjs'
const {v,tri}=JSON.parse(readFileSync('ada.json')),n=v.length/3,graph=topology(tri,n),x=Float32Array.from(v),N=new Float32Array(3*n)
for(let t=0;t<tri.length;t+=3){const [a,b,c]=[3*tri[t],3*tri[t+1],3*tri[t+2]],u=[0,1,2].map(k=>v[b+k]-v[a+k]),w=[0,1,2].map(k=>v[c+k]-v[a+k]),m=[u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]];for(const i of [a,b,c])for(let k=0;k<3;k++)N[i+k]+=m[k]}
for(let i=0;i<3*n;i+=3){const l=Math.hypot(N[i],N[i+1],N[i+2])||1;for(let k=0;k<3;k++)N[i+k]/=l}
const fill=q=>new Float32Array(n).fill(q)
function make({fat=12,meat=30,pad=0,firm=1,tight=1,...g}={}){const t=new Tissue(graph);t.set({fat:fill(fat),meat:fill(meat),pad:fill(pad),firm:fill(firm),hold:fill(1),rest:x,normals:N,genes:{...usualForm,...g},tight});return t}
/** The largest shift along and across the skin after a jerk sideways, and what is left of it after three seconds. */
function jerk(o={},{hz=60,tense=.2}={}){
 const t=make(o);let along=0,across=0
 for(let k=0;k<3*hz;k++){const s=k/hz;t.step(x,N,1/hz,()=>tense,s<.25?[26000*Math.sin(2*Math.PI*(s+.5/hz)/.25),0,0]:null)
  for(let i=0;i<3*n;i+=3){const p=t.offset[i]*N[i]+t.offset[i+1]*N[i+1]+t.offset[i+2]*N[i+2];across=Math.max(across,Math.abs(p));along=Math.max(along,Math.sqrt(Math.max(0,t.offset[i]**2+t.offset[i+1]**2+t.offset[i+2]**2-p*p)))}}
 assert(t.offset.every(Number.isFinite));let left=0;for(const q of t.offset)left=Math.max(left,Math.abs(q));return {along,across,left}
}
const lean=jerk({fat:6}),usual=jerk(),full=jerk({fat:35})
assert(full.along>2.5*lean.along&&usual.along>lean.along,'more fat goes sideways more easily')
assert(full.along>1.5*full.across,'and rather along the skin than across it')
const grows=(a,b,what)=>assert(b.along>1.08*a.along,what+' '+a.along+' '+b.along)
grows(jerk({p_side:50}),jerk({p_side:220}),'sideways');grows(jerk({p_fat:50}),jerk({p_fat:220}),'soft fat');grows(jerk({p_muscle:250}),jerk({p_muscle:40}),'loose muscle')
grows(jerk({p_skin:250}),jerk({p_skin:30}),'loose skin');grows(jerk({tight:2,fat:35}),jerk({tight:0,fat:35}),'skin not drawn');grows(jerk({p_damp:250}),jerk({p_damp:40}),'damping');grows(jerk({pad:55,firm:2.5}),jerk({pad:55,firm:.4}),'firmness')
grows(jerk({},{tense:1}),jerk({},{tense:0}),'tense muscle')
for(const o of [lean,usual,full,jerk({pad:65,fat:35,p_fat:250,p_damp:40,p_skin:30})])assert(o.left<.6,'comes to rest '+o.left)
const slow=jerk({pad:55},{hz:30}),quick=jerk({pad:55},{hz:120});assert(Math.abs(slow.along/quick.along-1)<.3,'frame rate '+slow.along+' '+quick.along)
// Standing still nothing moves; a jump of the whole picture does not blow up.
const still=make({pad:60});for(let k=0;k<30;k++)still.step(x,N,1/60,()=>0);assert(still.offset.every(q=>Math.abs(q)<1e-3))
const far=x.map(q=>q+900);still.step(far,N,1/60,()=>0);for(let k=0;k<240;k++)still.step(far,N,1/60,()=>0);assert(still.offset.every(q=>Math.abs(q)<.5))
const t0=performance.now();const t=make();for(let k=0;k<40;k++)t.step(x,N,1/60,()=>.3)
console.log(`a jerk sideways, along the skin: ${lean.along.toFixed(1)} mm with 6 mm of fat, ${usual.along.toFixed(1)} with 12, ${full.along.toFixed(1)} with 35 (across ${full.across.toFixed(1)}); a step takes ${((performance.now()-t0)/40).toFixed(1)} ms`)
// The colour of fat: the thicker the stronger, the firmer the redder, and each says nothing of the other.
{const {fatColour}=await load("export {fatColour} from './shell.js'"),{fatFirm}=await import('./tissue.js'),hsv=(mm,k)=>{const c=[1,3,5].map(i=>parseInt(('#'+fatColour(mm,k).getHexString()).slice(i,i+2),16)/255),hi=Math.max(...c),lo=Math.min(...c);return {s:(hi-lo)/hi,h:60*(c[1]-c[2])/(hi-lo),v:hi}}
 for(const k of [.4,1,2.5]){let last=-1;for(const mm of [0,2,5,10,20,40]){const {s}=hsv(mm,k);assert(s>last+.02,'thicker fat has a stronger colour: '+mm+' mm '+s);last=s}}
 for(const mm of [5,20,40]){let last=99;for(const k of [.45,.7,1,1.5,2.4]){const {h}=hsv(mm,k);assert(h<last-1,'firmer fat is redder: '+k+' '+h);last=h}assert(last>8,'and still not the red of muscle')}
 const pads={breast:[0,30],glute:[0,0]};assert.deepEqual([...fatFirm(pads,{b_firm:200,g_firm:100,p_fat:100})],[1,2]);assert(fatFirm(pads,{b_firm:100,g_firm:100,p_fat:250})[0]<.41)}
