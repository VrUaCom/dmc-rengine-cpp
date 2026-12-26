// Three nested radial surfaces measured outward from the resting muscle.
// Damped travelling pulse, with unilateral thickness limits at both interfaces.
export function tissue(d,t,strength,fat,mus,density){
 const a=t-d/(340+mus*140), F=3+fat*32, skin=1.6
 if(a<0)return [0,0,0]
 const amp=strength*(.75+fat*.7+mus*.22)*Math.exp(-d/134-a*(3.7+mus-fat))/Math.sqrt(density)
 const wave=-(1-Math.exp(-a*62))*Math.sin(a*(23-6*fat+mus*4))
 const m=Math.max(-8,amp*wave*.42/(mus+.4))
 const f=Math.max(m-F*.8,amp*(wave*.8-.18*Math.sin(a*16)))
 const s=Math.max(f-skin*.75,amp*wave)
 return [m,f,s]
}
// Largest relative volume change among prisms at least `least` mm thick on average. Fascia
// thinner than that is a shell without a meaningful volume: dividing by it reported errors of
// hundreds of percent for tenths of a millimetre. Returns null when no prism is thick enough.
export function volumeError(x,thickness,faces,skin,least=2){
 let worst=null
 for(let f=0;f<faces.length;f+=3){
  const i=faces[f],j=faces[f+1],k=faces[f+2],h=thickness[i]+thickness[j]+thickness[k]
  if(h<3*least)continue
  const fat=x[3*i+1]-x[3*i]+x[3*j+1]-x[3*j]+x[3*k+1]-x[3*k]
  const top=x[3*i+2]-x[3*i+1]+x[3*j+2]-x[3*j+1]+x[3*k+2]-x[3*k+1]
  worst=Math.max(worst??0,Math.abs(fat)/h,Math.abs(top)/(3*skin))
 }
 return worst
}
// Pairwise contact response for sampled cross sections of distinct muscle paths.
export function fascia(paths){
 const boxes=paths.map(path=>{
  let lo=[Infinity,Infinity,Infinity],hi=[-Infinity,-Infinity,-Infinity]
  for(let {p,r} of path)for(let k=0;k<3;k++){
   let x=p.getComponent(k);lo[k]=Math.min(lo[k],x-r);hi[k]=Math.max(hi[k],x+r)
  }
  return {lo,hi}
 })
 let count=0
 for(let i=0;i<paths.length;i++)for(let j=0;j<i;j++){
 const u=boxes[i],v=boxes[j]
 if(u.hi.some((x,k)=>x<v.lo[k]||u.lo[k]>v.hi[k]))continue
 for(let a of paths[i])for(let b of paths[j]){
  let d=a.p.distanceTo(b.p)
  if(d<a.r+b.r){let ratio=d/(a.r+b.r);a.r*=ratio;b.r*=ratio;count++}
 }
 }
 return count
}
