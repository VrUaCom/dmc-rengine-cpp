// A body that stands: what one shape became in a pose tells where a slightly other shape will be in it. That lasts until the engine has worked it out.
/** from, to: the points at rest and in the pose, with their normals; graph: the neighbours of each point. */
export function learn(from,n0,to,n1,graph){
 const n=graph.length;let turn=new Float32Array(9*n)
 const frame=(p,m,i,j)=>{
  const z=[m[3*i],m[3*i+1],m[3*i+2]],d=[0,1,2].map(k=>p[3*j+k]-p[3*i+k]),a=d[0]*z[0]+d[1]*z[1]+d[2]*z[2],x=d.map((v,k)=>v-a*z[k]),l=Math.hypot(...x)
  if(l<1e-6)return null
  for(let k=0;k<3;k++)x[k]/=l
  return [...x,z[1]*x[2]-z[2]*x[1],z[2]*x[0]-z[0]*x[2],z[0]*x[1]-z[1]*x[0],...z]
 }
 for(let i=0;i<n;i++){let got=0;for(const j of graph[i]){
  const a=frame(from,n0,i,j),b=a&&frame(to,n1,i,j);if(!b)continue
  got++;for(let r=0;r<3;r++)for(let c=0;c<3;c++)turn[9*i+3*r+c]+=b[r]*a[c]+b[3+r]*a[3+c]+b[6+r]*a[6+c]
 }if(got)for(let k=0;k<9;k++)turn[9*i+k]/=got;else turn[9*i]=turn[9*i+4]=turn[9*i+8]=1}
 for(let pass=0;pass<6;pass++){const even=turn.slice();for(let i=0;i<n;i++){for(const j of graph[i])for(let k=0;k<9;k++)even[9*i+k]+=turn[9*j+k];for(let k=0;k<9;k++)even[9*i+k]/=graph[i].length+1}turn=even}
 return {from:from.slice(),to:to.slice(),turn}
}
/** Another shape at rest, in the same pose. */
export function carry({from,to,turn},shape){
 const out=new Float32Array(shape.length)
 for(let i=0,o=0;i<out.length;i+=3,o+=9){const x=shape[i]-from[i],y=shape[i+1]-from[i+1],z=shape[i+2]-from[i+2];for(let r=0;r<3;r++)out[i+r]=to[i+r]+turn[o+3*r]*x+turn[o+3*r+1]*y+turn[o+3*r+2]*z}
 return out
}
