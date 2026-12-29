// Builds both bodies at the corners of the DNA sliders and checks the resulting skin.
import {readFileSync} from 'node:fs'
import {build} from 'esbuild'
import assert from 'node:assert/strict'
import {dirname} from 'node:path'
import {fileURLToPath} from 'node:url'
import {BufferGeometry,Float32BufferAttribute} from 'three'
import {atlas,muscleGroups} from './atlas.js'
import {formGenes,types} from './form.js'
import {busts} from './busts.js'
import {topology} from './surface.js'
const here=dirname(fileURLToPath(import.meta.url))
const {outputFiles:[code]}=await build({stdin:{contents:"export * from './dna.js'",resolveDir:here},bundle:true,format:'esm',write:false})
globalThis.localStorage={}
const {D,defaults,model,reshape}=await import('data:text/javascript;base64,'+Buffer.from(code.contents).toString('base64'))
const reference=JSON.parse(readFileSync(here+'/ada.json')),tri=reference.tri
const every=v=>Object.fromEntries(muscleGroups.map(([id])=>['m_'+id,v]))
const fats=v=>Object.fromEntries(muscleGroups.map(([id])=>['f_'+id,v]))
const field=atlas(reference.v,topology(tri,reference.v.length/3))
function area(p,f){
 const [a,b,c]=[3*tri[f],3*tri[f+1],3*tri[f+2]],u=[0,1,2].map(k=>p[b+k]-p[a+k]),w=[0,1,2].map(k=>p[c+k]-p[a+k])
 return [u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]]
}
const ends=(k,groups=['pec','breast','glutes'])=>Object.fromEntries(formGenes.filter(g=>groups.includes(g[6])).map(([id,,a,b],i)=>[id,(i+k)%2?a:b]))
const corners=[ends(0),ends(1),{...ends(0),fat:100,muscle:185,tight:0},{b_size:250,b_sag:100,b_depth:170},{b_size:2},{b_size:2,b_diff:60},{b_size:250,b_diff:-60},...Object.values(types).flat().map(t=>t[1]),...busts(1).map(b=>b.genes),...busts(2).map(b=>b.genes)]
for(const sex of ['ada','male'])for(const gene of [...corners,{},{fat:100},{fat:0,muscle:185,tone:100},{fat:100,muscle:185,tone:100},{fat:0,muscle:45},{arms:115,legs:110,width:125,depth:130,pelvis:125},{height:210},{height:145},{...every(180),muscle:185,fat:0},{...every(50),muscle:45},{m_quadriceps:180,m_calf:50},{inner:100},{tight:100},{tight:0,fat:60},{fat:100,inner:100,tight:0,...fats(250)},{fat:100,tight:100,muscle:185,...fats(30)}]){
 Object.assign(D,defaults,{sex},gene)
 const src=model().v,g=new BufferGeometry()
 g.setAttribute('position',new Float32BufferAttribute(src,3));g.setIndex(tri);g.computeVertexNormals()
 const skin=new Float32Array(src.length);const {aim}=reshape(skin,g.attributes.normal.array,field,new Float32Array(src.length/3))
 let turned=0,low=Infinity,high=-Infinity
 for(let f=0;f<tri.length;f+=3){const a=area(aim,f),b=area(skin,f);if(a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<0)turned++}
 for(let i=1;i<skin.length;i+=3){low=Math.min(low,skin[i]);high=Math.max(high,skin[i])}
 assert.equal(turned,0,sex+' '+JSON.stringify(gene)+' folds')
 assert(Math.abs(high-low-10*D.height)<1.5,sex+' height '+(high-low))
}
// One group at a time: its own place grows and shrinks, the rest of the body stays.
function skinOf(genes){
 Object.assign(D,defaults,{sex:'ada'},genes);const src=model().v,g=new BufferGeometry();g.setAttribute('position',new Float32BufferAttribute(src,3));g.setIndex(tri);g.computeVertexNormals()
 const skin=new Float32Array(src.length);reshape(skin,g.attributes.normal.array,field,new Float32Array(src.length/3));return skin
}
const usual=skinOf({}),sizes=[]
muscleGroups.forEach(([id],g)=>{
 const big=skinOf({['m_'+id]:180}),small=skinOf({['m_'+id]:50}),share=field.shares[g],top=share.indexOf(Math.max(...share)),k=3*top
 const way=(skin,i)=>Math.hypot(skin[i]-usual[i],skin[i+1]-usual[i+1],skin[i+2]-usual[i+2])
 assert(share[top]>.4&&way(big,k)>3&&way(small,k)>2,id+' hardly changes '+share[top]+' '+way(big,k))
 share.forEach((s,i)=>{if(s<.01)assert(way(big,3*i)<1.5,id+' moves skin of others by '+way(big,3*i))})
 sizes.push(id+' '+way(big,k).toFixed(0))
})
// Fat grows in its own zone; the fat inside pushes the belly forward and leaves the limbs; the tauter the skin, the less of it.
muscleGroups.forEach(([id],g)=>{
 const more=skinOf({['f_'+id]:250}),share=field.shares[g],top=share.indexOf(Math.max(...share)),way=i=>Math.hypot(more[3*i]-usual[3*i],more[3*i+1]-usual[3*i+1],more[3*i+2]-usual[3*i+2])
 if(id!=='neck')assert(way(top)>2,'fat of '+id+' hardly grows '+way(top))
 share.forEach((s,i)=>{if(s<.01)assert(way(i)<1.5,'fat of '+id+' moves others by '+way(i))})
})
const belly=skinOf({inner:100});let front=0,limbs=0
for(let i=0;i<usual.length;i+=3){const d=belly[i+2]-usual[i+2];front=Math.max(front,d);if(usual[i+1]<700||Math.abs(usual[i])>300)limbs=Math.max(limbs,Math.abs(d))}
assert(front>50&&limbs<.01,'belly '+front+' limbs '+limbs)
const sheet=p=>{let s=0;for(let f=0;f<tri.length;f+=3)s+=Math.hypot(...area(p,f))/200;return s},loose=sheet(skinOf({tight:0})),mid=sheet(usual),taut=sheet(skinOf({tight:100}))
assert(taut<mid&&taut<loose,`skin ${loose} ${mid} ${taut}`)
// Every gene of form is seen in its own place, on its own body, and nowhere else.
for(const [id,,a,b,,,group] of formGenes)if(group!=='physics'&&!id.endsWith('_firm')){
 let most=0,off=0;for(const end of [a,b]){const p=skinOf({[id]:end});for(let i=0;i<p.length;i+=3){const d=Math.hypot(p[i]-usual[i],p[i+1]-usual[i+1],p[i+2]-usual[i+2]),y=reference.v[i+1];if(group==='glutes'?y>700&&y<1080:y>1100&&y<1440)most=Math.max(most,d);else off=Math.max(off,d)}}
 assert(most>4&&off<.01,id+' moves the skin by '+most+', elsewhere by '+off)
}
// A breast holds the volume that its gene says, in every form; the fifty ready ones are all different.
const litres=p=>{let s=0;for(let f=0;f<tri.length;f+=3){const [a,b,c]=[3*tri[f],3*tri[f+1],3*tri[f+2]];s+=p[a]*(p[b+1]*p[c+2]-p[b+2]*p[c+1])+p[a+1]*(p[b+2]*p[c]-p[b]*p[c+2])+p[a+2]*(p[b]*p[c+1]-p[b+1]*p[c])}return s/6e3}
const fifty=busts(1),skins=fifty.map(b=>skinOf(b.genes)),bare=skins.map((_,i)=>litres(skinOf({...fifty[i].genes,b_size:2}))),off=fifty.map((b,i)=>(litres(skins[i])-bare[i])/2/(12*(b.genes.b_size-2)))
assert.equal(fifty.length,50);assert.deepEqual(busts(1),fifty);assert.notDeepEqual(busts(2),fifty)
for(const [id,,lo,hi] of formGenes.filter(g=>g[6]==='breast')){const all=fifty.map(b=>b.genes[id]);assert(Math.min(...all)>=lo&&Math.max(...all)<=hi&&Math.max(...all)-Math.min(...all)>.55*(hi-lo),id+' is thrown too narrowly')}
console.log(`breasts: ${Math.min(...off).toFixed(2)} to ${Math.max(...off).toFixed(2)} of the volume that is said`)
let alike=Infinity,pair='';for(let i=0;i<50;i++)for(let j=0;j<i;j++){let m=0;for(let k=0;k<usual.length;k+=3)m=Math.max(m,Math.hypot(skins[i][k]-skins[j][k],skins[i][k+1]-skins[j][k+1],skins[i][k+2]-skins[j][k+2]));if(m<alike){alike=m;pair=(i+1)+' / '+(j+1)}}
console.log(`the two most alike differ by ${alike.toFixed(1)} mm: ${pair}`);assert(alike>4,pair)
assert(off.every(x=>x>.7&&x<1.3),'volume of the breasts '+off.map(x=>x.toFixed(2)))
Object.assign(D,defaults)
console.log(`inner fat: belly ${front.toFixed(0)} mm forward; skin ${loose.toFixed(0)} cm2 loose, ${mid.toFixed(0)} usual, ${taut.toFixed(0)} taut`)
console.log(`2 bodies x ${16+corners.length} DNA corners: no turned triangles, exact height; mm at 180%:`,sizes.join(', '))
