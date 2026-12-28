// Fifty breasts by chance. Any form can be made with the genes; this only throws them. A seed gives the same fifty again.
import {formGenes,bustVolume} from './form.js'
const own=formGenes.filter(g=>g[6]==='breast')
const chance=seed=>()=>{seed=seed+0x6d2b79f5|0;let t=Math.imul(seed^seed>>>15,1|seed);t=t+Math.imul(t^t>>>7,61|t)^t;return ((t^t>>>14)>>>0)/4294967296}
const round=(g,x)=>Math.round(Math.min(g[3],Math.max(g[2],x)))
export function busts(seed=1,count=50){
 const next=chance(seed)
 // Each gene has its range cut into as many parts as there are breasts, and every part is used once: nothing is left out.
 const cut=own.map(()=>{const a=Array.from({length:count},(_,i)=>(i+next())/count);for(let i=count-1;i>0;i--){const j=Math.floor(next()*(i+1));[a[i],a[j]]=[a[j],a[i]]}return a})
 return Array.from({length:count},(_,n)=>{
  const genes=Object.fromEntries(own.map((g,k)=>{
   const [id,,lo,hi,usual]=g,x=cut[k][n]
   if(id==='b_size')return [id,round(g,6*(hi/6)**x)]                    // as many small ones as great ones
   if(id==='b_sag')return [id,round(g,hi*x*x)]
   const t=2*x-1,far=id==='b_diff'?t**3*.8:t*Math.abs(t)**.4            // nearer to the usual more often, to the ends as well
   return [id,round(g,usual+far*(far<0?usual-lo:hi-usual))]
  }))
  return {genes,name:bustVolume(genes)+' см³'}
 })
}
