// The strand: one string of bases holds the whole person, and a damaged one is refused without touching anything.
import assert from 'node:assert/strict'
import {load} from './check-load.mjs'
const {chain,encode,decode,apply,mutate,read,write,opposite,bases,D,B,set,skeleton,gene,limits,restore,load:accepts,people,defaults}=await load("export * from './people.js';export * from './code.js';export * from './dna.js';export {B,set,gene,limits,restore} from './shape.js';export * from './bones.js'")
const names=[...new Set(skeleton({sex:'ada',warp:p=>p,scale:1,thick:1}).map(gene))]
assert(names.length<256&&chain.length===131&&chain.every(g=>g.max-g.min<256&&Number.isInteger(g.min)))
let seed=7;const random=()=>(seed=(seed*16807)%2147483647)/2147483647
const state=()=>JSON.stringify([D,Object.entries(B.groups).sort(),Object.entries(B.bones).sort()]),plain=encode(names),usual=state()
for(let turn=0;turn<300;turn++){
 D.sex=random()<.5?'ada':'male'
 for(const g of chain)if(random()<.4)write(g,random()<.1?g.max:random()<.1?g.min:g.min+random()*(g.max-g.min))
 for(let i=0;i<4;i++)set('bones',names[Math.floor(random()*names.length)],[0,1,2].map(()=>limits[0]+Math.floor(random()*71)))
 const code=encode(names),was=state(),o=decode(code.toLowerCase().replace(/(.{4})/g,'$1 '),names);assert(!o.error,o.error)
 apply(decode(plain,names));assert.equal(state(),usual);apply(o);assert.equal(state(),was);assert.equal(encode(names),code)
 assert(accepts(JSON.parse(JSON.stringify(D)))&&restore(structuredClone(B),new Set(names)))
 // One wrong letter, two swapped neighbours, a lost letter.
 const i=Math.floor(random()*code.length),other='ACGT'.replace(code[i],'')[turn%3]
 assert(decode(code.slice(0,i)+other+code.slice(i+1),names).error);assert(decode(code.slice(0,i)+code.slice(i+1),names).error)
 if(i+1<code.length&&code[i]!==code[i+1])assert(decode(code.slice(0,i)+code[i+1]+code[i]+code.slice(i+2),names).error)
 if(turn%20===0){apply(decode(plain,names))}
}
for(const bad of ['','ACGT','hello','ACGU'.repeat(60),plain+'ACGT'])assert(decode(bad,names).error)
assert.equal(opposite('ACGT'),'TGCA');assert(chain.every(g=>bases(g).length===4))
apply(decode(plain,names));const moved=mutate(random);assert(moved.length>5&&moved.length<60&&moved.every(g=>read(g)>=g.min&&read(g)<=g.max&&Number.isInteger(read(g))))
// Everybody on the list is a whole DNA of its own.
assert.equal(new Set(people.map(p=>p.name)).size,people.length);const lines=people.map(p=>{assert(Object.keys(p.genes).every(k=>k in defaults),p.name);assert(accepts({...defaults,...p.genes,sex:p.sex}),p.name);return encode(names)});assert.equal(new Set(lines).size,people.length)
console.log('strand:',chain.length,'genes,',plain.length,'bases,',names.length,'single bones; 300 people there and back')
