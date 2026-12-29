// A movement on tape: what is played is what was taken, between the frames it runs smoothly, and it comes back from its bytes the same.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {gunzipSync} from 'node:zlib'
import {start,split} from './engine-core.js'
import {load} from './check-load.mjs'
import {FRAMES,note,play,pack,unpack} from './tape.js'
const {stance}=await load("export {stance} from './stance.js'")
const files=split(gunzipSync(readFileSync('native/living.gz'))),e=await start({...files,scan:JSON.parse(readFileSync('ada.json'))});e.wake(files.usual)
const show=moment=>{const f=e.show({level:2,skin:true,pose:stance({mode:'walk',moment})});return Object.fromEntries(Object.entries(f).map(([k,v])=>[k,v.slice?.()??v]))}
const taken=[];for(let k=0;k<FRAMES;k++)taken.push(show(k/FRAMES))
const reel={frames:taken.map(note),plain:{sections:taken[0].sections,rays:taken[0].rays,volumes:[...taken[0].volumes]}},off=(a,b)=>{const d=[];for(let i=0;i<a.length;i+=3)d.push(Math.hypot(a[i]-b[i],a[i+1]-b[i+1],a[i+2]-b[i+2]));d.sort((x,y)=>x-y);return [d.reduce((x,y)=>x+y)/d.length,d.at(-1),d[Math.floor(.99*d.length)]]}
for(const k of [0,7,23]){const f=play(reel,k/FRAMES);assert(off(f.points,taken[k].points)[1]<.1&&off(f.skin,taken[k].skin)[1]<.1);assert(f.places.every((x,i)=>Math.abs(x-taken[k].places[i])<(i%4===3?.06:1e-4)));assert.deepEqual(Object.keys(f).sort(),Object.keys(taken[k]).sort(),'all that a frame of the engine has')}
// A muscle that gets shorter is shorter on tape too.
{const swing=m=>Math.max(...taken.map(f=>f.lengths[m]))-Math.min(...taken.map(f=>f.lengths[m]));assert(Math.max(...taken[0].lengths.map((_,m)=>swing(m)))>20);for(const k of [0,7,23])assert(play(reel,k/FRAMES).lengths.every((x,m)=>Math.abs(x-taken[k].lengths[m])<.06),'lengths')}
// Halfway between two frames, against the engine itself. The last one goes over into the first. Where a hand meets the hip the engine itself goes in a jump, so there a few points are further off.
const ways=[3.5,11.5,23.5].map(k=>off(play(reel,k/FRAMES).skin,show(k/FRAMES).skin))
for(const [mean,,nearly] of ways)assert(mean<1.5&&nearly<5,'between: '+mean+' '+nearly)
// Every other frame alone is played until the others are there.
const first=play({...reel,frames:reel.frames.filter((_,k)=>k%2===0)},5/FRAMES),rough=off(first.skin,taken[5].skin);assert(rough[0]<4,'half of the frames: '+rough[0])
const bytes=await pack(reel),back=await unpack(bytes)
assert.deepEqual(back.plain,reel.plain);reel.frames.forEach((f,k)=>{for(const p in f)assert.deepEqual(back.frames[k][p],f[p])})
const raw=FRAMES*4*Object.values(taken[0]).reduce((n,v)=>n+(v.length??0),0);assert(bytes.length<raw/5)
const to={};play(reel,0,to);let t=performance.now();for(let i=0;i<60;i++)play(reel,i/60,to);t=(performance.now()-t)/60
console.log('from half of the frames off by '+rough.map(x=>x.toFixed(1)));console.log(`tape ✓ a round of walking: ${(raw/1e6).toFixed(1)} MB as numbers, ${(bytes.length/1e6).toFixed(1)} MB on tape; a frame plays in ${t.toFixed(1)} ms; between frames off by ${ways.map(w=>w[0].toFixed(2)+' (99 of 100 under '+w[2].toFixed(1)+', most '+w[1].toFixed(1)+')').join(', ')} mm`)
