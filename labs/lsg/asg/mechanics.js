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
