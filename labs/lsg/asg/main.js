import {modes,rate,makeRig,pose,prepare,ripple,transmission} from './motion.js'
import {deep,paths} from './deep.js'
import {solver} from './solver.js'
import {skeleton as scanned,nearest,normals as shade,drive,credit} from './bones.js'
import {landmarks} from './flex.js'
import * as genes from './shape.js'
import * as T from 'three'
import {OrbitControls} from 'three/addons/controls/OrbitControls.js'
import {topology,travel,pathTo,lod,levels,response} from './surface.js'
import {atlas,groups,muscleGroups} from './atlas.js'
import {Tissue} from './tissue.js'
import {types,formGenes,bustVolume} from './form.js'
import {busts} from './busts.js'
import data from './ada.json'
import {D,defaults,ranges,load,model,warp,scale,reshape,muscleSize} from './dna.js'
import {chain,chapters,read,write,encode,decode,apply,mutate,isDefault} from './code.js'
import {helix,colour} from './helix.js'
import {suitEdge,suitTrunk,suitCut,dress,sew,overlay,mannequin} from './wear.js'
const $=s=>document.getElementById(s),host=$('view'),V=(...v)=>new T.Vector3(...v),P=a=>V(...a),pi=Math.PI,rad=pi/180,{sin,cos}=Math
import {renderer} from './cpu.js'
const r=renderer()
r.setPixelRatio(Math.min(2,devicePixelRatio));host.prepend(r.domElement)
const scene=new T.Scene(),camera=new T.OrthographicCamera(-1,1,1,-1,1,7000),ctl=new OrbitControls(camera,r.domElement)
ctl.minZoom=.22;ctl.maxZoom=9;ctl.screenSpacePanning=true
const mat=(color,opt={})=>new T.MeshStandardMaterial({color,roughness:.48,metalness:.1,side:T.DoubleSide,...opt}),base=mat(0xe4ddca),hot=mat(0xffaf47,{emissive:0x642608}),cart=mat(0x55ded4),gristle=mat(0xa9c4c6,{roughness:.7}),enamel=mat(0xfbfaf4,{roughness:.25}),flat=(color,opt={})=>new T.MeshBasicMaterial({color,...opt})
scene.add(new T.HemisphereLight(0xfff8ee,0x697a96,1.35))
for(let [x,y,z,c,p] of [[-1,2,2,0xffeee0,2.1],[2,1,-2,0x72dbff,3],[-1,-1,1,0x9dacff,.55]]){let a=new T.DirectionalLight(c,p);a.position.set(x,y,z);scene.add(a)}
const group=()=>{let g=new T.Group();scene.add(g);return g},skeleton=group(),links=group(),guides=group(),pins=group(),muscles=group(),details=group()
const S={bend:0,angle:0,breath:0,axis:false,joints:false,pins:false,muscles:false,skin:false,heat:false,cut:false,bones:true,vec:true}
let focus='all',selected='hL',active=0,body,skinGeometry,weights,bind,dots=[],targets=[],bundles=[],boneList=[],bones={},shifts={},motion=new T.Matrix4(),hinge,shoulder
const graph=topology(data.tri,data.v.length/3),field=atlas(data.v,graph),depths=new Float32Array(graph.length)
const core=solver(data.tri,graph.length),deepWeight=new Float32Array(graph.length)
let deepMode=false,deepID=-1
let inner=null,basis=null,source=null,probe=null,picking=false,selectedField=-1,frameLOD=0,steps=0
try{genes.restore(JSON.parse(localStorage.asgBones01),new Set(scanned({sex:'ada',warp:p=>p,scale:1,thick:1}).map(genes.gene)))}catch{}
let J=model().J, solid=false, normals, originalWeights
function put(o,g,m){const obj=new T.Mesh(g,m);o.add(obj);return obj}
function ball(o,p,sz,m){let a=put(o,new T.SphereGeometry(1,16,12),m);a.position.copy(p);a.scale.copy(typeof sz==='number'?V(sz,sz,sz):P(sz));return a}
function stroke(o,a,color,thru=false){let g=new T.BufferGeometry().setFromPoints(a),l=new T.Line(g,new T.LineBasicMaterial({color,depthTest:!thru,transparent:thru,depthWrite:false}));l.renderOrder=thru?9:0;o.add(l);return l}
function clear(o){for(let c of o.children){c.geometry.dispose();if(![base,hot,cart,gristle,enamel].includes(c.material))c.material.dispose()}o.clear()}
function mix(a,t){let u=Math.min(.99999999,Math.max(0,t))*(a.length-1),k=Math.floor(u);return a[k]+(a[k+1]-a[k])*(u-k)}
// Parallel transported frames. Axial t is normalised arc length, not spline knot index.
function guide(path,w,h=w,seed=[0,0,1]){
 const curve=new T.CatmullRomCurve3(path.map(P)),len=curve.getLength(),n=Math.max(9,Math.ceil(len/9))
 let frame=[],prev=P(seed)
 for(let i=0;i<=n;i++){
  const t=i/n,c=curve.getPointAt(t),z=curve.getTangentAt(t)
  let a=prev.clone().addScaledVector(z,-prev.dot(z))
  if(a.lengthSq()<.0001)a=V(1,0,0).cross(z)
  a.normalize();let b=z.clone().cross(a).normalize();prev=a
  frame.push({c,a,b,z})
 }
 function sample(t,q){
  let k=Math.min(n-1,Math.floor(t*n)),d=t*n-k,F=frame[k],G=frame[k+1],a=F.a.clone().lerp(G.a,d).normalize(),z=F.z.clone().lerp(G.z,d).normalize(),b=z.clone().cross(a).normalize(),c=curve.getPointAt(t)
  a=b.clone().cross(z)
  return {c,p:c.clone().addScaledVector(a,mix(w,t)*cos(q)).addScaledVector(b,mix(h,t)*sin(q)),z,a,b}
 }
 return {frame,sample,len}
}
// An attachment is authored on a guide and then lands on the scanned surface of its bone.
function landed(sample,scan){
 const known=new Map()
 return (t,q)=>{
  const key=t.toFixed(4)+','+q.toFixed(4)
  if(!known.has(key)){const f=sample(t,q);f.p=nearest(scan,f.p);known.set(key,f)}
  const f=known.get(key)
  return Object.fromEntries(Object.entries(f).map(([k,v])=>[k,v.clone()]))
 }
}
const chosen=b=>solid&&!$('dna').hidden&&(gene?genes.gene(b.scan)===gene:genes.groupOf(b.scan)===family)
let family='chest',gene=''
const tint=b=>chosen(b)||b.id===selected&&!solid?hot:b.scan.kind==='bone'?base:b.scan.kind==='tooth'?enamel:gristle
function bone(scan){
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.BufferAttribute(scan.pos,3));g.setAttribute('normal',new T.BufferAttribute(scan.nor,3));g.setIndex(new T.BufferAttribute(scan.tri,1))
 const axis=guide(scan.path,scan.r,scan.r,/^(rib|cost)/.test(scan.id)?[0,1,0]:[0,0,1])
 const B={id:scan.id,name:scan.name,scan,frame:axis.frame,len:axis.len,sample:landed(axis.sample,scan)}
 B.obj=put(skeleton,g,tint(B));B.obj.userData.id=B.id;B.obj.matrixAutoUpdate=false
 bones[B.id]=B;boneList.push(B)
}
// Authored attachment guides for flat and irregular bones, in Ada's template space.
function attach(id,on,path,w,h=w,seed){
 const k=scale()*D.thick/100,g=guide(path.map(p=>shaped(on,warp(p,true))),w.map(x=>x*k),h.map(x=>x*k),seed),B=bones[on]
 const sample=landed(g.sample,B.scan)
 if(id===on)B.sample=sample;else bones[id]={...B,sample}
}
// Bone genes act on the finished body: bones first, then joints, attachments and skin follow them.
let form=null,list=[],marks,joint=name=>form?form.joint(name):warp(J[name])
const shaped=(id,p)=>form?form.move(id,p):p
function build(){
 list=scanned({sex:D.sex,warp:p=>warp(p),scale:scale(),thick:D.thick/100});form=null
 if(!genes.plain()){form=genes.shape(list,name=>warp(J[name]));for(const b of list)b.nor=shade(b.pos,b.tri)}
 marks=landmarks(list)
 for(const b of list)bone(b)
 attach('stern','stern',[[0,1403,-20],[0,1349,3],[0,1278,21],[0,1218,27],[0,1192,25]],[8,11,8,7,3],[18,26,15,17,13,5])
 attach('sac','sac',[[0,967,-134],[0,907,-151],[0,854,-117]],[14,15,6],[46,39,9])
 attach('sk','occ',[[0,1572,-46],[0,1625,-55],[0,1686,-61],[0,1729,-61]],[40,71,82,90,92,92,89,84,76,61,44,6],[37,56,62,67,70,71,71,69,63,53,40,5])
 attach('mx','sphen',[[0,1560,3],[0,1589,2],[0,1612,-4]],[18,29,25],[27,37,48])
 attach('jaw','jaw',[[-57,1594,-50],[-49,1545,-32],[0,1526,27],[49,1545,-32],[57,1594,-50]],[8,11,8,11,8],[6,9,14,9,6])
 for(let d of [1,-1]){
 let s=d>0?'L':'R',j=k=>joint(s.toLowerCase()+'-'+k),B=(k,on,a,w,h=w,seed)=>attach(k+s,on+s,a.map(([x,y,z])=>[d*x,y,z]),w,h,seed)
 B('ilium','ilium',[[58,890,-73],[88,933,-91],[101,980,-114],[104,1034,-131]],[22,40,58,66,61,44,12],[23,24,18,14,11,9,6],[d*.47,0,1])
 B('pub','ilium',[[96,914,-87],[87,879,-39],[39,883,-5],[2,871,-6]],[17,12,9,12])
 B('isch','ilium',[[92,914,-90],[75,842,-115],[52,829,-86],[3,862,-9]],[21,16,10,8])
 B('sc','sc',[[96,1252,-147],[86,1327,-159],[97,1371,-157],[144,1395,-124],[158,1417,-90]],[3,5,6,9,8,7],[4,24,49,42,19,10])
 B('pat','pat',[[145,533,-23],[145,495,-28]],[6,12,6],[12,21,9])
 for(let [p,l,arm] of [[j('shoulder'),19],[j('elbow'),15,1],[j('hand'),12,1],[j('upper-leg'),19],[j('knee'),19],[j('ankle'),14],[bones['cl'+s].frame[0].c.toArray(),9]]){
  l*=scale()*D.thick/100;dots.push({mesh:ball(links,P(p),l,cart),p:P(p),arm:d>0&&!!arm})
 }
 }
 shoulder=P(joint('l-shoulder'))
}
build()
const anchors=[
 ['clL',.78,36,'Дельта · ключиця'],['hL',.47,73,'Дельта · плече'],
 ['scL',.89,8,'Біцепс · лопатка'],['radL',.18,13,'Біцепс · променева'],
 ['stern',.48,51,'Грудний · грудина'],['hL',.24,-18,'Грудний · плече'],
 ['scL',.68,149,'Трицепс · лопатка'],['ulL',.05,178,'Трицепс · ліктьова']]
const defaultPins=anchors.map(a=>a.slice())
try{let a=JSON.parse(localStorage.asg01);anchors.forEach((v,i)=>{if(a?.[i]?.[0]===v[0]&&a[i][1]>=0&&a[i][1]<=1&&Math.abs(a[i][2])<=180){v[1]=+a[i][1];v[2]=+a[i][2]}})}catch{}
const row=(l,v)=>'<div class="row"><span>'+l+'</span><b>'+v+'</b></div>'
function initWeights(){
 let G=skinGeometry=new T.BufferGeometry();bind=new Float32Array(data.v)
 G.setAttribute('position',new T.BufferAttribute(bind.slice(),3));G.setIndex(data.tri)
 G.setAttribute('color',new T.BufferAttribute(new Float32Array(bind.length),3))
 weights=[]
 // bind holds Ada's unmodified vertices here, so the bones must be unmodified too, whatever DNA was saved.
 const rest=Object.fromEntries(scanned({sex:'ada',warp:p=>p,scale:1,thick:1}).map(b=>[b.id,b]))
 let ref=boneList.map(({id})=>guide(rest[id].path,rest[id].r).frame.map(({c})=>c))
 let maxErr=0
 for(let i=0;i<bind.length;i+=3){
  let x=bind[i],y=bind[i+1],z=bind[i+2],closest=[]
  for(let k=0;k<ref.length;k++){
   let best=1e15
   for(let p of ref[k]){
    let dx=x-p.x,dy=y-p.y,dz=z-p.z,q=dx*dx+dy*dy+dz*dz
    if(q<best)best=q
   }
   if(closest.length<4||closest[3].q>best){closest.push({b:boneList[k],q:best});closest.sort((a,b)=>a.q-b.q);closest.length=Math.min(4,closest.length)}
  }
  let sum=0;for(let a of closest){sum+=a.w=1/((a.q+120)**2)}
  let chk=0;for(let a of closest)chk+=a.w/=sum
  maxErr=Math.max(maxErr,Math.abs(chk-1));weights.push(closest)
 }
 console.log('ASG QA',weights.length,boneList.length,maxErr)
 body=put(scene,G,new T.MeshBasicMaterial({transparent:true,side:T.FrontSide,vertexColors:true,depthWrite:false,opacity:.115}));body.frustumCulled=false
}
initWeights()
originalWeights=weights.map(w=>w.map(a=>a.b.id))
const shell=body.material, suit=mat(0x56b6ba),ghost=mat(0xffffff,{transparent:true,opacity:.3,depthWrite:false,side:T.FrontSide,vertexColors:true})
let xray=false,suitMode='on'
try{if(['clear','off'].includes(localStorage.asgSuit))suitMode=localStorage.asgSuit}catch{}
const suited=()=>solid&&focus!=='map'
const cloth=suitEdge(data.v,data.J),around=suitTrunk(data.v,data.J),cutTo=suitCut(data.v,D.sex!=='male'),clothShown={value:0}
skinGeometry.setAttribute('suit',new T.BufferAttribute(cloth,1));sew(suit,clothShown)
const film=overlay(skinGeometry,cloth,graph);scene.add(film.mesh)
function skin(){
 body.visible=solid||S.skin||S.heat;if(!body.visible)return
 let g=skinGeometry.attributes,v=V(),tmp=V(),c=new T.Color(),peak=0,total=0
 for(let i=0;i<weights.length;i++){
  let w=0;v.setScalar(0)
  for(let a of weights[i]){
   if(a.b.id===selected)w=a.w
   v.addScaledVector(tmp.fromArray(bind,3*i).applyMatrix4(a.b.obj.matrix),a.w)
  }
  peak=Math.max(peak,w);if(w>.01)total++
  g.position.setXYZ(i,v.x,v.y,v.z)
  if(S.heat)c.setHSL(.65-.64*Math.sqrt(w),.84,.22+.38*Math.sqrt(w));else c.set(0x67d9ff)
  g.color.setXYZ(i,c.r,c.g,c.b)
 }
 if(suited()){
  skinGeometry.computeVertexNormals()
  const laid=suitMode==='on'?g.position.array:g.position.array.slice();if(suitMode!=='off')dress(laid,g.normal.array,cloth,around,graph,45,20,cutTo)
  if(suitMode!=='on')mannequin(g.position.array,g.normal.array,cloth,graph)
  if(suitMode==='clear'){skinGeometry.computeVertexNormals();const {out,press}=film.take(laid);$('gap').textContent=`відходить до ${Math.round(out)} мм, притискає до ${Math.round(press)} мм`}
 }
 g.color.needsUpdate=g.position.needsUpdate=true
 look()
 if(solid){core.configure(depths,1.15*scale());skinGeometry.computeVertexNormals();rest=g.position.array.slice();N=g.normal.array.slice();inner=rest.map((x,i)=>x-N[i]*depths[Math.floor(i/3)]);body.geometry.computeBoundingSphere();suit.roughness=.86-.45*D.tone/100}
 shell.opacity=S.heat?.75:.11
 $('weights').innerHTML=S.heat?row('Вага > 1% · вершин',total)+row('Максимум',(100*peak).toFixed(1)+'%'):''
}
function xf(b,t,q){let a=b.sample(t,q),m=b.obj.matrix;for(let k of ['c','p'])a[k].applyMatrix4(m);for(let k of ['z','a','b'])a[k].transformDirection(m);return a}
// Outlines of the bone surface in eleven planes across its axis.
function section({scan:{pos,tri},frame,obj}){
 const pts=[]
 for(let i=1;i<12;i++){
  const {c,z}=frame[Math.round(i/12*(frame.length-1))],side=j=>(pos[j]-c.x)*z.x+(pos[j+1]-c.y)*z.y+(pos[j+2]-c.z)*z.z
  const near=j=>Math.hypot(pos[j]-c.x,pos[j+1]-c.y,pos[j+2]-c.z)<60*scale()
  for(let f=0;f<tri.length;f+=3){
   const hit=[]
   for(let h=0;h<3;h++){
    const a=tri[f+h]*3,b=tri[f+(h+1)%3]*3,u=side(a),v=side(b)
    if(u<0!==v<0&&near(a))hit.push(V().fromArray(pos,a).lerp(V().fromArray(pos,b),u/(u-v)))
   }
   if(hit.length===2)pts.push(...hit)
  }
 }
 const l=new T.LineSegments(new T.BufferGeometry().setFromPoints(pts),new T.LineBasicMaterial({color:0xffdb86,depthTest:false,transparent:true}))
 l.applyMatrix4(obj.matrix);l.renderOrder=9;details.add(l)
}
function poseBones(of){
 for(let b of boneList){const m=of(b.scan);if(m)b.obj.matrix.copy(m);else b.obj.matrix.identity();b.obj.matrixWorldNeedsUpdate=true}
}
// Body in motion with the skeleton inside: the same bones, moved by the segment matrices of the exercise.
const seeThrough=()=>solid&&xray&&!($('lab').hidden&&$('dna').hidden)
function look(){
 clothShown.value=suited()&&suitMode==='on'?1:0;film.mesh.visible=suited()&&suitMode==='clear';$('suits').hidden=!suited();$('gap').hidden=suitMode!=='clear'
 for(const b of $('suits').querySelectorAll('button')){const on=b.dataset.suit===suitMode;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on)}
 skeleton.visible=S.bones||seeThrough()
 body.material=!solid?shell:seeThrough()?ghost:suit
}
let moved=false
function moveBones(){
 if(!seeThrough())return
 if(walk&&runner){poseBones(drive(runner.rig,pose(runner.rig,mode,phase,tempo).mats));moved=true}
 else if(moved){poseBones(()=>null);moved=false}
}
function update(){
 clear(internal)
 clear(bundled);clear(guides);clear(pins);clear(muscles);clear(details)
 motion.makeTranslation(...shoulder.toArray()).multiply(new T.Matrix4().makeRotationZ(S.angle*rad)).multiply(new T.Matrix4().makeTranslation(...shoulder.clone().negate().toArray()))
 let elbow=P(joint('l-elbow')),fore=motion.clone().multiply(new T.Matrix4().makeTranslation(...elbow.toArray())).multiply(new T.Matrix4().makeRotationAxis(V(.75,.66,0).normalize(),-S.bend*rad)).multiply(new T.Matrix4().makeTranslation(...elbow.clone().negate().toArray()))
 const about=(p,m)=>new T.Matrix4().makeTranslation(...p.toArray()).multiply(m).multiply(new T.Matrix4().makeTranslation(...p.clone().negate().toArray()))
 // Breathing: each rib turns about its own head, the sternum rides on their front ends.
 const inhale=new T.Matrix4().makeRotationX(-rad*S.breath*.053),ribs=Array.from({length:12},(_,i)=>about(bones['rib'+i+'L'].frame[0].c,inhale)),chest=about(bones.rib3L.frame[0].c,inhale)
 const girdle=about(shoulder,new T.Matrix4().makeRotationZ(S.angle*rad*.2))
 poseBones(({id,seg,side})=>{
  if(id==='stern')return chest
  let k=/^(rib|cost)(\d+)/.exec(id)
  if(k){
   const m=ribs[k[2]];if(k[1]==='rib')return m
   return m.clone().setPosition(V().setFromMatrixPosition(m).lerp(V().setFromMatrixPosition(chest),.5))
  }
  if(side<1)return null
  return id==='scL'?girdle:seg==='upper'?motion:seg==='fore'||seg==='hand'?fore:null
 })
 for(let b of boneList){
  b.obj.material=tint(b)
  if(S.axis&&b.scan.kind==='bone'&&b.scan.seg!=='skull')stroke(guides,b.frame.map(v=>v.c.clone().applyMatrix4(b.obj.matrix)),b.id===selected?0xffffff:0x50e2fa,true)
 }
 for(let d of dots){d.mesh.position.copy(d.p);if(d.arm)d.mesh.position.applyMatrix4(d.p.distanceTo(elbow)<1?motion:fore)}
 look();links.visible=S.joints
 const B=bones[selected]
 if(S.cut)section(B)
 let A=anchors.map(([id,t,q])=>xf(bones[id],t,rad*q))
 if(S.pins)A.forEach(({p,c,z},i)=>{
  let m=flat(i===active?0xffef99:0xff7959,{depthTest:false,transparent:true});ball(pins,p,i===active?6:4,m).renderOrder=14
  if(i===active&&S.vec){
   for(let [dir,col] of [[p.clone().sub(c).normalize(),0xffcb58],[z,0x6fffe0],[z.clone().cross(p.clone().sub(c)).normalize(),0x86abff]]){
    let h=p.clone().addScaledVector(dir,46)
    stroke(details,[p,h],col,true);let tip=put(details,new T.ConeGeometry(3.4,10,12),flat(col,{depthTest:false,transparent:true}));tip.position.copy(h);tip.quaternion.setFromUnitVectors(V(0,1,0),dir);tip.renderOrder=13
   }
  }
 })
 let lengths=[]
 musclesAt(A,lengths,elbow.clone().applyMatrix4(motion))
 if(deepMode)drawInternal();else if(S.muscles&&!solid&&['all','back'].includes(focus))drawBundles()
 const hipWidth=2*Math.abs(joint('l-upper-leg')[0])
 $('meters').innerHTML=(form&&high?row('Зріст з урахуванням кісток',((high-low)/10).toFixed(1)+' см'):'')+row('Між центрами кульшових суглобів',hipWidth.toFixed(0)+' мм')+row('Індекс маси плечової кістки',(D.density*(D.thick/100)**2*scale()**2*bones.hL.len/252.4).toFixed(0)+'%')
 let a=A[active]
 const box=new T.Box3().setFromArray(B.scan.pos).getSize(V())
 $('stats').innerHTML=row('Довжина осі',B.len.toFixed(1)+' мм')+row('Габарити X · Y · Z',box.toArray().map(x=>x.toFixed(0)).join(' × ')+' мм')+row('Поверхня скана',(B.scan.tri.length/3).toLocaleString('uk-UA')+' трикутників')+'<div id="weights"></div>'
 $('info').innerHTML=row('XYZ · мм',a.p.toArray().map(x=>x.toFixed(1)).join('  '))+row('Довжина шляху',lengths[active>>1].toFixed(1)+' мм')
 $('readout').innerHTML=boneList.filter(b=>b.scan.kind==='bone').length+' кісток　 /　'+anchors.length+' кріпл.<br>'+ (S.heat?'ВАГА　0 — 1':S.muscles?'М’ЯЗОВІ ШЛЯХИ':'АНАТОМІЧНИЙ ГРАФ')
 $('counts').textContent=weights.length.toLocaleString('uk-UA')+' вершин　·　4 впливи на вершину'
 $('bone').value=selected;$('anchor').value=active
 for(let [k,b] of Object.entries(btns))b.classList.toggle('on',S[k])
 for(let [id,v] of Object.entries({bend:S.bend,angle:S.angle,breath:S.breath,t:anchors[active][1]*100,q:anchors[active][2]})){$(id).value=v;$(id+'out').value=Math.round(v)+(['angle','bend','q'].includes(id)?'°':'%')}
 skin()
 if(solid&&focus==='map'){paint();drawLayer()}else if(solid)paint()
 render()
}
function render(){
 showLOD();film.follow();if(marker.visible)marker.quaternion.copy(camera.quaternion);r.render(scene,camera)
 let a=anchors[active],p=(S.pins?xf(bones[a[0]],a[1],a[2]*rad).p:xf(bones[selected],.5,0).c).project(camera),l=$('label')
 l.textContent=S.pins?a[3]:bones[selected].name
 let x=(p.x+1)*host.clientWidth/2,y=(1-p.y)*host.clientHeight/2
 l.hidden=deepMode||solid||x<0||y<0||x>host.clientWidth||y>host.clientHeight
 l.style.left=Math.max(6,Math.min(host.clientWidth-l.offsetWidth-7,x+23))+'px';l.style.top=Math.max(5,Math.min(host.clientHeight-70,y-16))+'px'
}
function resize(){
 let w=host.clientWidth,h=host.clientHeight;r.setSize(w,h,false)
 let aspect=w/h,range=Math.max(span,span*(['all','dna','map'].includes(focus)?.71:1.04)/aspect)/2
 camera.left=-range*aspect;camera.right=range*aspect;camera.top=range;camera.bottom=-range;camera.updateProjectionMatrix();render()
}
let span=2000,btns={},navs={}
function button(node,name,fn){let e=document.createElement('button');e.textContent=name;e.onclick=fn;$(node).append(e);return e}
for(let [k,n,color] of [['bones','Кістки'],['axis','Осі'],['joints','Суглоби'],['cut','Перерізи','#ffd36b'],['pins','Кріплення','#ff835a'],['vec','Вектори'],['muscles','М’язи','#ff805c'],['skin','Оболонка'],['heat','Ваги','#ffd36b']]){
 let b=btns[k]=button('layers',n,()=>{if(solid||deepMode&&k==='muscles'){view('all')}S[k]=!S[k];if(k==='skin')S.heat=false;if(k==='heat')S.skin=false;if(k==='vec'&&S.vec)S.pins=true;update()});if(color)b.style.setProperty('--dot',color)
}
function slider(node,k,name,min,max,fn,defer=false){
 let box=document.createElement('div');box.innerHTML='<div class="row">'+name+'<output id="'+k+'out"></output></div><input aria-label="'+name+'" type="range" min="'+min+'" max="'+max+'" id="'+k+'">';$(node).append(box)
 $(k).oninput=()=>{fn(+$(k).value);if(!defer)update()}
}
slider('pose','angle','Відведення лівої руки',0,108,v=>S.angle=v)
slider('pose','breath','Вдих · тест дуг',0,100,v=>S.breath=v)
for(let b of boneList)$('bone').add(new Option(b.name,b.id))
for(let [i,a] of anchors.entries())$('anchor').add(new Option(a[3],i))
function choose(){selected=anchors[active][0];S.pins=true;S.vec=true;try{localStorage.asg01=JSON.stringify(anchors)}catch{}}
$('anchor').onchange=()=>{active=+$('anchor').value;choose();update()}
$('bone').onchange=()=>{selected=$('bone').value;S.pins=false;update()}
slider('adjust','t','Позиція вздовж осі',0,100,v=>{anchors[active][1]=v/100;choose()})
slider('adjust','q','Кут навколо осі',-180,180,v=>{anchors[active][2]=v;choose()})
$('restore').onclick=()=>{anchors[active]=defaultPins[active].slice();choose();update()}
const views={
 map:['М’язи','Атлас м’язів',[0,847,-73],[0,0,1],2070,'79 ПАРНИХ ПОЛІВ'],
 dna:['Форма','Поверхня тіла',[0,847,-73],[0,0,1],2000,'DNA　/　ОБОЛОНКА'],
 all:['Скелет','Повний скелет',[0,847,-73],[0,0,1],2000,'ФРОНТ　/　ММ'],
 rib:['Груди','Грудна клітка',[0,1268,-60],[.65,.21,1],663,'24 РЕБРА　/　ВДИХ'],
 arm:['Плече','Ліве плече',[198,1318,-61],[.24,.12,1],550,'КРІПЛЕННЯ　/　XYZ'],
 back:['Спина','Задня проєкція',[0,1265,-76],[-.26,.1,-1],762,'ЛОПАТКИ　/　ХРЕБЕТ'],
 wt:['Ваги','Вплив на сітку',[188,1290,-54],[.04,.04,1],640,'СИНІЙ 0　→　ЧЕРВОНИЙ 1']}
function view(k){
 walk=false;runner=null;mode="idle";seat.visible=false;$('exercise').value=mode
 deepMode=false;$('deepView').classList.remove('on');$('deepData').textContent='';$('deepPick').value='-1'

 $('mapText').textContent='';selectedField=-1;$('groups').value='-1';suit.vertexColors=false;suit.needsUpdate=true;baseColors=null
 layer=2;$('shell').value=2;suit.color.set(0x56b6ba);clearShot();walk=paused=false;$('pause').classList.remove('on');$('walk').classList.remove('on');solid=k==='dna'||k==='map';focus=k;let [n,title,t,dir,h,sub]=views[k];span=h
 Object.assign(S,{bones:true,joints:false,axis:false,skin:false,pins:false,muscles:false,heat:false,cut:false,vec:true})
 if(solid){S.bones=false;S.vec=false}
 selected='hL';active=1
 if(k==='rib'){S.muscles=true;S.axis=true;S.cut=true;selected='rib5L'}
 if(k==='arm'){S.cut=S.pins=S.muscles=true}
 if(k==='back'){selected='scL';S.skin=true}
 if(k==='wt'){S.heat=true;S.axis=true}
 $('title').textContent=title;$('sub').textContent=sub;for(let v in navs)navs[v].classList.toggle('on',v===k)
 camera.zoom=1;camera.position.copy(ctl.target).add(P(dir).normalize().multiplyScalar(2600));recenter();update()
 if(['arm','wt','rib','back'].includes(k))panel(false)
 if(k==='map'){panel(false);layer=0;paint();drawLayer()}if(k==='dna')panel(true);if(k==='all')panel(false)
}
for(let k in views)navs[k]=button('nav',views[k][0],()=>view(k))
$('reset').onclick=()=>{S.bend=S.angle=S.breath=0;view('all')}
if(window.Rengine){$('native').hidden=false;$('native').onclick=()=>window.Rengine.openViewer()}
const ray=new T.Raycaster();let down
r.domElement.onpointerdown=e=>down=[e.clientX,e.clientY]
r.domElement.onpointerup=e=>{
 if(!down||Math.hypot(e.clientX-down[0],e.clientY-down[1])>5)return
 let b=r.domElement.getBoundingClientRect();ray.setFromCamera({x:2*(e.clientX-b.left)/b.width-1,y:1-2*(e.clientY-b.top)/b.height},camera)
 if(solid){
  let h=ray.intersectObject(body,false)[0];if(!h)return
  let ids=[h.face.a,h.face.b,h.face.c].sort((a,b)=>V().fromBufferAttribute(skinGeometry.attributes.position,a).distanceTo(h.point)-V().fromBufferAttribute(skinGeometry.attributes.position,b).distanceTo(h.point))
  if(focus==='map'){let id=ids.map(i=>field.owner[i]).find(Boolean);selectField(id?id-1:-1)}
  else if(!$('dna').hidden)touchBody(ids[0])
  else if(!$('lab').hidden){if(picking){probe=ids[0];picking=false;trace()}else aim(h.point,ids)}
  return
 }
 if(deepMode){let h=ray.intersectObjects(internal.children,false)[0];if(h){deepID=h.object.userData.id;$('deepPick').value=deepID;update();return}}
 if(bundled.children.length){let b=ray.intersectObjects(bundled.children,false)[0];if(b){let k=b.object.userData.field;$("mapText").textContent=groups[k].name;$("groups").value=k;return}}
 let hit=ray.intersectObjects(skeleton.children,false)[0]
 if(S.bones&&hit){selected=hit.object.userData.id;S.pins=false;update()}
}
ctl.addEventListener('change',render);new ResizeObserver(resize).observe(host)
window.inspectASG=()=>({segments:boneList.length,points:anchors.length,finite:boneList.every(b=>b.obj.geometry.attributes.position.array.every(Number.isFinite)),pose:S.angle,selected,xyz:$('info').innerText})
window.asgMetrics=()=>{
 let residual=0,orthogonal=0,weightError=0
 for(let [id,t,q] of anchors){
  const p=bones[id].sample(t,q*rad).p;residual=Math.max(residual,nearest(bones[id].scan,p).distanceTo(p))
 }
 for(let bone of boneList)for(let {a,b,z} of bone.frame){
  orthogonal=Math.max(orthogonal,Math.abs(a.clone().cross(b).dot(z)-1),Math.abs(a.dot(z)),Math.abs(b.dot(z)))
 }
 for(let w of weights)weightError=Math.max(weightError,Math.abs(w.reduce((s,v)=>s+v.w,0)-1))
 return {residual,orthogonal,weightError}
}

function panel(which){
 const id=which===true?'dna':which===false?'bonesUI':which
 for(let [tab,key] of [['genes','dna'],['inspect','bonesUI'],['test','lab']]){
  $(key).hidden=id!==key;$(tab).classList.toggle('on',id===key)
 }
 document.querySelector('aside').scrollTop=0
 for(const b of boneList)b.obj.material=tint(b)
 look();moveBones()
}
function recenter(){
 let [,,t,,,]=views[focus],k=scale(),prev=ctl.target.clone()
 span=views[focus][4]*k*(['all','dna','map'].includes(focus)&&high?Math.max(1,(high-low)/(D.height*10)):1)
 ctl.target.copy(P(focus==='all'||focus==='dna'||focus==='map'?[0,high?(low+high)/2:D.height*5,-75*k]:shaped({rib:'stern',arm:'hL',back:'sp12',wt:'hL'}[focus],warp(t,true))))
 camera.position.add(ctl.target.clone().sub(prev));ctl.update();resize()
}
let clinging=null,low=0,high=0,touchBody=()=>{}
function rebuild(rough=false){
 runner=null;phase=0;
 J=model().J
 clear(skeleton);clear(links);boneList=[];bones={};dots=[];build()
 for(let i=0;i<weights.length;i++)for(let j=0;j<4;j++)weights[i][j].b=bones[originalWeights[i][j]]
 if(!normals||normals.sex!==D.sex){
  let g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(model().v,3));g.setIndex(data.tri);g.computeVertexNormals()
  normals=g.attributes.normal.array;normals.sex=D.sex;g.dispose()
 }
 pads=reshape(bind,normals,field,depths)
 if(form){
  // The hold of the skin on the bones belongs to one body profile; only bone genes may reuse it.
  const profile=JSON.stringify(D)
  if(clinging?.profile!==profile)clinging={profile,...genes.cling(bind,list,form.before,graph)}
  genes.follow(bind,list,form,clinging,graph,data.tri)
 }
 low=Infinity;high=-Infinity;for(let i=1;i<bind.length;i+=3){low=Math.min(low,bind[i]);high=Math.max(high,bind[i])}
 if(!rough)buildInternalInfluence()                 // the deep muscles are not in sight while a gene is pulled
 clearShot();recenter();update();if(solid&&focus!=='map'&&layer!==2)run()
 try{localStorage.asgDNA02=JSON.stringify(D);localStorage.asgBones01=JSON.stringify(genes.B)}catch{}
}
function initDNA(){
 let pending=0,timer=0,rested=0
 // While a gene is pulled the body follows as fast as it can, and leaves time between for the strand itself.
 function sync(rough=false){
  $('sex').value=D.sex;show()
  for(let [id,,, , ,unit] of ranges){$(id).value=D[id];$(id+'out').value=D[id]+unit}
  const go=()=>{timer=0;const t0=performance.now();rebuild(rough);const t1=performance.now();rested=t1+.5*(t1-t0)}
  if(rough){timer||=setTimeout(()=>{cancelAnimationFrame(pending);pending=requestAnimationFrame(go)},Math.max(0,rested-performance.now()));return}
  clearTimeout(timer);timer=0;cancelAnimationFrame(pending);pending=requestAnimationFrame(go)
 }
 for(let [id,title,a,b] of ranges)slider('morph',id,title,a,b,v=>{D[id]=v;sync()},true)
 $('sex').onchange=()=>{D.sex=$('sex').value;sync();keep()}
 $('base').onclick=()=>{Object.assign(D,defaults);genes.reset();sync();size();keep()}
 // Bone genes: a group as a whole, or one bone in it. Paired bones change together.
 const names=new Map();for(const b of list)if(!names.has(genes.gene(b)))names.set(genes.gene(b),b)
 const label=b=>b.name.replace(/ · [ЛП]$/,''),changed=(kind,id)=>genes.B[kind][id]?' ●':''
 function size(){
  const values=(gene?genes.B.bones[gene]:genes.B.groups[family])??[100,100,100]
  $('family').replaceChildren(...genes.groups.map(([id,n])=>new Option(n+changed('groups',id),id)));$('family').value=family
  $('gene').replaceChildren(new Option('Уся група',''),...[...names].filter(([,b])=>genes.groupOf(b)===family).map(([id,b])=>new Option(label(b)+changed('bones',id),id)));$('gene').value=gene
  values.forEach((v,i)=>{$('size'+i).value=v;$('size'+i+'out').value=v+'%'})
  const count=Object.keys(genes.B.groups).length+Object.keys(genes.B.bones).length;$('sized').textContent=count?'Змінено записів: '+count:'Усі кістки мають базовий розмір'
 }
 genes.axes.forEach((n,i)=>slider('sizes','size'+i,n,...genes.limits,()=>{
  const values=[0,1,2].map(k=>+$('size'+k).value);genes.set(gene?'bones':'groups',gene||family,values)
  if(!xray)seeBones(true)
  $('size'+i+'out').value=values[i]+'%';sync()
 },true))
 for(let i=0;i<3;i++)$('size'+i).onchange=size
 $('family').onchange=()=>{family=$('family').value;gene='';size();seeBones(true)}
 $('gene').onchange=()=>{gene=$('gene').value;size();seeBones(true)}
 $('sizeOne').onclick=()=>{genes.set(gene?'bones':'groups',gene||family,[100,100,100]);size();sync()}
 $('sizeAll').onclick=()=>{genes.reset();size();sync()}
 $('toGene').onclick=()=>{const b=bones[selected].scan;family=genes.groupOf(b);gene=genes.gene(b);size();view('dna');seeBones(true);$('boneSliders').open=true;$('family').scrollIntoView()}
 // The strand. Every settled change is kept as its code, so a step back is just the code before it.
 let seed=1;try{seed=+localStorage.asgBusts||1}catch{}
 let strand=null,ready=busts(seed);const past=[]
 const code=()=>encode(names.keys())
 function show(){
  if(!strand)return
  const g=strand.gene(),v=Math.round(read(g)),bar=$('geneBar')
  bar.min=g.min;bar.max=g.max;bar.value=v;$('geneName').textContent=g.name;$('geneOut').value=v+g.unit;$('plainGene').disabled=isDefault(g)
  const kinds=types[g.group],female=D.sex!=='male'||g.group!=='breast'
  if($('types').dataset.of!==g.group){$('types').dataset.of=g.group;$('types').replaceChildren();for(const [name,set] of kinds??[]){const b=button('types',name,()=>{for(const [id,,,,def,,group] of formGenes)if(group===g.group)D[id]=set[id]??def;sync();keep()});b.genes=set}}
  $('types').hidden=!kinds;for(const b of $('types').children)b.classList.toggle('on',formGenes.every(([id,,,,def,,group])=>group!==g.group||D[id]===(b.genes[id]??def)))
  $('busts').hidden=g.group!=='breast'||!female;$('bust').value=ready.findIndex(b=>Object.entries(b.genes).every(([id,v])=>D[id]===v))
  $('push').hidden=!['muscles','fat','skin','breast','glutes','physics'].includes(g.group);$('formSay').textContent=female?g.group==='breast'?'Одна грудь: '+bustVolume(D)+' см³':'':'Ці гени діють лише на жіночій основі тіла'
  for(const b of $('chapters').children){const on=b.dataset.id===g.group;if(on&&!b.classList.contains('on'))$('chapters').scrollTo({left:b.offsetLeft-$('chapters').offsetLeft-60,behavior:'smooth'});b.classList.toggle('on',on)}
  if(document.activeElement!==$('code'))$('code').value=code().replace(/(.{4})/g,'$1 ').trim()
  $('undo').disabled=past.length<2;strand.draw()
 }
 function keep(){const c=code();if(past.at(-1)!==c){past.push(c);if(past.length>200)past.shift()}show()}
 function put(g,value,done){const was=read(g),now=write(g,value);if(now!==was||done)sync(!done);if(now!==was&&g.axis!==undefined)size();if(done)keep()}
 function use(text){const o=decode(text,names.keys());if(o.error)return o.error;apply(o);size();sync()}
 function say(text,bad=false){$('codeSay').textContent=text;$('codeSay').classList.toggle('bad',bad)}
 strand=helix($('helix'),{change:put,pick(g){
  if(g.axis!==undefined){family=g.group;gene='';size()}
  for(const b of boneList)b.obj.material=tint(b)
  show();if(xray)render()
 }})
 for(const [id,name] of chapters){const b=button('chapters',name,()=>strand.go(chain.find(g=>g.group===id)));b.dataset.id=id;b.style.setProperty('--hue',colour({group:id},62))}
 // Ready ones, always shown in the suit.
 const listed=()=>$('bust').replaceChildren(new Option('Своя форма',-1),...ready.map((b,i)=>new Option(i+1+'. '+b.name,i)))
 const bust=i=>{const b=ready[(i+ready.length)%ready.length];Object.assign(D,b.genes);if(suitMode!=='on'){suitMode='on';try{localStorage.asgSuit='on'}catch{}}sync();keep()}
 const bustCodes=()=>{const now={...D},out=ready.map((b,i)=>{Object.assign(D,b.genes);return i+1+'. '+b.name+'\n'+code()});Object.assign(D,now);return out.join('\n\n')}
 listed();$('bustNew').onclick=()=>{seed=1+Math.floor(Math.random()*1e9);ready=busts(seed);try{localStorage.asgBusts=seed}catch{}listed();bust(0)}
 $('bust').onchange=()=>+$('bust').value<0?show():bust(+$('bust').value);$('bustNext').onclick=()=>bust(+$('bust').value+1);$('bustBack').onclick=()=>bust(Math.max(0,+$('bust').value)-1)
 $('bustAll').onclick=async()=>{try{await navigator.clipboard.writeText(bustCodes());say('50 кодів скопійовано')}catch{$('code').value=bustCodes();$('code').focus();$('code').select();say('Коди виділено, скопіюйте їх')}}
 for(const b of $('push').querySelectorAll('button'))b.onclick=()=>nudge(b.dataset.way.split(',').map(Number))
 $('geneBar').oninput=()=>put(strand.gene(),+$('geneBar').value,false);$('geneBar').onchange=()=>put(strand.gene(),+$('geneBar').value,true)
 $('plainGene').onclick=()=>put(strand.gene(),strand.gene().def,true)
 $('mutate').onclick=()=>{const n=mutate().length;size();sync();keep();say('Змінено генів: '+n)}
 $('undo').onclick=()=>{if(past.length<2)return;past.pop();use(past.at(-1));say('')}
 $('copyCode').onclick=async()=>{try{await navigator.clipboard.writeText(code());say('Код скопійовано')}catch{$('code').focus();$('code').select();say('Код виділено, скопіюйте його')}}
 $('useCode').onclick=()=>{const wrong=use($('code').value);$('code').blur();if(wrong)say(wrong,true);else{keep();say('Код застосовано')}}
 for(const b of $('suits').querySelectorAll('button'))b.onclick=()=>{suitMode=b.dataset.suit;try{localStorage.asgSuit=suitMode}catch{}clearShot();runner=null;update();if(walk){paused=false;$('pause').classList.remove('on');run()}}
 // A touch on the body turns the strand to the genes of the bones beneath.
 // In the chapters of muscles and fat it is their group that is found, elsewhere the bone.
 touchBody=i=>{
  if(['pec','breast','glutes','physics'].includes(strand.gene().group))return
  const kind={muscles:'m_',fat:'f_'}[strand.gene().group],share=muscleGroups.map((m,k)=>field.shares[k][i]),most=share.indexOf(Math.max(...share))
  const g=kind?share[most]>.1&&chain.find(g=>g.id===kind+muscleGroups[most][0]):chain.find(g=>g.group===genes.groupOf(weights[i][0].b.scan));if(g)strand.go(g)
 }
 for(const box of ['morph','sizes'])$(box).addEventListener('change',keep)
 $('sizeOne').addEventListener('click',keep);$('sizeAll').addEventListener('click',keep)
 window.asgStrand={bustCodes,chain,code,use,go:id=>strand.go(chain.find(g=>g.id===id),true),gene:()=>strand.gene().id,read:id=>read(chain.find(g=>g.id===id)),height:()=>high-low}
 size();keep()
 $('bundles').onclick=()=>{view('all');S.muscles=true;update();$('title').textContent='М’язові пучки';$('sub').textContent='МОДЕЛЬ ПРИВ’ЯЗОК'}
 $('genes').onclick=()=>view('dna');$('inspect').onclick=()=>{if(solid&&focus!=='map')view('all');panel(false)}
 $('test').onclick=()=>{S.angle=S.bend=S.breath=0;view('dna');panel('lab');paint();angleView(.86);exercise('walk')}
 slider('pose','bend','Згин ліктя',0,135,v=>S.bend=v)
 initLab();sync();view('dna')
}

import {fascia} from './mechanics.js'
function musclesAt(A,lengths,el){
 const via=[shoulder.clone().add(V(48,26,34).multiplyScalar(scale())),A[2].p.clone().lerp(A[3].p,.52).add(V(9+S.bend*.14,4,43+S.bend*.14).multiplyScalar(scale())),A[4].p.clone().lerp(A[5].p,.54).add(V(0,0,66).multiplyScalar(scale())),el.clone().add(V(-28,0,-31).multiplyScalar(scale()))]
 let paths=[],curves=[]
 for(let k=0;k<4;k++){
  let curve=new T.CatmullRomCurve3([A[2*k].p,via[k],A[2*k+1].p])
  // Route the belly away from an earlier bundle before reducing contact radii.
  if(k===1)for(let pass=0;pass<6;pass++){
    let push=V(),worst=0
    for(let i=12;i<=22;i++){
     let p=curve.getPointAt(i/34)
     for(let q of paths[0]){
      let penetration=q.r+20*D.muscle/100*scale()-p.distanceTo(q.p)
      if(penetration>worst){worst=penetration;push.copy(p).sub(q.p).normalize()}
     }
    }
    if(!worst)break
    via[k].addScaledVector(push,worst*1.1);curve=new T.CatmullRomCurve3([A[2*k].p,via[k],A[2*k+1].p])
  }
  lengths.push(curve.getLength());curves.push(curve)
  let r=[17,17,16,12][k]*scale()*D.muscle/100*Math.sqrt(Math.min(2.4,[210,278,216,265][k]*scale()/lengths[k]))
  paths.push(Array.from({length:35},(_,i)=>({p:curve.getPointAt(i/34),r:r*(.09+.91*sin(pi*i/34)**.78)})))
 }
 let contacts=fascia(paths)
 $('contact').innerHTML=row('Біцепс · довжина',lengths[1].toFixed(1)+' мм')+row('Радіус у центрі',paths[1][17].r.toFixed(1)+' мм')+row('Корекції контакту',contacts)
 if(!S.muscles)return
 paths.forEach((path,k)=>{
  let g=new T.TubeGeometry(curves[k],34,1,12,false),pos=g.attributes.position
  for(let j=0;j<pos.count;j++){
   let {p,r}=path[Math.floor(j/13)],v=V().fromBufferAttribute(pos,j).sub(p)
   if(k===2)v.z*=.52
   pos.setXYZ(j,...v.multiplyScalar(r).add(p).toArray())
  }
  g.computeVertexNormals();put(muscles,g,mat([0xed7256,0xffb065,0xe34955,0xbc556e][k],{transparent:true,opacity:.88}))
  stroke(muscles,path.map(a=>a.p),0xffccb2,true)
 })
 for(let side of ['L','R'])for(let i=1;i<9;i++){
  let pts=[],idx=[]
  for(let j=0;j<=18;j++){
   for(let h of [0,1])pts.push(...xf(bones['rib'+(i+h)+side],.18+.61*j/18,.5).c.toArray())
   let a=j*2;if(j)idx.push(a-2,a-1,a,a,a-1,a+1)
  }
  let g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(pts,3));g.setIndex(idx);g.computeVertexNormals()
  put(muscles,g,mat(0xb85351,{transparent:true,opacity:.68}))
 }
}
const balls=[['⚽','Футбол',110,.43,0xf6f5ea],['🏀','Баскетбол',120,.62,0xf08030],['🎾','Теніс',33,.058,0xdafb44]]
let layer=2,type=0,speed=9,density=1,walk=false,slow=false,paused=false,clock=0,last=0,raf=0,hit=null,target=null,rest=null,N=null,peak=0
const projectile=group(),marker=put(scene,new T.RingGeometry(13,17,48),flat(0x73fff0,{side:T.DoubleSide,depthTest:false,transparent:true}))
marker.renderOrder=18
function ballDesign(i){
 type=i;clear(projectile)
 let [,,R,,color]=balls[i]
 ball(projectile,V(),R,mat(color))
 for(let a=0;a<3;a++){
  let line=[]
  for(let j=0;j<=120;j++){
   let t=j*pi/60,p=V(cos(t),sin(t),i===2?.52*cos(2*t):0).normalize().multiplyScalar(R*1.004)
   p.applyAxisAngle([V(1,0,0),V(0,1,0),V(1,0,0)][a],a?pi/2:0);line.push(p)
  }
  if(i===2&&a)break
  put(projectile,new T.TubeGeometry(new T.CatmullRomCurve3(line),100,R*.015,5,false),mat(i===2?0xffffff:0x14202c))
 }
 if(!i)for(let p of new T.IcosahedronGeometry(1).attributes.position.array.reduce((a,v,i)=>{if(i%3===0)a.push([]);a.at(-1).push(v);return a},[])){
  let q=put(projectile,new T.CircleGeometry(R*.27,5),mat(0x12202d));q.position.copy(P(p).multiplyScalar(R*1.007));q.lookAt(P(p).multiplyScalar(300))
 }
 Array.from($('balls').children).forEach((el,k)=>el.classList.toggle('on',i===k));projectile.visible=false
}
// Soft tissue over the moving body, and a push that shakes it.
let shake=null,shift=null,wobble=null;const tissue=new Tissue(graph)
function ensureTissue(){
 const r=ensureRig();if(tissue.of===r)return tissue
 const n=graph.length,pad=new Float32Array(n),firm=new Float32Array(n),fat=new Float32Array(n)
 for(let i=0;i<n;i++){const b=pads.breast[i],g=.45*pads.glute[i];pad[i]=b+g;firm[i]=b+g>.01?(b*D.b_firm+g*D.g_firm)/(b+g)/100:1;fat[i]=runner.fat[i]}
 tissue.set({fat,meat:runner.muscle,pad,firm,hold:pads.hold,rest,normals:N,genes:D,tight:D.tight/50,density:density});tissue.of=r;return tissue
}
/** The body is jerked aside, up or forward and stands still again: the bones stay in place, the tissue feels it. */
function nudge(way){clearShot();ensureTissue();if(!walk)tissue.reset();shake={way,time:clock};shift=[0,0,0];paused=false;$('pause').classList.remove('on');run()}
let mode='idle',phase=0,tempo=1,tension=0,runner=null,angleIndex=0,anchor5=null,route5=null,samples=[]
let pads=null
const seat=group()
seat.visible=false
function ensureRig(){
 if(runner)return runner
 const rig=makeRig(joint,scale(),marks)
 runner=prepare(rig,data.v,rest,N,graph,depths,field,deepWeight,muscleSize(field))
 runner.sensors=[330,720].map(y=>{
  let best=Infinity,index=0
  for(let i=0;i<graph.length;i++){
   const d=Math.hypot(data.v[i*3]-150,data.v[i*3+1]-y,data.v[i*3+2]-18)
   if(d<best){index=i;best=d}
  }
  return index
 })
 return runner
}
function cadence(){
 $('sub').textContent=rate(mode)?Math.round(tempo*modes[mode][1])+(rate(mode)===modes[mode][1]/120?' КРОКІВ/ХВ':' ЦИКЛІВ/ХВ'):'СТАТИЧНА ПОЗА'
}
function angleView(a){
 camera.position.copy(ctl.target).add(V(sin(a),.065,cos(a)).normalize().multiplyScalar(2600));ctl.update();render()
}
function exercise(m){
 mode=m;walk=m!=='idle';runner=null;paused=false;phase=peak=0;hit=null;projectile.visible=false;samples=[]
 $('pause').classList.remove('on');$('exercise').value=m;$('title').textContent=modes[m][0];cadence()
 let rig=ensureRig().rig
 seat.visible=['sit','chair'].includes(m)
 if(seat.visible){
  clear(seat);seat.scale.setScalar(rig.k)
  const l=rig.leg/rig.k,h=rig.center.y/rig.k-402*l-100,z=rig.center.z/rig.k-385*l+20
  function box(x,y,z,w,h,d){put(seat,new T.BoxGeometry(w,h,d),mat(0x385675)).position.set(x,y,z)}
  box(0,h,z,515,32,368)
  for(const x of [-222,222])for(const a of [-148,148])box(x,h/2,z+a,24,h,24)
 }
 span=(['jump','arms'].includes(m)?2600:2130)*rig.k;resize();run()
}
function plot5(st){
 const r=ensureRig(),i=source??r.sensors[0],j=probe??r.sensors[1]
 const a=core.x[3*i+layer],b=core.x[3*j+layer],leg=r.which[i]
 samples.push([clock,a,b]);while(samples[0][0]<clock-3)samples.shift()
 const ctx=$('chart').getContext('2d'),limit=Math.max(2,...samples.map(s=>Math.max(Math.abs(s[1]),Math.abs(s[2]))))
 ctx.clearRect(0,0,600,132)
 ctx.fillStyle='#284253';ctx.fillRect(0,65,600,2)
 for(let k=1;k<=2;k++){
  ctx.beginPath();ctx.strokeStyle=k===1?'#70edda':'#ffce78';ctx.lineWidth=3
  for(const s of samples)ctx.lineTo(600-(clock-s[0])*200,66-s[k]*59/limit)
  ctx.stroke()
 }
 $('signal').textContent='Контакти '+(st?.count??0)+' · '+(leg?'П':'Л')+' нога · напруга '+Math.round(100*(st?.active[leg]??tension))+'% · ±'+limit.toFixed(1)+' мм'
 $('legend').innerHTML='<span style="color:#70edda">● '+(source===null?'Л. гомілка':'Ціль')+' '+a.toFixed(2)+' мм</span>　<span style="color:#ffce78">● '+(probe===null?'Л. стегно':'Датчик 2')+' '+b.toFixed(2)+' мм</span>'
}

function clearShot(){
 samples=[];anchor5=null;route5=null
 steps=0;$('solver').textContent='Фасція · очікування навантаження'
 if(baseColors&&solid){skinGeometry.attributes.color.array.set(baseColors);skinGeometry.attributes.color.needsUpdate=true}
 source=probe=null;picking=false;clear(track);$('route').textContent='';$('probe').disabled=true;$('probe').textContent='Виміряти шлях до другої точки'
 hit=target=null;peak=0;marker.visible=projectile.visible=false;$('throw').disabled=true;$('hud').textContent='';$('report').textContent=''
 $('aim').textContent='Торкніться тіла для вибору цілі. Перетягніть для огляду.'
 if(rest&&!walk&&layer===2){skinGeometry.attributes.position.array.set(rest);skinGeometry.attributes.position.needsUpdate=true;skinGeometry.computeVertexNormals()}
}
function aim(point,ids){
 const w=new T.Triangle(...ids.map(i=>V().fromBufferAttribute(skinGeometry.attributes.position,i))).getBarycoord(point,V())||V(1,0,0)
 clearShot();target=point.clone();source=ids[w.toArray().indexOf(Math.max(...w.toArray()))];anchor5={ids,w};ensureRig()
 const metric=v=>{
  let p=V()
  ids.forEach((i,j)=>p.addScaledVector(V().fromArray(v,i*3),w.getComponent(j)))
  return travel(graph,v,ids.map(i=>[i,V().fromArray(v,i*3).distanceTo(p)]))
 }
 basis=[metric(inner),metric(rest)];for(const b of basis)b.path=transmission(b,runner.bulk)
 $('probe').disabled=false
 marker.position.copy(point);marker.visible=true;marker.quaternion.copy(camera.quaternion);run()
 $('aim').textContent='Оцінка в цілі · жир '+runner.fat[source].toFixed(1)+' мм · м’яз '+runner.muscle[source].toFixed(1)+' мм';$('throw').disabled=false
 render()
}
function run(){if(!raf&&!paused&&solid){last=performance.now();raf=requestAnimationFrame(step)}}
function step(now){
 raf=0;if(!solid||paused||!rest)return
 if(now-last<1000/levels[frameLOD].hz-1){raf=requestAnimationFrame(step);return}
 let dt=Math.min(.12,(now-last)/1000)*(slow?.25:1);last=now;clock+=dt
 const prev=phase
 if(walk)phase+=dt*tempo*rate(mode)
 const state=walk?ensureRig().animate(mode,prev,phase,dt,tempo,tension,clock):null
 const base=walk?runner.out:rest,dirs=walk?runner.nor:N,active=state?.active??[tension,tension]
 if(anchor5){target.set(0,0,0);anchor5.ids.forEach((j,h)=>target.addScaledVector(V().fromArray(base,j*3),anchor5.w.getComponent(h)));if(hit&&clock-dt<hit.time)hit.p.copy(target)}
 const inertia=$('inertia').checked
 let pos=skinGeometry.attributes.position,t=hit?clock-hit.time:-1,disp=[0,0,0]
 if(hit){
  projectile.visible=t<.44
  let R=balls[type][2],h=t<0?-t*hit.speed*1000:Math.max(0,t*hit.speed*420-490*t*t)
  projectile.position.copy(hit.p).addScaledVector(hit.dir,R+h).addScaledVector(hit.side,(t<0?-.44:.32)*h)
  projectile.rotation.y+=dt*4
  if(t>5){hit=null;projectile.visible=false;t=-1}
 }
 wobble=null
 if(inertia&&(walk||shake||hit||tissue.moving>1.5)){
  ensureTissue();const age=shake?clock-shake.time:9,a=shake&&age<.25?26000*sin(2*Math.PI*age/.25):0
  if(shake&&age>.3&&(walk||tissue.moving<=1.5||age>4))shake=null
  if(hit&&t>=0&&!hit.felt){hit.felt=true;const far=basis[1].dist,d=hit.side.clone().multiplyScalar(-1).addScaledVector(hit.dir,-.35).normalize().multiplyScalar(9*hit.force)
   tissue.kick(j=>Math.exp(-((far[j]/(70*scale()))**2)),d.x,d.y,d.z)}
  tissue.step(base,dirs,dt,j=>active[runner.which[j]],a?shake.way.map(k=>k*a):null);wobble=tissue.offset
  if(shift){
   // Fat of the body, breasts, buttocks: each has its own largest way.
   for(let i=0;i<rest.length;i+=3){const j=i/3,k=pads.breast[j]>8?1:pads.glute[j]>8?2:0,d=Math.hypot(wobble[i],wobble[i+1],wobble[i+2]);if(d>shift[k])shift[k]=d}
   $('pushSay').textContent='Найбільший зсув: тіло '+shift[0].toFixed(0)+' мм'+(shift[1]?' · груди '+shift[1].toFixed(0)+' мм':'')+' · сідниці '+shift[2].toFixed(0)+' мм'
  }
 }
 const waves=hit&&t>=0?basis.map(({dist,path},i)=>response(dist,t,i?630:780,frameLOD,D.fat/100,D.muscle/100,density,hit.force,!i,{path,active,bulk:runner.bulk,which:runner.which,gain:runner.tissue[source]})):null
 const land=$('land').checked
 let max=0
 let colors=skinGeometry.attributes.color
 if(baseColors)colors.array.set(baseColors)
 for(let i=0;i<rest.length;i+=3){
  let x=rest[i],y=rest[i+1],z=rest[i+2],a=0,w=0
  let j=i/3
  if(waves){
   if(highlight){
    const delay=t-basis[layer===0?0:1].dist[j]/(layer===0?780:630)
    if(delay>=0&&delay<.105){
     let glow=1-delay/.105
     colors.setXYZ(j,1,.32+glow*.52,.06)
    }
   }
   a=waves[0].at(j)*(.67+.33*field.shade[j])/(1+.24*deepWeight[j])
  }
  if(walk){
   const q=active[runner.which[j]]
   if(land)for(const e of state.events){
    const foot=runner.feet[e.leg],d=foot.dist[j],age=clock-e.time
    if(d>age*1100)continue
    w+=foot.gain[j]*ripple(d,age,e.force,runner.bulk[j],q)
    if(highlight&&age-d/1100<.08)colors.setXYZ(j,1,.62,.09)
   }
   w/=Math.sqrt(density)
  }
  const outer=waves?waves[1].at(j):0
  core.x[i]=a+.44*w;core.x[i+1]=.44*a+.56*outer+.85*w;core.x[i+2]=.2*a+.8*outer+w
 }
 if(wobble){for(let i=0;i<rest.length;i+=3){const o=wobble,n=o[i]*dirs[i]+o[i+1]*dirs[i+1]+o[i+2]*dirs[i+2];core.x[i]+=.3*n;core.x[i+1]+=.8*n;core.x[i+2]+=n}}
 if(waves||walk||wobble){
  const m=core.solve(frameLOD)
  $('solver').innerHTML='<strong>'+m.engine+' · '+m.passes+' ітер.</strong>'+row('Макс. похибка об’єму · шар від 2 мм',m.after===null?'немає ділянок':(m.before*100).toFixed(1)+' → '+(m.after*100).toFixed(1)+'%')+row('Мін. проміжок',m.gap.toFixed(2)+' мм')+row('Контактні корекції',m.contacts)
 }
 for(let i=0;i<rest.length;i+=3){
  const x=rest[i],y=rest[i+1],z=rest[i+2],j=i/3,w=0
  let a=core.x[i+layer]
  if(Math.abs(a)>Math.abs(disp[layer]))disp=[core.x[i],core.x[i+1],core.x[i+2]]
  max=Math.max(max,Math.abs(a+w))
  a-=layer===2?0:layer===1?1.15*scale():depths[j]
  // Along the skin the layers slide over each other: the deeper, the less.
  const o=wobble,n=o?o[i]*dirs[i]+o[i+1]*dirs[i+1]+o[i+2]*dirs[i+2]:0,part=layer===2?1:layer===1?.9:.3
  for(let h=0;h<3;h++)pos.array[i+h]=base[i+h]+a*dirs[i+h]+(o?part*(o[i+h]-n*dirs[i+h]):0)
 }
 colors.needsUpdate=true;steps=waves?waves[0].count()+waves[1].count():0;peak=Math.max(peak,max)
 pos.needsUpdate=true;skinGeometry.computeVertexNormals();skinGeometry.computeBoundingSphere()
 if(anchor5){marker.position.set(0,0,0);anchor5.ids.forEach((j,h)=>marker.position.addScaledVector(V().fromBufferAttribute(pos,j),anchor5.w.getComponent(h)))}
 if(route5){let {seq,line,tip}=route5;tip.position.fromBufferAttribute(pos,probe)
 if(line){let v=line.geometry.attributes.position;seq.forEach((j,h)=>v.setXYZ(h,pos.getX(j),pos.getY(j),pos.getZ(j)));v.needsUpdate=true;line.frustumCulled=false}}
 if(!$('lab').hidden)plot5(state)
 $('hud').textContent='Δ '+max.toFixed(1)+' мм　 пік '+peak.toFixed(1)+' мм'
 $('report').innerHTML=['М’яз','Жир','Шкіра'].map((v,i)=>row(v+' · у хвилі',disp[i].toFixed(1)+' мм')).join('')
 moveBones();render();if(hit||shake||(wobble&&tissue.moving>1.5)||(walk&&mode!=="chair"))raf=requestAnimationFrame(step)
}
function seeBones(on){xray=on;$('xray').checked=$('xrayDNA').checked=on;for(const b of boneList)b.obj.material=tint(b);look();moveBones();render()}
function initLab(){
 for(let [i,g] of deep.entries())$('deepPick').add(new Option(g.zone+' · '+g.name,i))
 $('deepView').onclick=()=>openDeep(-1)
 $('deepPick').onchange=()=>openDeep(+$('deepPick').value)

 for(let [i,g] of groups.entries())$('groups').add(new Option(g.zone+' · '+g.name,i))
 $('groups').onchange=()=>{let k=+$('groups').value;if(focus!=='map'||!solid)view('map');selectField(k)}
 $('showBody').onclick=()=>view('map')
 for(const id of ['xray','xrayDNA'])$(id).onchange=()=>seeBones($(id).checked)
 $('credit').textContent=credit
 for(let [id,m] of [['plus',1.45],['minus',1/1.45]])$(id).onclick=()=>{camera.zoom=Math.max(.22,Math.min(9,camera.zoom*m));camera.updateProjectionMatrix();render()}
 $('probe').onclick=()=>{picking=!picking;$('probe').textContent=picking?'Торкніться другої точки на тілі':'Виміряти шлях до другої точки'}

 $('front').onchange=()=>{highlight=$('front').checked;run()}
 $('shell').onchange=()=>{layer=+$('shell').value;paint();if(!walk)drawLayer();else if(paused){const p=skinGeometry.attributes.position;for(let i=0;i<rest.length;i++)p.array[i]=runner.out[i]+runner.nor[i]*(core.x[3*Math.floor(i/3)+layer]-(layer===0?depths[Math.floor(i/3)]:layer===1?1.15*scale():0));p.needsUpdate=true;skinGeometry.computeVertexNormals();render()};samples=[];if(probe!==null)trace();run()}

 for(let [i,b] of balls.entries())button('balls',b[0]+ ' '+b[1],()=>{hit=null;ballDesign(i);run();render()})
 ballDesign(0);clearShot()
 slider('impact','speed','Швидкість',2,22,v=>{speed=v;$('speedout').value=v+' м/с'},true)
 slider('impact','rho','Щільність жирового шару',60,150,v=>{density=v/100;$('rhoout').value=v+'%'},true)
 for(let [id,v] of [['speed',9],['rho',100]]){$(id).value=v;$(id).oninput()}
 $('throw').onclick=()=>{
  if(!target)return
  paused=false;$('pause').classList.remove('on');peak=0
  hit={p:target.clone(),speed,time:clock+1.6/speed,side:V(1,.55,0).applyQuaternion(camera.quaternion),dir:camera.position.clone().sub(ctl.target).normalize(),force:Math.min(65,5*speed*Math.sqrt(balls[type][3]))}
  run()
 }
 for(let [key,[title]] of Object.entries(modes))$('exercise').add(new Option(title,key))
 $('exercise').onchange=()=>exercise($('exercise').value)
 $('walk').onclick=()=>angleView([0,1.57,.86][angleIndex++%3])
 slider('motionControls','tempo','Темп',45,160,v=>{tempo=v/100;$('tempoout').value=v+'%';cadence()},true)
 slider('motionControls','tense','Додаткова напруга м’язів',0,100,v=>{tension=v/100;if(!$('lab').hidden)run();$('tenseout').value=v+'%'},true)
 for(const [id,v] of [['tempo',100],['tense',0]]){$(id).value=v;$(id).oninput()}
 $('slow').onclick=()=>{slow=!slow;$('slow').classList.toggle('on',slow)}
 $('pause').onclick=()=>{paused=!paused;$('pause').classList.toggle('on',paused);run()}
 $('clear').onclick=()=>{clearShot();exercise('idle')}
}
const track=group(),bundled=group(),internal=group()
let baseColors=null,highlight=true
const sampled=groups.map((g,k)=>{
 const pair=[]
 for(let side of [-1,1]){
  const sections=Array.from({length:11},()=>[])
  let p=P(g.a),axis=P(g.b).sub(p)
  for(let [i,q] of field.per[k]){
   let v=V().fromArray(data.v,3*i)
   if(side*v.x<0)continue
   v.x=Math.abs(v.x)
   let t=v.sub(p).dot(axis)/axis.lengthSq()
   sections[Math.max(0,Math.min(10,Math.round(t*10)))].push([i,q*q])
  }
  pair.push(sections)
 }
 return pair
})

initDNA()
function showLOD(){
 const ratio=D.height*10*camera.zoom/(camera.top-camera.bottom)
 frameLOD=lod(ratio)
 $('lod').innerHTML='LOD '+frameLOD+' · '+['детально','огляд','далеко'][frameLOD]+(solid&&!$('lab').hidden?'<br>до '+levels[frameLOD].hz+' Гц'+(steps?' · '+steps+' обч.':''):'')
}
function drawLayer(){
 if(!solid||!rest)return
 let p=skinGeometry.attributes.position
 for(let i=0;i<rest.length;i++)p.array[i]=rest[i]-N[i]*(layer===0?depths[Math.floor(i/3)]:layer===1?1.15*scale():0)
 p.needsUpdate=true;skinGeometry.computeVertexNormals();skinGeometry.computeBoundingSphere();render()
}
function paint(){
 suit.vertexColors=true;suit.color.set(0xffffff);suit.needsUpdate=true
 if(layer!==0){
  let g=skinGeometry.attributes.color,c=new T.Color(layer===2?0x56b6ba:0xe4ba65)
  for(let i=0;i<g.count;i++)g.setXYZ(i,c.r,c.g,c.b)
  baseColors=g.array.slice();g.needsUpdate=true;return
 }
 let g=skinGeometry.attributes.color,c=new T.Color(),hi=new Float32Array(graph.length)
 if(selectedField>=0)for(let [i,q] of field.per[selectedField])hi[i]=q
 for(let i=0;i<graph.length;i++){
  const k=field.owner[i],t=Math.min(1,field.shade[i]),active=selectedField>=0
  let boundary=0
  for(let j of graph[i])if(field.owner[j]!==k)boundary++
  c.setHSL(.99+.018*(k%5),.56+.16*t,.23+.24*t+.038*field.strand[i]+.038*(k%5))
  if(boundary)c.lerp(new T.Color(0xffcd9c),Math.min(.62,.14*boundary))
  if(t<.11)c.lerp(new T.Color(0xdac6ac),Math.min(1,(.11-t)*7))
  if(active)c.multiplyScalar(.31).lerp(new T.Color(0xffc15c),Math.min(1,hi[i]*3.8))
  g.setXYZ(i,c.r,c.g,c.b)
 }
 baseColors=g.array.slice();g.needsUpdate=true
}
function selectField(k){
 selectedField=k;$('groups').value=k
 $('mapText').textContent=k<0?'':groups[k].name
 $('anatomyKey').textContent=k<0?'Оберіть поле зі списку або торкніться поверхні.':groups[k].zone+' · '+groups[k].name+' · '+field.per[k].length+' вершин у зоні впливу'
 paint();render()
}
function trace(){
 route5=null;samples=[];clear(track);$('probe').textContent='Змінити другу точку'
 const b=basis[layer===0?0:1],d=b.dist[probe],coords=skinGeometry.attributes.position.array
 if(!Number.isFinite(d)){$('route').textContent='Немає зв’язного шляху';return}
 let seq=pathTo(b.prev,probe),points=seq.map(i=>V().fromArray(coords,3*i))
 const line=points.length>1?stroke(track,points,0xffca62,true):null
 let tip=ball(track,points.at(-1),12,flat(0xffca62,{depthTest:false,transparent:true}));tip.renderOrder=12;route5={seq,line,tip}
 $('route').innerHTML='Шкіра · '+Math.round(basis[1].dist[probe])+' мм · '+(basis[1].dist[probe]/630).toFixed(2)+' с<br>М’язи · '+Math.round(basis[0].dist[probe])+' мм · '+(basis[0].dist[probe]/780).toFixed(2)+' с<br>Навпростець · '+Math.round(target.distanceTo(V().fromArray(coords,probe*3)))+' мм<br>Амплітуда після втрат уздовж шляху · '+(100*b.path[probe]).toFixed(1)+'%'
 render()
}
function drawBundles(){
 // Only built for explicit anatomical inspection. Weighted material samples follow the posed carrier.
 let points=new Float32Array(bind.length),q=V(),p=V()
 for(let i=0;i<weights.length;i++){
  p.setScalar(0)
  for(let a of weights[i])p.addScaledVector(q.fromArray(bind,3*i).addScaledVector(V().fromArray(normals,3*i),-depths[i]).applyMatrix4(a.b.obj.matrix),a.w)
  p.toArray(points,i*3)
 }
 for(let [k,g] of groups.entries())for(let [side,sections] of sampled[k].entries()){
  if(side===1&&['Біцепс плеча','Дельта · бічна','Трицепс · довга головка','Великий грудний · середина'].includes(g.name))continue
  let axis=[]
  for(let s of sections){
   if(!s.length)continue
   let c=V(),sum=0
   for(let [i,w] of s){c.addScaledVector(q.fromArray(points,3*i),w);sum+=w}
   c.divideScalar(sum)
   if(!axis.length||axis.at(-1).distanceTo(c)>1)axis.push(c)
  }
  if(axis.length<2)continue
  let curve=new T.CatmullRomCurve3(axis),n=18,radius=Math.min(curve.getLength()*.25,g.w*.64)*scale()*(D.muscle/100)**.55
  let geom=new T.TubeGeometry(curve,n,radius,10,false),pos=geom.attributes.position
  for(let j=0;j<=n;j++){
   let c=curve.getPointAt(j/n),t=.045+.955*sin(pi*j/n)**.67
   for(let h=0;h<=10;h++){
    let i=j*11+h;q.fromBufferAttribute(pos,i).lerp(c,1-t);pos.setXYZ(i,q.x,q.y,q.z)
   }
  }
  geom.computeVertexNormals()
  let o=put(bundled,geom,mat([0xbf4645,0xd86044,0xb5353d,0xe07c5f][k%4]));o.userData.field=k
 }
}
function openDeep(id){
 if(!deepMode)view('all')
 deepMode=true;deepID=id;S.pins=S.axis=S.cut=S.muscles=S.skin=S.heat=false
 $('deepPick').value=id;$('deepView').classList.add('on')
 $('title').textContent='Глибокі м’язи';$('sub').textContent=deep.length+' ПАР · ASG'
 update()
}
// Cache influence in rest space only when the DNA profile changes.
function buildInternalInfluence(){
 deepWeight.fill(0)
 for(let r of paths(bones,xf,V,scale(),D.muscle/100,false)){
  for(let [a,b] of [[r.a.p,r.via],[r.via,r.b.p]]){
   const u=b.clone().sub(a),L=Math.max(.001,u.lengthSq()),R=r.r*2.7+12
   for(let i=0;i<bind.length;i+=3){
    let x=bind[i]-a.x,y=bind[i+1]-a.y,z=bind[i+2]-a.z
    if(Math.abs(y)>Math.abs(u.y)+R||Math.abs(x)>Math.abs(u.x)+R)continue
    let t=Math.max(0,Math.min(1,(x*u.x+y*u.y+z*u.z)/L))
    let q=((x-t*u.x)**2+(y-t*u.y)**2+(z-t*u.z)**2)/(R*R)
    if(q<1)deepWeight[i/3]=Math.max(deepWeight[i/3],(1-q)**2)
   }
  }
 }
}
function drawInternal(){
 const list=paths(bones,xf,V,scale(),D.muscle/100,true)
 const n=frameLOD===0?24:frameLOD===1?14:8
 const sections=list.map(r=>{
  r.curve=new T.CatmullRomCurve3([r.a.p,r.via,r.b.p])
  return Array.from({length:n+1},(_,i)=>({p:r.curve.getPointAt(i/n),r:r.r*(.1+.9*sin(Math.PI*i/n)**.7)}))
 })
 const contacts=fascia(sections)
 for(let [index,r] of list.entries()){
  if(deepID!==-1&&r.index!==deepID)continue
  let g=new T.TubeGeometry(r.curve,n,1,10,false),pos=g.attributes.position
  for(let j=0;j<pos.count;j++){
   let k=Math.floor(j/11),{p,r:radius}=sections[index][k],v=V().fromBufferAttribute(pos,j).sub(p)
   let flat=g.binormals[k]
   v.addScaledVector(flat,(r.g.flat-1)*v.dot(flat))
   pos.setXYZ(j,...v.multiplyScalar(radius).add(p).toArray())
  }
  g.computeVertexNormals()
  let m=put(internal,g,mat(deepID===-1?[0xd15650,0xca7262,0xdf946a,0xb84354][r.index%4]:0xff8856))
  m.userData.id=r.index
  if(deepID!==-1){
   for(let p of [r.a.p,r.b.p])ball(internal,p,5,flat(0x66ffe2,{transparent:true,depthTest:false})).userData.id=r.index
   stroke(internal,r.curve.getPoints(n),0xffcf96,true).userData.id=r.index
  }
 }
 let a=list[deepID*2]
 $('mapText').textContent=a?a.g.name:''
 $('deepData').innerHTML=a?row('Початок · Л',a.a.name)+row('Кінець · Л',a.b.name)+row('Довжина · Л',a.length.toFixed(1)+' мм')+row('Діаметр до контакту', (a.r*2).toFixed(1)+' мм')+row('Після контакту', (sections[deepID*2][n/2].r*2).toFixed(1)+' мм'):'<p>Виберіть пучок на скелеті або зі списку. Покажемо парні кріплення.</p>'
 $('deepData').innerHTML+=row('Корекції контакту',contacts)
}
