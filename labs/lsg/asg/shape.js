// Bone genes: length, width and thickness of bone groups and of single bones, in percent.
// A longer bone carries everything beyond it, and the skin follows the bones beneath.
import {Vector3} from 'three'
const V=(...a)=>new Vector3(...a),P=a=>V(...a),Y=V(0,1,0)
const clip=x=>Math.max(0,Math.min(1,x)),smooth=x=>clip(x)**2*(3-2*clip(x)),lerp=(a,b,t)=>a+(b-a)*t
export const limits=[70,140],axes=['Довжина / висота','Ширина','Товщина / глибина']
export const groups=[
 ['skull','Череп'],['jaw','Нижня щелепа'],['spine','Хребет'],['chest','Грудна клітка'],['girdle','Плечовий пояс'],['upper','Плечові кістки'],
 ['fore','Кістки передпліччя'],['hand','Кисті'],['pelvis','Таз'],['thigh','Стегна'],['shank','Гомілки'],['foot','Стопи']]
export function groupOf({id,seg}){
 if(/^(jaw$|tl)/.test(id))return 'jaw'
 if(seg==='skull')return 'skull'
 if(/^(sp\d|disc|hyoid)/.test(id))return 'spine'
 if(/^(rib|cost|stern)/.test(id))return 'chest'
 if(/^(ilium|sac)/.test(id))return 'pelvis'
 return seg
}
/** Left and right bones share one gene. */
export const gene=({id,side})=>side?id.slice(0,-1):/^(par|temp|zyg|max|nas|lac|pal|con)[AB]$/.test(id)?id.slice(0,-1):id
export const B={groups:{},bones:{}}
export const plain=(s=B)=>!Object.keys(s.groups).length&&!Object.keys(s.bones).length
export function set(kind,id,values){
 if(values.every(v=>v===100))delete B[kind][id];else B[kind][id]=values.slice()
}
export function reset(){B.groups={};B.bones={}}
/** Accepts saved genes only when every value is in range. */
export function restore(o,known){
 const names=new Set(groups.map(g=>g[0])),good=(m,has)=>m&&typeof m==='object'&&!Array.isArray(m)&&Object.entries(m).every(([k,v])=>has.has(k)&&Array.isArray(v)&&v.length===3&&v.every(x=>Number.isFinite(x)&&x>=limits[0]&&x<=limits[1]))
 if(!o||!good(o.groups,names)||!good(o.bones,known))return false
 B.groups=structuredClone(o.groups);B.bones=structuredClone(o.bones);return true
}

/**
 * Resizes the bones of skeleton() in place. joint(name) gives the body joints before the change.
 * Returns joint(name) after it, move(boneId, point) and the old positions for the skin.
 */
export function shape(list,joint,genes=B){
 const before=list.map(b=>b.pos.slice()),get=Object.fromEntries(list.map(b=>[b.id,b])),first=id=>P(get[id].path[0]),last=id=>P(get[id].path.at(-1))
 const G=id=>(genes.groups[id]??[100,100,100]).map(x=>x/100),I=b=>(genes.bones[gene(b)]??[100,100,100]).map(x=>x/100),one=id=>I(get[id])
 const J=name=>P(joint(name)),centre=b=>b.path.reduce((s,p)=>s.add(P(p)),V()).multiplyScalar(1/b.path.length)
 const times=(a,b)=>a.map((x,i)=>x*b[i])
 // Scale about c along world axes: height, width, depth.
 const grow=(p,c,[l,w,d],to=c)=>V(to.x+(p.x-c.x)*w,to.y+(p.y-c.y)*l,to.z+(p.z-c.z)*d)
 function frame(a,b,side){const e=b.clone().sub(a).normalize(),s=side.clone().addScaledVector(e,-side.dot(e)).normalize();return [e,s,e.clone().cross(s)]}
 // Scale about c along a bone frame.
 function along(p,c,F,k,to=c){const v=p.clone().sub(c),q=to.clone();F.forEach((e,i)=>q.addScaledVector(e,v.dot(e)*k[i]));return q}

 // Trunk: heights add up vertebra by vertebra, chest and pelvis widths fade into the waist.
 const spine=G('spine'),chest=G('chest'),pelvis=times(G('pelvis'),one('iliumL')),hip=J('l-upper-leg')
 const cut=[first('sp0').y];for(let i=1;i<24;i++)cut.push((last('sp'+(i-1)).y+first('sp'+i).y)/2);cut.push(last('sp23').y)
 const tall=Array.from({length:24},(_,i)=>spine[0]*one('sp'+i)[0]*(i>4&&i<17?chest[0]:1))
 const level=[hip.y+(cut[0]-hip.y)*pelvis[0]];tall.forEach((k,i)=>level.push(level[i]+k*(cut[i+1]-cut[i])))
 const height=y=>{
  if(y<cut[0])return hip.y+(y-hip.y)*pelvis[0]
  let i=0;while(i<24&&cut[i+1]<y)i++
  return i>23?level[24]+y-cut[24]:level[i]+(y-cut[i])*tall[i]
 }
 const mids=Array.from({length:24},(_,i)=>centre(get['sp'+i]))
 const spineZ=y=>{if(y<=mids[0].y)return mids[0].z;for(let i=1;i<24;i++)if(y<mids[i].y)return lerp(mids[i-1].z,mids[i].z,(y-mids[i-1].y)/(mids[i].y-mids[i-1].y));return mids[23].z}
 const shift=(mids[0].z-hip.z)*(pelvis[2]-1)
 function trunk(p,wide=true){
  const wc=wide?smooth((p.y-cut[3])/(cut[7]-cut[3]))*(1-smooth((p.y-cut[17])/(cut[19]-cut[17]))):0
  if(p.y<cut[0])return V(p.x*pelvis[1],height(p.y),hip.z+(p.z-hip.z)*pelvis[2])
  const wp=wide?1-smooth((p.y-cut[0])/(cut[3]-cut[0])):0,z=spineZ(p.y)
  return V(p.x*(1+(chest[1]-1)*wc+(pelvis[1]-1)*wp),height(p.y),p.z+shift+(p.z-z)*((chest[2]-1)*wc+(pelvis[2]-1)*wp))
 }

 // Head on the first cervical vertebra. The jaw keeps its hinge and its row of teeth level.
 const neck=last('sp23'),neckTo=trunk(neck,false),head=G('skull'),jaw=times(G('jaw'),one('jaw'))
 let hinge=V(0,-Infinity,0),chin=-Infinity
 for(let i=0,q=get.jaw.pos;i<q.length;i+=3){if(q[i+1]>hinge.y)hinge=V(0,q[i+1],q[i+2]);chin=Math.max(chin,q[i+2])}
 const bite=centre(get.tl0).y
 const bitten=p=>{const t=clip((p.z-hinge.z)/(chin-hinge.z));return V(p.x*lerp(1,jaw[1],t),p.y<bite?bite+(p.y-bite)*jaw[0]:p.y,hinge.z+(p.z-hinge.z)*jaw[2])}

 const X={}
 const sides=[1,-1].map(d=>{
  const s=d>0?'L':'R',j=n=>J((d>0?'l-':'r-')+n),out=V(d,0,0),f=n=>one(n+s)
  // Shoulder: carried by the chest and by the length of the clavicle.
  const S=j('shoulder'),E=j('elbow'),W=j('hand'),inner=first('cl'+s),outer=last('cl'+s),girdle=G('girdle'),cl=times(girdle,f('cl'))
  const innerTo=trunk(inner),base=trunk(S,false),zs=spineZ(S.y)
  const Sto=base.add(V(S.x*(chest[1]-1)*.8,0,(S.z-zs)*(chest[2]-1)*.8)).addScaledVector(outer.clone().sub(inner),cl[0]-1)
  const CF=frame(inner,outer,Y),reach=outer.distanceTo(inner),dI=innerTo.clone().sub(inner),blade=times(girdle,f('sc')),dS=grow(outer,S,blade,Sto).sub(outer) // the clavicle meets the scapula
  X['cl'+s]=p=>{const t=clip(p.clone().sub(inner).dot(CF[0])/reach),c=inner.clone().addScaledVector(CF[0],p.clone().sub(inner).dot(CF[0]));return along(p,c,CF,[1,cl[1],cl[2]]).add(dI.clone().lerp(dS,t))}
  X['sc'+s]=p=>grow(p,S,blade,Sto)

  // A long bone between two joints; a companion bone keeps its own centre line beside it.
  function limb(a,b,aTo,main,group,ids){
   const F=frame(a,b,out),L=group[0]*main[0],bTo=aTo.clone().addScaledVector(b.clone().sub(a),L)
   for(const [id,own,free] of ids){
    const c0=first(id),F2=frame(c0,last(id),out),mid=centre(get[id])
    X[id]=p=>{
     if(!free)return along(p,a,F,[L,group[1]*own[1],group[2]*own[2]],aTo)
     let c=c0.clone().addScaledVector(F2[0],p.clone().sub(c0).dot(F2[0]));const rest=p.clone().sub(c)
     c=mid.clone().add(c.sub(mid).multiplyScalar(own[0]))
     return along(rest,V(),F2,[1,group[1]*own[1],group[2]*own[2]],along(c,a,F,[L,group[1],group[2]],aTo))
    }
   }
   return [bTo,F]
  }
  const [Eto]=limb(S,E,Sto,f('h'),G('upper'),[['h'+s,f('h')]])
  const [Wto]=limb(E,W,Eto,f('ul'),G('fore'),[['ul'+s,[1,...f('ul').slice(1)],1],['rad'+s,f('rad'),1]])
  const H=j('upper-leg'),K=j('knee'),A=j('ankle'),Hto=trunk(H),leg=G('thigh'),fem=f('fem')
  const [Kto,TF]=limb(H,K,Hto,fem,leg,[['fem'+s,fem]])
  const [Ato]=limb(K,A,Kto,f('tib'),G('shank'),[['tib'+s,f('tib')],['fib'+s,f('fib'),1]])
  const cap=centre(get['pat'+s]),capTo=along(cap,K,TF,[1,leg[1]*fem[1],leg[2]*fem[2]],Kto),pat=times(leg,f('pat'))
  X['pat'+s]=p=>grow(p,cap,pat,capTo)

  // Rays of the hand and foot: each bone pushes the next one outward. Then the whole part is resized.
  function part(rays,loose,c,cTo,F,group){
   const whole=p=>along(p,c,F,group,cTo)
   for(const ids of rays){
    let push=V()
    ids.forEach((id,i)=>{
     const a=first(id),b=i+1<ids.length?first(ids[i+1]):last(id),k=one(id),F2=frame(a,b,F[1]),by=push.clone()
     X[id]=p=>whole(along(p,a,F2,k).add(by));push=push.clone().addScaledVector(b.clone().sub(a),k[0]-1)
    })
   }
   for(const id of loose){const m=centre(get[id]),k=one(id);X[id]=p=>whole(grow(p,m,k))}
  }
  const knuckles=[1,2,3,4].map(i=>first('f'+i+1+s)),mean=a=>a.reduce((x,y)=>x.add(y),V()).multiplyScalar(1/a.length)
  const across=knuckles[0].clone().sub(knuckles[3])
  part([0,1,2,3,4].map(i=>['mc'+i+s,...[1,2,3].map(k=>'f'+i+k+s).filter(id=>get[id])]),['scaph','lunat','triq','pisi','trapm','trapd','capit','hamat'].map(n=>n+s),W,Wto,frame(W,mean(knuckles),across),G('hand'))
  const ball=mean([1,2,3,4,5].map(i=>last('mt'+i+s))).setY(A.y)
  part([1,2,3,4,5].map(i=>['mt'+i+s,...[1,2,3].map(k=>'toe'+i+k+s).filter(id=>get[id])]),['talus','calc','navic','cuboi','cune1','cune2','cune3'].map(n=>n+s),A,Ato,frame(A,ball,out),G('foot'))
  return {S:Sto,E:Eto,W:Wto,H:Hto,K:Kto,A:Ato}
 })
 for(const b of list){
  if(X[b.id])continue
  const k=I(b),c=centre(b),m=/^(rib|cost)(\d+)/.exec(b.id)
  if(/^(sp\d|disc)/.test(b.id)){
   const i=b.id.startsWith('sp')?+b.id.slice(2):22-b.id.slice(4),to=trunk(c,false)
   X[b.id]=p=>grow(p,c,[b.id.startsWith('sp')?tall[i]:tall[i]*k[0],spine[1]*k[1],spine[2]*k[2]],to)
  }else if(m){
   // Rib cartilage goes with its rib. A rib is resized from its joint with the spine.
   const a=first('rib'+m[2]+b.id.at(-1)),r=one('rib'+m[2]+b.id.at(-1)),own=m[1]==='cost'?k:null
   X[b.id]=p=>trunk(grow(own?grow(p,c,own):p,a,r))
  }else if(b.seg==='skull'){
   const low=/^(jaw$|tl)/.test(b.id)
   X[b.id]=p=>{let q=b.id==='jaw'?p:grow(p,c,k);if(low)q=bitten(q);return grow(q,neck,head,neckTo)}
  }else X[b.id]=p=>trunk(/^ilium/.test(b.id)?p:grow(p,c,k))
 }
 // Everybody keeps standing on the same floor.
 const lowest=pick=>list.reduce((m,b)=>{if(b.seg==='foot')for(let i=1;i<b.pos.length;i+=3)m=Math.min(m,pick(b,i));return m},Infinity)
 const floor=lowest((b,i)=>b.pos[i]),q=V()
 for(const b of list){
  for(let i=0;i<b.pos.length;i+=3)X[b.id](q.fromArray(b.pos,i)).toArray(b.pos,i)
  const at=P(b.path[Math.floor(b.path.length/2)]),size=[V(1,0,0),V(0,1,0),V(0,0,1)].map(e=>X[b.id](at.clone().add(e)).distanceTo(X[b.id](at)))
  b.path=b.path.map(p=>X[b.id](P(p)).toArray());b.r=b.r.map(r=>r*Math.cbrt(size[0]*size[1]*size[2]));delete b.edge
 }
 const rise=floor-lowest((b,i)=>b.pos[i])
 for(const b of list){for(let i=1;i<b.pos.length;i+=3)b.pos[i]+=rise;for(const p of b.path)p[1]+=rise}
 const lift=p=>{p.y+=rise;return p},names={'upper-leg':'H',knee:'K',ankle:'A',shoulder:'S',elbow:'E',hand:'W'}
 return {
  before,
  joint(name){const k=names[name.slice(2)];if(!k)throw Error('No shaped joint '+name);return lift(sides[name[0]==='l'?0:1][k].clone()).toArray()},
  move:(id,p)=>lift(X[id](P(p))).toArray()
 }
}

/** Eight nearest bone points for every skin vertex. Deep skull parts, discs and teeth do not shape the skin. */
export function cling(skin,list,before,graph,near=8){
 const size=24,cells=new Map(),pos=[],owner=[],key=(x,y,z)=>(x+512)*1048576+(y+512)*1024+z+512
 list.forEach((b,n)=>{
  if(b.kind==='tooth'||/^(disc|sac|pal|con|vomer|ethm|lac|sphen|hyoid)/.test(b.id))return
  const p=before[n];for(let i=0;i<p.length;i+=3){
   const k=key(...[0,1,2].map(h=>Math.floor(p[i+h]/size)));if(!cells.has(k))cells.set(k,[]);cells.get(k).push(owner.length/2)
   pos.push(p[i],p[i+1],p[i+2]);owner.push(n,i)
  }
 })
 const count=skin.length/3,from=new Uint32Array(count*near*2),weight=new Float32Array(count*near)
 for(let v=0;v<count;v++){
  const x=skin[3*v],y=skin[3*v+1],z=skin[3*v+2],c=[x,y,z].map(a=>Math.floor(a/size));let best=[]
  for(let ring=0;ring<14;ring++){
   if(best.length===near&&best[near-1][0]<((ring-1)*size)**2)break
   for(let a=-ring;a<=ring;a++)for(let b=-ring;b<=ring;b++)for(let e=-ring;e<=ring;e+=Math.max(Math.abs(a),Math.abs(b))===ring||!ring?1:2*ring){
    for(const i of cells.get(key(c[0]+a,c[1]+b,c[2]+e))??[]){
     const d=(pos[3*i]-x)**2+(pos[3*i+1]-y)**2+(pos[3*i+2]-z)**2
     if(best.length<near||d<best[near-1][0]){best.push([d,i]);best.sort((p,q)=>p[0]-q[0]);if(best.length>near)best.pop()}
    }
   }
  }
  const sum=best.reduce((s,b)=>s+(b[0]+60)**-1.5,0)
  best.forEach(([d,i],h)=>{const o=v*near+h;from[2*o]=owner[2*i];from[2*o+1]=owner[2*i+1];weight[o]=(d+60)**-1.5/sum})
 }
 // The head, hands and feet have thin skin and narrow folds. There the skin is scaled as a whole by
 // the bones it belongs to; these shares are smoothed once along the surface.
 let whole=Array.from({length:count},(_,v)=>{
  const m=new Map();for(let o=v*near;o<v*near+near;o++)if(/^(skull|hand|foot)$/.test(list[from[2*o]].seg))m.set(from[2*o],(m.get(from[2*o])??0)+weight[o])
  return m
 })
 for(let pass=0;pass<8;pass++)whole=whole.map((own,v)=>{
  const k=1/(1+graph[v].length),m=new Map();for(const [b,w] of own)m.set(b,w*k)
  for(const j of graph[v])for(const [b,w] of whole[j])m.set(b,(m.get(b)??0)+w*k)
  return m
 })
 whole=whole.map(m=>{
  const sum=[...m.values()].reduce((a,b)=>a+b,0),top=[...m].sort((a,b)=>b[1]-a[1]).slice(0,6),kept=top.reduce((a,b)=>a+b[1],0)
  return top.map(([b,w])=>[b,w*sum/kept])
 })
 return {from,weight,near,whole}
}
/** Moves the skin with the bones it clings to, smoothed along the surface. */
export function follow(skin,list,{before,move},{from,weight,near,whole},graph,tri,passes=10){
 const n=skin.length/3;let d=new Float32Array(skin.length)
 for(let o=0;o<n*near;o++){
  const b=from[2*o],i=from[2*o+1],v=3*Math.floor(o/near)
  for(let h=0;h<3;h++)d[v+h]+=weight[o]*(list[b].pos[i+h]-before[b][i+h])
 }
 for(let pass=0;pass<passes;pass++){
  const old=d;d=new Float32Array(old.length)
  for(let v=0;v<n;v++){const k=1/(1+graph[v].length);for(let h=0;h<3;h++){let s=old[3*v+h];for(const j of graph[v])s+=old[3*j+h];d[3*v+h]=s*k}}
 }
 whole.forEach((bones,v)=>{
  if(!bones.length)return
  const p=[skin[3*v],skin[3*v+1],skin[3*v+2]],sum=[0,0,0];let share=0
  for(const [b,w] of bones){const q=move(list[b].id,p);share+=w;for(let h=0;h<3;h++)sum[h]+=w*(q[h]-p[h])}
  for(let h=0;h<3;h++)d[3*v+h]=sum[h]+(1-share)*d[3*v+h]
 })
 // Where a triangle still turns over, its corners move more like their neighbours.
 const at=(i,h,k)=>skin[3*i+h]+k*d[3*i+h],a=[0,0,0],b=[0,0,0]
 function cross(f,k,out){
  const [i,j,l]=[tri[f],tri[f+1],tri[f+2]],u=[0,1,2].map(h=>at(j,h,k)-at(i,h,k)),w=[0,1,2].map(h=>at(l,h,k)-at(i,h,k))
  out[0]=u[1]*w[2]-u[2]*w[1];out[1]=u[2]*w[0]-u[0]*w[2];out[2]=u[0]*w[1]-u[1]*w[0]
 }
 let check=Array.from({length:tri.length/3},(_,i)=>3*i)
 for(let pass=0;pass<60;pass++){
  let calm=new Set();const all=pass%10===0;if(all)check=Array.from({length:tri.length/3},(_,i)=>3*i)
  const turned=check.filter(f=>{cross(f,0,a);cross(f,1,b);return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<=0})
  if(!turned.length){if(all)break;pass+=9-pass%10;continue}
  for(const f of turned)for(let h=0;h<3;h++){calm.add(tri[f+h]);for(const j of graph[tri[f+h]])calm.add(j)}
  check=check.filter(f=>calm.has(tri[f])||calm.has(tri[f+1])||calm.has(tri[f+2]))
  const old=d.slice();for(const v of calm){const k=1/(1+graph[v].length);for(let h=0;h<3;h++){let s=old[3*v+h];for(const j of graph[v])s+=old[3*j+h];d[3*v+h]=s*k}}
 }
 for(let i=0;i<skin.length;i++)skin[i]+=d[i]
 return d
}
