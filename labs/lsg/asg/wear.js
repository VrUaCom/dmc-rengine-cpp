// A plain training suit over the grown body: the cloth spans hollows and small forms instead of tracing them.
const ramp=(a,b,x)=>{const t=Math.min(1,Math.max(0,(x-a)/(b-a)));return t*t*(3-2*t)}
/** 0..1 for every vertex, by its place on Ada at rest. */
export function suitMask(v){
 return Float32Array.from({length:v.length/3},(_,i)=>{const x=Math.abs(v[3*i]),y=v[3*i+1];const arm=170+Math.max(0,1230-y)*.2;return ramp(640,680,y)*(1-ramp(1370,1405,y))*(1-ramp(arm-12,arm+12,x))})
}
/** Moves the points under the suit: evened out, as cloth would lie. */
export function dress(position,mask,graph,passes=14){
 const ids=[];mask.forEach((m,i)=>{if(m>.02)ids.push(i)})
 let next=new Float32Array(3*ids.length)
 for(let pass=0;pass<passes;pass++){
  ids.forEach((i,n)=>{let x=0,y=0,z=0;const near=graph[i];for(const j of near){x+=position[3*j];y+=position[3*j+1];z+=position[3*j+2]}
   const k=.6*mask[i],c=near.length;next[3*n]=position[3*i]*(1-k)+x/c*k;next[3*n+1]=position[3*i+1]*(1-k)+y/c*k;next[3*n+2]=position[3*i+2]*(1-k)+z/c*k})
  ids.forEach((i,n)=>{for(let k=0;k<3;k++)position[3*i+k]=next[3*n+k]})
 }
}
