// Fixed material topology. Two shells share vertex indices but have independent metrics.
export function topology(tri,n){
 const s=Array.from({length:n},()=>new Set())
 for(let i=0;i<tri.length;i+=3)for(let k=0;k<3;k++){
  const a=tri[i+k],b=tri[i+(k+1)%3];s[a].add(b);s[b].add(a)
 }
 return s.map(a=>Int32Array.from(a))
}
export function lengths(v,a,b){a*=3;b*=3;return Math.hypot(v[a]-v[b],v[a+1]-v[b+1],v[a+2]-v[b+2])}
export function travel(graph,v,seeds){
 const dist=new Float64Array(graph.length).fill(Infinity),prev=new Int32Array(graph.length).fill(-1)
 const q=[]
 function push(i,d,parent){
  if(d>=dist[i])return
  dist[i]=d;prev[i]=parent
  let k=q.length
  while(k>0){let j=(k-1)>>1;if(q[j][0]<=d)break;q[k]=q[j];k=j}
  q[k]=[d,i]
 }
 for(let [i,d] of seeds)push(i,d,-1)
 while(q.length){
  const [d,i]=q[0],last=q.pop()
  if(q.length){
   let k=0
   while(2*k+1<q.length){
    let j=2*k+1;if(j+1<q.length&&q[j+1][0]<q[j][0])j++
    if(q[j][0]>=last[0])break
    q[k]=q[j];k=j
   }
   q[k]=last
  }
  if(dist[i]!==d)continue
  for(let b of graph[i])push(b,d+lengths(v,i,b),i)
 }
 return {dist,prev}
}
export function pathTo(prev,i){
 const path=[]
 while(i>=0){path.push(i);i=prev[i]}
 return path.reverse()
}
export const levels=[{step:0,hz:60},{step:12,hz:30},{step:36,hz:15}]
export const lod=ratio=>ratio>=1.12?0:ratio>=.52?1:2
// Quantise upwards so a coarse update can never precede a wave front.
export function response(distance,time,velocity,level,fat,mus,density,force,inner,local){
 let step=levels[level].step,table=[],calls=0
 function evaluate(d){
  calls++
  const age=time-d/velocity
  const w=-Math.sin(age*(21+mus*4-5*fat))*(1-Math.exp(-65*age))
  if(local)return force*w*local.gain/Math.sqrt(density)*(inner?.58/(.7+.3*mus):1)
  return force*w*(.37+1.23*fat)*Math.exp(-d/455-age*(4.4+mus*.5-fat))/Math.sqrt(density)*(inner?.58/(.7+.3*mus):1)
 }
 return {at(i){
  let d=distance[i];if(d>velocity*time||!Number.isFinite(d))return 0
  if(local){
   const q=step?Math.ceil(d/step)*step:d
   if(q>velocity*time)return 0
   const value=step?(table[q]??(table[q]=evaluate(q))):evaluate(q)
   return value*local.path[i]*Math.exp(-(time-q/velocity)*(7.7-4.4*local.bulk[i]+7*local.active[local.which[i]]))
  }
  if(!step)return evaluate(d)
  const k=Math.ceil(d/step)
  if(k*step>velocity*time)return 0
  return table[k]??(table[k]=evaluate(k*step))
 },count:()=>calls}
}
