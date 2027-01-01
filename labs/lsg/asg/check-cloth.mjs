// The clothes of the page: cloth that the body holds up, not a colour of the skin. And the camera, that far things are smaller in.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {load} from './check-load.mjs'
const {T,clothing,outfit,FABRICS,Lens,suitEdge,suitTrunk,suitCut,dress,plainly}=await load("export * as T from 'three';export {clothing,outfit,FABRICS} from './cloth.js';export {Lens} from './lens.js';export {suitEdge,suitTrunk,suitCut,dress,plainly} from './wear.js'")
const read=f=>JSON.parse(readFileSync(new URL(f,import.meta.url))),ada=read('ada.json')
/** How often the closed skin goes round a point: a line of sight along x, crossings counted by their side. */
function winding(x,tri){
 const C=12,cells=new Map(),key=(a,b)=>a*4096+b
 for(let t=0;t<tri.length;t+=3){const p=[0,1,2].map(i=>3*tri[t+i]),y=p.map(i=>x[i+1]/C),z=p.map(i=>x[i+2]/C+200);for(let a=Math.floor(Math.min(...y));a<=Math.max(...y);a++)for(let b=Math.floor(Math.min(...z));b<=Math.max(...z);b++){const k=key(a,b);if(!cells.has(k))cells.set(k,[]);cells.get(k).push(t)}}
 return (px,py,pz)=>{py+=.0021;pz+=.0013;let n=0;for(const t of cells.get(key(Math.floor(py/C),Math.floor(pz/C+200)))??[]){const [a,b,c]=[0,1,2].map(i=>3*tri[t+i]),Y=[a,b,c].map(i=>x[i+1]-py),Z=[a,b,c].map(i=>x[i+2]-pz),A=Y[1]*Z[2]-Z[1]*Y[2],B=Y[2]*Z[0]-Z[2]*Y[0],D=Y[0]*Z[1]-Z[0]*Y[1];if((A>0&&B>0&&D>0)||(A<0&&B<0&&D<0))if((A*x[a]+B*x[b]+D*x[c])/(A+B+D)>px)n+=A>0?1:-1}return n}
}
for(const man of [false,true]){
 const scan=man?{...ada,...read('male.json')}:ada,n=scan.v.length/3,tri=scan.tri,skin=Float32Array.from(scan.v),near=Array.from({length:n},()=>new Set())
 for(let i=0;i<tri.length;i+=3)for(let k=0;k<3;k++){near[tri[i+k]].add(tri[i+(k+1)%3]);near[tri[i+(k+1)%3]].add(tri[i+k])}
 const graph=near.map(s=>[...s]),edge=suitEdge(scan.v,scan.J,man),cutTo=suitCut(scan.v,!man),g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(skin.slice(),3));g.setIndex(Array.from(tri));g.computeVertexNormals()
 const form=skin.slice();dress(form,g.attributes.normal.array.slice(),edge,suitTrunk(scan.v,scan.J),graph,45,20,cutTo);plainly(skin,cutTo)
 const middle=p=>{let x=0;for(let i=0;i<p.length;i+=3)x+=p[i];return 3*x/p.length},far=[]
 for(const [name,fabric] of Object.entries(FABRICS)){
  const cloth=clothing(tri),faces=cloth.wear(skin,form,edge,man?3:5,fabric);assert.equal(Math.max(...faces),cloth.count-1);{const least=cloth.depths().reduce((a,b)=>Math.min(a,b));assert(least>-4,'cut '+least+' mm beyond the edge')}
  const t=performance.now();for(let i=0;i<40;i++)cloth.step(skin,1/60);const ms=(performance.now()-t)/40
  const p=cloth.points().slice(),round=winding(skin,tri);let bad=0;for(let i=0;i<p.length;i+=3)if(round(p[i],p[i+1],p[i+2])>0)bad++
  const {away,drawn}=cloth.fit();far.push(away);assert(p.every(Number.isFinite));assert(bad<=p.length/3*.002,name+': '+bad+' points in the body');assert(drawn<.25,name+' drawn out '+drawn)
  let top=-1e9,worn=-1e9;for(let i=1;i<p.length;i+=3)top=Math.max(top,p[i]);for(let i=0;i<n;i++)if(edge[i]>0)worn=Math.max(worn,skin[3*i+1]);assert(Math.abs(top-worn)<20,name+' stays up '+(top-worn).toFixed())
  // The body goes 20 mm aside at once: the cloth comes after it, and is with it a second later.
  const aside=skin.map((x,i)=>i%3?x:x+20),was=middle(p);cloth.step(aside,1/60);const lag=was+20-middle(cloth.points());for(let i=0;i<60;i++)cloth.step(aside,1/60);const back=middle(cloth.points())-was-20
  assert(lag>.3,name+' does not lag '+lag);assert(Math.abs(back)<5,name+' stays behind '+back)
  // Torn right through the body by a leap of it, the cloth finds its place again.
  if(name==='tight'){const leap=skin.map((x,i)=>x+[0,-250,-350][i%3]);cloth.step(leap,1/60);cloth.step(skin,1/60);for(let i=0;i<90;i++)cloth.step(skin,1/60);assert(cloth.fit().away<away+15,name+' stays torn off '+cloth.fit().away)}
  console.log(man?'man':'woman',name,cloth.count,'points; off the body',away.toFixed(),'mm, drawn',(100*drawn).toFixed()+'%, lags',lag.toFixed(1),'mm,',ms.toFixed(1),'ms a frame')
 }
 assert(far[2]>far[0]+3,'a loose cut stands off more')
 assert.throws(()=>clothing(tri).wear(skin,form,edge,9,FABRICS.cotton),/garment/)
 // For drawing: it comes to rest, and is sewn anew only for another body.
 const o=outfit(tri),plan=s=>({skin:s,form,inside:edge,openings:man?3:5,fabric:FABRICS.cotton});o.plan(plan(skin));assert(o.worn&&!o.calm);const index=o.geometry.index
 for(let i=0;i<600&&!o.calm;i++){o.follow(skin);await new Promise(r=>setTimeout(r,8))}
 assert(o.calm,'it hangs still');assert(!o.follow(skin));o.plan(plan(skin.slice()));assert.equal(o.geometry.index,index)
}
{// The camera: at the target everything is as large as without a perspective, behind it smaller, before it larger; and depth counts there as much.
 const lens=far=>{const c=new Lens();c.left=-900;c.right=900;c.top=1000;c.bottom=-1000;c.zoom=1.3;c.far_=far;c.position.set(0,900,c.stand);c.lookAt(0,900,0);c.updateProjectionMatrix();c.updateMatrixWorld();return c}
 const at=(c,x,y,z)=>new T.Vector3(x,y,z).project(c),plan=lens(Infinity),near=lens(3000)
 for(const z of [-400,0,400]){const a=at(plan,300,1200,z),b=at(near,300,1200,z);assert(Math.abs(b.x/a.x-3000/(3000-z))<1e-4&&Math.abs(b.y/a.y-3000/(3000-z))<1e-4);assert(Math.abs(b.z)<1)}
 const mm=c=>at(c,0,900,-1).z-at(c,0,900,1).z;assert(Math.abs(mm(near)/mm(plan)-1)<.02,'depth '+mm(near)/mm(plan))
 const ray=new T.Ray(),p=new T.Vector3(120,1500,80);for(const c of [plan,near]){c.sight(p.clone().project(c),ray);assert(ray.distanceToPoint(p)<.05)}
}
console.log('cloth holds; the camera is right')
