// The whole person as one strand of A, C, G and T. Every gene takes four bases, a number from 0 to 255 above its minimum.
//   head: version and body (4) | genes of body, muscles, fat, skin, forms, physics and face (94 x 4) | bone groups (12 x 3 x 4) | count of single bones (4) | each: bone (4), sizes (3 x 4) | check (8)
import {D,ranges,defaults} from './dna.js'
import {B,groups,axes,limits,set} from './shape.js'
const LETTERS='ACGT',PAIR={A:'T',C:'G',G:'C',T:'A'},VERSION=6,SEXES=['ada','male']
const own=ranges.map(([id,name,min,max,def,unit,group='body'])=>({id,group,name,min,max,def,unit}))
export const chain=[...['body','muscles','fat','skin','pec','breast','glutes','physics','face'].flatMap(k=>own.filter(g=>g.group===k)),...groups.flatMap(([group,name])=>axes.map((axis,k)=>({id:group+k,group,axis:k,name:name+' · '+axis.toLowerCase(),min:limits[0],max:limits[1],def:100,unit:'%'})))]
export const chapters=[['body','Тіло'],['muscles','М’язи'],['fat','Жир'],['skin','Шкіра'],['pec','Грудний м’яз'],['breast','Жіночі груди'],['glutes','Сідниці'],['physics','Фізика'],['face','Обличчя'],...groups]
export const read=g=>g.axis===undefined?D[g.id]:B.groups[g.group]?.[g.axis]??100
export function write(g,value){
 const v=Math.round(Math.min(g.max,Math.max(g.min,value)))
 if(g.axis===undefined)D[g.id]=v
 else set('groups',g.group,[0,1,2].map(k=>k===g.axis?v:B.groups[g.group]?.[k]??100))
 return v
}
export const codon=(n,size=4)=>Array.from({length:size},(_,i)=>LETTERS[(n>>>2*(size-1-i))&3]).join('')
export const opposite=s=>[...s].map(c=>PAIR[c]).join('')
export const bases=g=>codon(Math.round(read(g))-g.min)
// Sixteen bits, so a changed, lost or swapped letter shows.
function check(s){let h=0xffff;for(const c of s){h^=LETTERS.indexOf(c)<<14;for(let i=0;i<2;i++)h=h&0x8000?(h<<1^0x1021)&0xffff:h<<1&0xffff}return codon(h,8)}
/** names: ids of the single bones, in any order. */
export function encode(names){
 const known=[...names].sort(),single=Object.entries(B.bones).sort(([a],[b])=>a<b?-1:1)
 const s=codon(VERSION*2+SEXES.indexOf(D.sex))+chain.map(bases).join('')+codon(single.length)+single.map(([id,v])=>codon(known.indexOf(id))+v.map(x=>codon(Math.round(x)-limits[0])).join('')).join('')
 return s+check(s)
}
/** Returns {sex,values,bones}, or {error} in words. Nothing is changed. */
export function decode(text,names){
 const s=String(text).toUpperCase().replace(/[\s·-]/g,''),known=[...names].sort()
 if(!s)return {error:'Порожній рядок'}
 const odd=/[^ACGT]/.exec(s);if(odd)return {error:'Зайвий знак «'+odd[0]+'». Можна лише A, C, G, T'}
 const least=4*(chain.length+2)+8;if(s.length<least)return {error:'Рядок закороткий: '+s.length+' літер, треба щонайменше '+least}
 let at=0;const next=()=>{let n=0;for(let i=0;i<4;i++)n=n*4+LETTERS.indexOf(s[at++]);return n}
 const head=next();if(head>>1!==VERSION)return {error:'Це не ДНК цього редактора або інша версія'}
 if(check(s.slice(0,-8))!==s.slice(-8))return {error:'Рядок пошкоджений: літеру змінено або загублено'}
 const values=chain.map(g=>g.min+next()),count=next(),bones={}
 if(s.length!==least+16*count)return {error:'Довжина рядка не збігається з кількістю генів'}
 if(chain.some((g,i)=>values[i]>g.max))return {error:'Значення гена поза межами'}
 for(let i=0;i<count;i++){const id=known[next()],v=[0,0,0].map(()=>limits[0]+next());if(!id||v.some(x=>x>limits[1]))return {error:'Невідома кістка або розмір поза межами'};bones[id]=v}
 return {sex:SEXES[head&1],values,bones}
}
export function apply({sex,values,bones}){
 D.sex=sex;B.groups={};B.bones={};chain.forEach((g,i)=>write(g,values[i]));for(const id in bones)set('bones',id,bones[id])
}
/** A child of the present person: some genes step aside, none further than a fifth of its range. */
export function mutate(random=Math.random,share=.3){
 const changed=[]
 for(const g of chain){
  if(random()>=share)continue
  const was=read(g),reach=(g.max-g.min)*(g.axis===undefined?.2:.12)
  if(write(g,was+(random()+random()-1)*reach)!==was)changed.push(g)
 }
 return changed
}
export const isDefault=g=>read(g)===g.def
