import {learn,carry} from './poise.js'
import {modes,rate,makeRig,pose,stand,prepare,ripple,transmission} from './motion.js'
import {anatomy} from './anatomy.js'
import {meat} from './meat.js'
import {solver} from './solver.js'
import {grain,living as surfaced,nearFirst} from './bone-surface.js'
import {skeleton as scanned,normals as shade,drive,credit} from './bones.js'
import {landmarks} from './flex.js'
import * as genes from './shape.js'
import * as T from 'three'
import {OrbitControls} from 'three/addons/controls/OrbitControls.js'
import {topology,travel,pathTo,lod,levels,response} from './surface.js'
import {atlas,muscleGroups} from './atlas.js'
import {Tissue,padFirm,fatFirm} from './tissue.js'
import {fatColour} from './shell.js'
import {away} from './stance.js'
import {people} from './people.js'
import {faceMap,faceGenes,faces} from './face.js'
import {types,formGenes,bustVolume} from './form.js'
import {busts} from './busts.js'
import data from './ada.json'
import {D,defaults,ranges,load,model,warp,scale,reshape,muscleSize} from './dna.js'
import {chain,chapters,read,write,encode,decode,apply,mutate,isDefault} from './code.js'
import {helix,colour} from './helix.js'
import {recover,GRIP,suitEdge,plainEdge,suitTrunk,suitCut,dress,hide,pressed,plainly,mannequin} from './wear.js'
import {outfit,weave,FABRICS} from './cloth.js'
import {Lens} from './lens.js'
import {workshop} from './workshop.js'
const $=s=>document.getElementById(s),host=$('view'),V=(...v)=>new T.Vector3(...v),P=a=>V(...a),pi=Math.PI,rad=pi/180,{sin,cos}=Math
import {renderer} from './cpu.js'
const r=renderer(),sortBones=nearFirst(r)
r.setPixelRatio(Math.min(2,devicePixelRatio));host.prepend(r.domElement)
const scene=new T.Scene(),camera=new Lens(),ctl=new OrbitControls(camera,r.domElement)
ctl.minZoom=.22;ctl.maxZoom=9;ctl.screenSpacePanning=true
const mat=(color,opt={})=>new T.MeshStandardMaterial({color,roughness:.48,metalness:.1,side:T.DoubleSide,...opt}),base=surfaced(mat(0xe4ddca,{metalness:0})),hot=mat(0xffaf47,{emissive:0x642608}),gristle=mat(0xa9c4c6,{roughness:.7}),enamel=mat(0xfbfaf4,{roughness:.25}),flat=(color,opt={})=>new T.MeshBasicMaterial({color,...opt})
const lights=new T.Group(),lamps=[];scene.add(lights)
{const a=new T.HemisphereLight(0xfff8ee,0x697a96,1.35);scene.add(a);lamps.push([a,1.35])}
for(let [x,y,z,c,p] of [[-1,2,2,0xffeee0,2.1],[2,1,-2,0x72dbff,3],[-1,-1,1,0x9dacff,.55]]){let a=new T.DirectionalLight(c,p);a.position.set(x,y,z);lights.add(a,a.target);lamps.push([a,p])}
const group=()=>{let g=new T.Group();scene.add(g);return g},skeleton=group()
let focus='all',body,skinGeometry,near,bind,boneList=[],bones={}
const graph=topology(data.tri,data.v.length/3),field=atlas(data.v,graph),depths=new Float32Array(graph.length)
const thick=new Float32Array(graph.length),glow=new Float32Array(graph.length)
const core=solver(data.tri,graph.length)
let inner=null,basis=null,source=null,probe=null,picking=false,frameLOD=0,steps=0
try{genes.restore(JSON.parse(localStorage.asgBones01),new Set(scanned({sex:'ada',warp:p=>p,scale:1,thick:1}).map(genes.gene)))}catch{}
let J=model().J,solid=false,normals
function put(o,g,m){const obj=new T.Mesh(g,m);o.add(obj);return obj}
function ball(o,p,sz,m){let a=put(o,new T.SphereGeometry(1,16,12),m);a.position.copy(p);a.scale.copy(typeof sz==='number'?V(sz,sz,sz):P(sz));return a}
function stroke(o,a,color,thru=false){let g=new T.BufferGeometry().setFromPoints(a),l=new T.Line(g,new T.LineBasicMaterial({color,depthTest:!thru,transparent:thru,depthWrite:false}));l.renderOrder=thru?9:0;o.add(l);return l}
function clear(o){for(let c of o.children){c.geometry.dispose();if(![base,hot,gristle,enamel].includes(c.material))c.material.dispose()}o.clear()}
const axis=path=>new T.CatmullRomCurve3(path.map(P))
const chosen=b=>solid&&!$('dna').hidden&&(gene?genes.gene(b.scan)===gene:genes.groupOf(b.scan)===family)
let family='chest',gene=''
const tint=b=>chosen(b)?hot:b.scan.kind==='bone'?base:b.scan.kind==='tooth'?enamel:gristle
function bone(scan){
 const g=new T.BufferGeometry()
 g.setAttribute('position',new T.BufferAttribute(scan.pos,3));g.setAttribute('normal',new T.BufferAttribute(scan.nor,3));g.setIndex(new T.BufferAttribute(scan.tri,1));grain(g,scan.id,scan.kind==='bone'?'bone':scan.kind==='tooth'?'tooth':'soft')
 const B={id:scan.id,name:scan.name,scan}
 B.obj=put(skeleton,g,tint(B));B.obj.userData.id=B.id;B.obj.matrixAutoUpdate=false
 bones[B.id]=B;boneList.push(B)
}
// Bone genes act on the finished body: bones first, then joints, attachments and skin follow them.
let form=null,list=[],marks,joint=name=>form?form.joint(name):warp(J[name])
const shaped=(id,p)=>form?form.move(id,p):p
function build(){
 const face=faceMap(D);list=scanned({sex:D.sex,warp:face?p=>warp(face(p,false)):p=>warp(p),scale:scale(),thick:D.thick/100});form=null
 if(!genes.plain()){form=genes.shape(list,name=>warp(J[name]));for(const b of list)b.nor=shade(b.pos,b.tri)}
 marks=landmarks(list)
 for(const b of list)bone(b)
}
build()
const row=(l,v)=>'<div class="row"><span>'+l+'</span><b>'+v+'</b></div>'
// The scanned bone nearest to every point of the skin, on the usual body.
function initSkin(){
 let G=skinGeometry=new T.BufferGeometry();bind=new Float32Array(data.v)
 G.setAttribute('position',new T.BufferAttribute(bind.slice(),3));G.setIndex(data.tri)
 G.setAttribute('color',new T.BufferAttribute(new Float32Array(bind.length),3))
 const rest=scanned({sex:'ada',warp:p=>p,scale:1,thick:1}).map(b=>{const line=axis(b.path);return {id:b.id,points:line.getSpacedPoints(Math.max(9,Math.ceil(line.getLength()/9)))}})
 near=Array.from({length:graph.length},(_,i)=>{
  const [x,y,z]=[bind[3*i],bind[3*i+1],bind[3*i+2]];let best=Infinity,id
  for(const b of rest)for(const p of b.points){const q=(x-p.x)**2+(y-p.y)**2+(z-p.z)**2;if(q<best){best=q;id=b.id}}
  return id
 })
 body=put(scene,G,suit);body.frustumCulled=false
}
const suit=mat(0x56b6ba),ghost=mat(0xffffff,{transparent:true,opacity:.3,depthWrite:false,side:T.FrontSide,vertexColors:true})
initSkin()
let xray=false,suitMode='on'
try{if(['clear','off'].includes(localStorage.asgSuit))suitMode=localStorage.asgSuit}catch{}
const suited=()=>solid&&layer!==0
let cutTo=suitCut(data.v,D.sex!=='male'),dressed=D.sex
const cloth=suitEdge(data.v,data.J,D.sex==='male'),bare=plainEdge(data.v,data.J,cloth,D.sex==='male'),around=suitTrunk(data.v,data.J),clothShown={value:0}
skinGeometry.setAttribute('suit',new T.BufferAttribute(cloth,1));hide(suit,clothShown)
// What is worn is cloth of its own over the body.
let fabric='cotton';try{if(FABRICS[localStorage.asgFabric])fabric=localStorage.asgFabric}catch{}
const wear=outfit(data.tri),stuff={on:weave(mat(0x2b4a70,{roughness:.88,metalness:0})),clear:weave(mat(0xffa04a,{roughness:.6,metalness:0,transparent:true,opacity:.42,depthWrite:false}))}
const film=put(scene,wear.geometry,stuff.on);film.frustumCulled=false;film.renderOrder=4;film.visible=false;let swing=0,torn=''
const fits=()=>{if(torn||!wear.worn)return;const {away,drawn}=wear.fit();$('gap').textContent=`відходить до ${Math.round(away)} мм, розтягнута до ${Math.max(0,Math.round(100*drawn))}%`}
/** The woman wears a suit, the man shorts. */
function tailor(){
 if(dressed===D.sex)return
 dressed=D.sex;cloth.set(suitEdge(data.v,data.J,dressed==='male'));bare.set(plainEdge(data.v,data.J,cloth,dressed==='male'));cutTo=suitCut(data.v,dressed!=='male');skinGeometry.attributes.suit.needsUpdate=true;fine?.cut();inside.tailor()
}
// The skin of the engine has more points where forms are small. Each new one lies between two others, and `rise` apart from their middle.
let fine=null,fitted=null,quick=null
function finer({tri,parents}){
 const n=graph.length,m=n+parents.length/2,g=new T.BufferGeometry(),edge=new Float32Array(m),plain=new Float32Array(m),place=new T.BufferAttribute(new Float32Array(3*m),3)
 g.setAttribute('position',place);g.setAttribute('normal',new T.BufferAttribute(new Float32Array(3*m),3));g.setAttribute('suit',new T.BufferAttribute(edge,1));g.setIndex(new T.BufferAttribute(tri,1))
 {const c=new T.Color(0x56b6ba),dye=new Float32Array(3*m);for(let i=0;i<m;i++)c.toArray(dye,3*i);g.setAttribute('color',new T.BufferAttribute(dye,3))}
 const mesh=put(scene,g,suit),rise=new Float32Array(3*(m-n));mesh.frustumCulled=false;mesh.visible=false;let seen=-1,before=null,freed=0,dyed=false
 const each=f=>{for(let i=n;i<m;i++)f(i,parents[2*(i-n)],parents[2*(i-n)+1])}
 const cut=()=>{edge.set(cloth);plain.set(bare);each((i,a,b)=>{edge[i]=(edge[a]+edge[b])/2;plain[i]=(plain[a]+plain[b])/2});g.attributes.suit.needsUpdate=true};cut()
 return {mesh,cut,
  learn(skin){each((i,a,b)=>{for(let k=0;k<3;k++)rise[3*(i-n)+k]=skin[3*i+k]-(skin[3*a+k]+skin[3*b+k])/2});seen=-1},
  follow(){
   const from=skinGeometry.attributes.position;if(!mesh.visible||seen===from.version)return
   seen=from.version;const p=place.array,k=scale(),still=plain;p.set(from.array)
   // The plain skin of the mannequin takes no small forms.
   each((i,a,b)=>{const free=k*(1-Math.min(1,Math.max(0,still[i]/25)));for(let c=0;c<3;c++)p[3*i+c]=(p[3*a+c]+p[3*b+c])/2+free*rise[3*(i-n)+c]})
   if(before){const t=performance.now()-freed,q=t<GRIP?recover(t/1000):0;if(q&&before.length===p.length)for(let i=0;i<p.length;i++)p[i]+=(before[i]-p[i])*q;else before=null}
   place.needsUpdate=true;g.computeVertexNormals()
  },
  /** Colours of the points of the scan, for all: while a wave lights them, and once more to put it out. */
  dye(from,on){
   if(!on&&!dyed)return
   dyed=on;const c=g.attributes.color;c.array.set(from);each((i,a,b)=>{for(let k=0;k<3;k++)c.array[3*i+k]=(c.array[3*a+k]+c.array[3*b+k])/2});c.needsUpdate=true
  },
  /** The clothes come off: what they held springs back and the print fades. */
  free(){
   if(!mesh.visible)return
   before=place.array.slice();freed=performance.now()
   const go=()=>{if(!before||!mesh.visible)return;seen=-1;render();requestAnimationFrame(go)};requestAnimationFrame(go)
  }}
}
function skin(){
 tailor();look();if(!solid)return
 const g=skinGeometry.attributes;g.position.array.set(bind)
 skinGeometry.computeVertexNormals()
 // The cloth is cut to the body as it grew. Under it the body stays a body: only the flesh that is held in gives way.
 let laid=null;if(suitMode!=='off'){laid=g.position.array.slice();dress(laid,g.normal.array,cloth,around,graph,45,20,cutTo)}
 mannequin(g.position.array,g.normal.array,bare,graph)
 if(laid){skinGeometry.computeVertexNormals();pressed(g.position.array,g.normal.array,bind,laid,cloth,FABRICS[fabric].press);plainly(g.position.array,cutTo,scale())
  try{torn='';wear.plan({skin:g.position.array.slice(),form:laid,inside:cloth,openings:D.sex==='male'?3:5,fabric:FABRICS[fabric]},()=>{fits();render()});fits()}catch(e){torn=e.message;$('gap').textContent='тканина не викроїлась'}}
 g.position.needsUpdate=true
 look()
 for(let i=0;i<thick.length;i++)thick[i]=depths[i]+pads.breast[i]          // all that is soft over the muscle
 core.configure(thick,1.15*scale());skinGeometry.computeVertexNormals();rest=g.position.array.slice();N=g.normal.array.slice();inner=bind.map((x,i)=>x-pads.lift[i]-N[i]*depths[Math.floor(i/3)]);skinGeometry.computeBoundingSphere();suit.roughness=.86-.45*D.tone/100
 for(let i=0;i<off.length;i++){off[i]=0;for(let k=0;k<3;k++)off[i]+=(rest[3*i+k]-bind[3*i+k])*N[3*i+k]}
 built={rest,N};still=null
}
// «Форма» stands as people do. The body is built with its arms away from it; the engine puts it in the stance, and until then the last one is carried on.
let built=null,still=null,rising=0;const poise={}
const standing=()=>solid&&!walk&&layer===2&&!$('dna').hidden&&$('natural').checked
function rise(to){const p=skinGeometry.attributes.position;p.array.set(to);p.needsUpdate=true;rest=to;N=shade(to,data.tri).slice();skinGeometry.computeVertexNormals();skinGeometry.computeBoundingSphere()}
/** Into the stance as soon as the engine has it, and out of it. */
function stance(){
 if(!built)return
 if(!standing()){if(rest!==built.rest){cancelAnimationFrame(rising);rising=0;still=null;rise(built.rest);({rest,N}=built);if(fitted)fine?.learn(fitted.points)}return}
 if(rest===built.rest&&poise[D.sex])rise(carry(poise[D.sex],rest))
 if(still||fitted?.sex!==D.sex||!inside.current()||raf)return
 const f=inside.film({mode:'still'});if(!f)return
 still={places:f.places.slice()};const k=scale(),to=new Float32Array(bind.length);for(let i=0;i<to.length;i++)to[i]=k*(f.skin[i]+fitted.shift[i%3])
 const n=shade(to,data.tri);for(let i=0;i<to.length;i++)to[i]+=off[Math.floor(i/3)]*n[i]
 const was=rest,t0=performance.now();rise(to);poise[D.sex]=learn(built.rest,built.N,rest,N,graph);fine?.learn(f.skin)
 const p=skinGeometry.attributes.position,go=()=>{rising=0;if(rest!==to||raf)return;const q=Math.min(1,(performance.now()-t0)/350);for(let i=0;i<to.length;i++)p.array[i]=was[i]+(to[i]-was[i])*q;p.needsUpdate=true;if(q<1)rising=requestAnimationFrame(go);else skinGeometry.computeVertexNormals();render()}
 look();go()
}
function poseBones(of){
 for(let b of boneList){const m=of(b.scan);if(m)b.obj.matrix.copy(m);else b.obj.matrix.identity();b.obj.matrixWorldNeedsUpdate=true}
}
// Body in motion with the skeleton inside: the same bones, moved by the segment matrices of the exercise.
let real=null,came=0,off=new Float32Array(graph.length)         // the frame of the engine that is shown, when the first came, and what mannequin and clothes change, along the skin
/** Back from a movement: the small forms are those of the resting body again. */
function atRest(){if(real){real=null;fine?.learn(fitted.points)}}
const lit=name=>!!bones[name]&&chosen(bones[name])
/** The skeleton of formulas, where the engine has the body of this DNA; else the quick one of the page. */
const formula=()=>inside.skeleton(seeThrough()&&!!fitted&&inside.current()&&(!walk||!!real),fitted?.shift,walk?real:still,lit)
const seeThrough=()=>solid&&layer!==0&&xray&&!($('lab').hidden&&$('dna').hidden)
function look(){
 film.visible=suited()&&layer===2&&suitMode!=='off'&&wear.worn&&!torn;film.material=stuff[suitMode==='clear'||seeThrough()?'clear':'on'];clothShown.value=film.visible&&film.material===stuff.on?1:0;$('suits').hidden=!suited();$('gap').hidden=suitMode!=='clear'
 for(const b of $('suits').querySelectorAll('button')){const on=b.dataset.suit===suitMode;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on)}
 skeleton.visible=!formula()&&seeThrough();body.visible=solid&&layer!==0;body.material=seeThrough()?ghost:suit
 if(fine){fine.mesh.visible=body.visible&&!seeThrough()&&(!$('dna').hidden||!$('lab').hidden&&layer===2&&(!walk||!!real))&&fitted?.sex===D.sex;if(fine.mesh.visible)body.visible=false}
}
// The cloth goes with the skin, and swings on for a moment when that has come to rest.
function drape(){
 if(!film.visible)return
 wear.follow(skinGeometry.attributes.position.array,walk&&slow?.25:1)
 if(!wear.calm&&!swing&&!(raf&&walk))swing=requestAnimationFrame(()=>{swing=0;render()})
}
let moved=false
function moveBones(){
 const own=formula();skeleton.visible=!own&&seeThrough();if(own||!seeThrough())return
 if(walk&&runner){poseBones(drive(runner.rig,pose(runner.rig,mode,phase,tempo).mats));moved=true}
 else if(rest&&built&&rest!==built.rest){const r=makeRig(joint,scale(),marks);poseBones(drive(r,stand(r,0,null).mats));moved=true}
 else if(moved){poseBones(()=>null);moved=false}
}
function update(){
 for(const b of boneList)b.obj.material=tint(b)
 look()
 const hipWidth=2*Math.abs(joint('l-upper-leg')[0])
 $('meters').innerHTML=(form&&high?row('Зріст з урахуванням кісток',((high-low)/10).toFixed(1)+' см'):'')+row('Між центрами кульшових суглобів',hipWidth.toFixed(0)+' мм')+row('Індекс маси плечової кістки',(D.density*(D.thick/100)**2*scale()**2*axis(bones.hL.scan.path).getLength()/252.4).toFixed(0)+'%')
 $('counts').textContent=graph.length.toLocaleString('uk-UA')+' вершин шкіри'
 skin();if(solid)paint()
 render()
}
function render(){
 stance()
 showLOD();fine?.follow();drape();if(marker.visible)marker.quaternion.copy(camera.quaternion);sortBones(camera,inside.groups);guest.draw(()=>r.render(scene,camera))
 const mark=solid||guest.open?null:inside.mark(),l=$('label');l.hidden=!mark;if(!mark)return
 l.textContent=mark.text;const p=mark.at.project(camera),x=(p.x+1)*host.clientWidth/2,y=(1-p.y)*host.clientHeight/2
 l.hidden=x<0||y<0||x>host.clientWidth||y>host.clientHeight
 l.style.left=Math.max(6,Math.min(host.clientWidth-l.offsetWidth-7,x+23))+'px';l.style.top=Math.max(5,Math.min(host.clientHeight-70,y-16))+'px'
}
const guest=workshop({scene,changed:()=>render(),aim(){camera.position.copy(ctl.target).add(V(0,0,1).multiplyScalar(camera.stand));ctl.update()}});window.asgMod=guest.report;window.asgModStill=guest.still
const inside=anatomy({scene,changed:()=>render(),named:id=>bones[id],skin:clothe,graph,cut:{cloth,bare,around,tri:data.tri,cutTo:()=>cutTo},firm:()=>fatFirm(pads,D),fabric:()=>FABRICS[fabric],told(state,words){$('skinSay').textContent=solid?words:''}})
function resize(){
 let w=host.clientWidth,h=host.clientHeight;r.setSize(w,h,false)
 let aspect=w/h,range=Math.max(span,span*(whole()?.71:1.04)/aspect)/2
 camera.left=-range*aspect;camera.right=range*aspect;camera.top=range;camera.bottom=-range;camera.updateProjectionMatrix();render()
}
let span=2000,navs={}
function button(node,name,fn){let e=document.createElement('button');e.textContent=name;e.onclick=fn;$(node).append(e);return e}
function slider(node,k,name,min,max,fn,defer=false){
 let box=document.createElement('div');box.innerHTML='<div class="row">'+name+'<output id="'+k+'out"></output></div><input aria-label="'+name+'" type="range" min="'+min+'" max="'+max+'" id="'+k+'">';$(node).append(box)
 $(k).oninput=()=>{fn(+$(k).value);if(!defer)update()}
}
const views={
 map:['М’язи','М’язи',[0,847,-73],[0,0,1],2260,'РУШІЙ C++　/　УСІ М’ЯЗИ'],
 dna:['Форма','Поверхня тіла',[0,847,-73],[0,0,1],2000,'DNA　/　ОБОЛОНКА'],
 all:['Скелет','Скелет',[0,847,-73],[0,0,1],2260,'РУШІЙ C++　/　КІСТКИ З ФОРМУЛ'],
 rib:['Груди','Грудна клітка',[0,1268,-60],[.65,.21,1],663,'ГРУДНІ ТА ДИХАЛЬНІ М’ЯЗИ'],
 arm:['Плече','Ліве плече',[198,1318,-61],[.24,.12,1],550,'ПЛЕЧОВИЙ ПОЯС І РУКА'],
 back:['Спина','Спина',[0,1265,-76],[-.26,.1,-1],762,'М’ЯЗИ СПИНИ Й ПЛЕЧОВОГО ПОЯСА']}
const parts={map:{},all:{muscles:false},rib:{groups:['chest','breath']},arm:{groups:['shoulders','arms','forearms','chest']},back:{groups:['back','shoulders','neck']}}
function view(k){
 atRest()
 walk=false;runner=null;mode="idle";seat.visible=false;$('exercise').value=mode
 suit.vertexColors=false;suit.needsUpdate=true;baseColors=null
 layer=2;$('shell').value=2;suit.color.set(0x56b6ba);clearShot();walk=paused=false;$('pause').classList.remove('on');$('walk').classList.remove('on');solid=k==='dna';focus=k;let [,title,,dir,h,sub]=views[k];span=h
 $('title').textContent=title;$('sub').textContent=sub;for(let v in navs)navs[v].classList.toggle('on',v===k)
 if(solid)inside.close()
 camera.zoom=1;camera.position.copy(ctl.target).add(P(dir).normalize().multiplyScalar(camera.stand));recenter();update();panel(solid)
 inside.wear(solid);if(!solid)inside.open(parts[k])
}
for(let k in views)navs[k]=button('nav',views[k][0],()=>view(k))
$('reset').onclick=()=>view(focus)
if(window.Rengine){$('native').hidden=false;$('native').onclick=()=>window.Rengine.openViewer()}
const ray=new T.Raycaster();let down
r.domElement.onpointerdown=e=>down=[e.clientX,e.clientY]
r.domElement.onpointerup=e=>{
 if(!down||Math.hypot(e.clientX-down[0],e.clientY-down[1])>5)return
 if(guest.open)return
 let b=r.domElement.getBoundingClientRect();camera.sight({x:2*(e.clientX-b.left)/b.width-1,y:1-2*(e.clientY-b.top)/b.height},ray)
 if(solid){
  let h=ray.intersectObject(body,false)[0];if(!h)return
  let ids=[h.face.a,h.face.b,h.face.c].sort((a,b)=>V().fromBufferAttribute(skinGeometry.attributes.position,a).distanceTo(h.point)-V().fromBufferAttribute(skinGeometry.attributes.position,b).distanceTo(h.point))
  if(!$('dna').hidden)touchBody(ids[0])
  else if(!$('lab').hidden){if(picking){probe=ids[0];picking=false;trace()}else aim(h.point,ids)}
  return
 }
 inside.touch(ray)
}
ctl.addEventListener('change',render);new ResizeObserver(resize).observe(host)
function panel(which){
 const id=which===true?'dna':which===false?'bonesUI':which
 for(let [tab,key] of [['genes','dna'],['inspect','bonesUI'],['test','lab']]){
  $(key).hidden=id!==key;$(tab).classList.toggle('on',id===key)
 }
 document.querySelector('aside').scrollTop=0
 for(const b of boneList)b.obj.material=tint(b)
 stance();look();moveBones()
}
const whole=()=>['all','dna','map'].includes(focus)
let closeUp=false                                    // the chapter of the face looks at the head
function recenter(){
 let [,,t,,,]=views[focus],k=scale(),prev=ctl.target.clone()
 const head=closeUp&&focus==='dna'
 span=head?330*k:views[focus][4]*k*(whole()&&high?Math.max(1,(high-low)/(D.height*10)):1)
 ctl.target.copy(P(head?[0,high-122*k,warp([0,1630,-45],true)[2]]:whole()?[0,high?(low+high)/2:D.height*5,-75*k]:shaped({rib:'stern',arm:'hL',back:'sp12'}[focus],warp(t,true))))
 camera.position.add(ctl.target.clone().sub(prev));ctl.update();resize()
}
let clinging=null,low=0,high=0,touchBody=()=>{}
/** The skin of the engine has come. Until the next one, what the genes change is shown by the quick form of the page, laid over it. */
function clothe(points,threads){
 clearTimeout(clothe.next)
 const lab=!$('lab').hidden
 if(lab?hit||target||shake:raf){clothe.next=setTimeout(()=>{if(inside.current())clothe(points,threads)},400);return}
 grow()
 const low=v=>{let y=Infinity;for(let i=1;i<bind.length;i+=3)y=Math.min(y,v[i]);return y},k=scale(),shift=[0,low(quick)/k-low(points),-away()]
 fitted={sex:D.sex,shift,points,ahead:quick.map((x,i)=>points[i]+shift[i%3]-x/k)}
 fine??=finer(threads);fine.learn(points)
 // A movement that is under way goes on with the new body.
 const now=phase,wide=span;rebuild(true);if(lab){phase=now;span=wide;resize();run()}
}
function rebuild(rough=false){
 grow()
 if(fitted?.sex===D.sex){const k=scale();for(let i=0;i<bind.length;i++)bind[i]=quick[i]+k*fitted.ahead[i]}
 low=Infinity;high=-Infinity;for(let i=1;i<bind.length;i+=3){low=Math.min(low,bind[i]);high=Math.max(high,bind[i])}
 clearShot();recenter();update();if(solid&&layer!==2)run();if(!rough)inside.follow()
 try{localStorage.asgDNA02=JSON.stringify(D);localStorage.asgBones01=JSON.stringify(genes.B)}catch{}
}
/** The quick form of the page: bones, joints and skin of the present DNA. */
function grow(){
 runner=null;phase=0;
 J=model().J
 clear(skeleton);boneList=[];bones={};build()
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
 quick=bind.slice()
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
 // The stock DNA of the chosen body; the step back brings the changed one again.
 $('stock').onclick=()=>{Object.assign(D,defaults);genes.reset();sync();size();keep();say('Стокова ДНК. «Назад» поверне попередню.')}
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
 $('toGene').onclick=()=>{const b=bones[inside.bone()]?.scan;if(!b)return;family=genes.groupOf(b);gene=genes.gene(b);size();view('dna');seeBones(true);$('boneSliders').open=true;$('family').scrollIntoView()}
 // The strand. Every settled change is kept as its code, so a step back is just the code before it.
 let seed=1;try{seed=+localStorage.asgBusts||1}catch{}
 let strand=null,ready=busts(seed);const past=[]
 const shapes=[...formGenes,...faceGenes]
 const code=()=>encode(names.keys())
 function show(){
  if(!strand)return
  const g=strand.gene(),v=Math.round(read(g)),bar=$('geneBar')
  bar.min=g.min;bar.max=g.max;bar.value=v;$('geneName').textContent=g.name;$('geneOut').value=v+g.unit;$('plainGene').disabled=isDefault(g)
  const kinds=g.group==='face'?faces:types[g.group],female=D.sex!=='male'||g.group!=='breast'
  if($('types').dataset.of!==g.group){$('types').dataset.of=g.group;$('types').replaceChildren();for(const [name,set] of kinds??[]){const b=button('types',name,()=>{for(const [id,,,,def,,group] of shapes)if(group===g.group)D[id]=set[id]??def;sync();keep()});b.genes=set}}
  $('types').hidden=!kinds;for(const b of $('types').children)b.classList.toggle('on',shapes.every(([id,,,,def,,group])=>group!==g.group||D[id]===(b.genes[id]??def)))
  $('busts').hidden=g.group!=='breast'||!female;$('bust').value=ready.findIndex(b=>Object.entries(b.genes).every(([id,v])=>D[id]===v))
  $('push').hidden=!['muscles','fat','skin','breast','glutes','physics'].includes(g.group);$('formSay').textContent=female?g.group==='breast'?'Одна грудь: '+bustVolume(D)+' см³':'':'Ці гени діють лише на жіночій основі тіла'
  for(const b of $('chapters').children){const on=b.dataset.id===g.group;if(on&&!b.classList.contains('on'))$('chapters').scrollTo({left:b.offsetLeft-$('chapters').offsetLeft-60,behavior:'smooth'});b.classList.toggle('on',on)}
  if(document.activeElement!==$('code'))$('code').value=code().replace(/(.{4})/g,'$1 ').trim()
  $('people').value=genes.plain()?people.findIndex(p=>p.sex===D.sex&&ranges.every(([id])=>D[id]===(p.genes[id]??defaults[id]))):-1
  $('undo').disabled=past.length<2;strand.draw()
 }
 function keep(){const c=code();if(past.at(-1)!==c){past.push(c);if(past.length>200)past.shift()}show()}
 function put(g,value,done){const was=read(g),now=write(g,value);if(now!==was||done)sync(!done);if(now!==was&&g.axis!==undefined)size();if(done)keep()}
 function use(text){const o=decode(text,names.keys());if(o.error)return o.error;apply(o);size();sync()}
 function say(text,bad=false){$('codeSay').textContent=text;$('codeSay').classList.toggle('bad',bad)}
 strand=helix($('helix'),{change:put,pick(g){
  if(g.axis!==undefined){family=g.group;gene='';size()}
  if(closeUp!==(g.group==='face')){closeUp=!closeUp;if(closeUp)camera.position.copy(ctl.target).add(P([.3,.02,1]).normalize().multiplyScalar(camera.stand));recenter()}
  for(const b of boneList)b.obj.material=tint(b)
  show();if(xray)render()
 }})
 for(const [id,name] of chapters){const b=button('chapters',name,()=>strand.go(chain.find(g=>g.group===id)));b.dataset.id=id;b.style.setProperty('--hue',colour({group:id},62))}
 // Ready people. The list says who it is now, if anybody.
 $('people').append(new Option('Готові персонажі…',-1),...people.map((p,i)=>new Option(p.name,i)))
 $('people').onchange=()=>{const p=people[+$('people').value];if(!p)return show();Object.assign(D,defaults,{sex:p.sex},p.genes);genes.reset();if(suitMode==='off'){suitMode='on';try{localStorage.asgSuit='on'}catch{}}sync();size();keep();say('«'+p.name+'». «Назад» поверне попередню ДНК.')}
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
 for(const b of $('suits').querySelectorAll('button'))b.onclick=()=>{if(suitMode==='on'&&b.dataset.suit!=='on'&&!walk)fine?.free();suitMode=b.dataset.suit;try{localStorage.asgSuit=suitMode}catch{}clearShot();runner=null;update();if(walk){paused=false;$('pause').classList.remove('on');run()}}
 // A touch on the body turns the strand to the genes of the bones beneath.
 // In the chapters of muscles and fat it is their group that is found, elsewhere the bone.
 touchBody=i=>{
  if(['pec','breast','glutes','physics','face'].includes(strand.gene().group))return
  const kind={muscles:'m_',fat:'f_'}[strand.gene().group],share=muscleGroups.map((m,k)=>field.shares[k][i]),most=share.indexOf(Math.max(...share))
  const g=kind?share[most]>.1&&chain.find(g=>g.id===kind+muscleGroups[most][0]):chain.find(g=>g.group===genes.groupOf(bones[near[i]].scan));if(g)strand.go(g)
 }
 for(const box of ['morph','sizes'])$(box).addEventListener('change',keep)
 $('sizeOne').addEventListener('click',keep);$('sizeAll').addEventListener('click',keep)
 window.asgLayers=()=>({breast:Array.from(pads.breast),fat:runner?Array.from(runner.fat):null,shown:body.visible});window.asgAnatomy=inside.report;window.asgSkin=()=>({cloth:film.visible?{...wear.fit(),points:wear.geometry.attributes.position.count,calm:wear.calm}:null,far:camera.far_,fine:!!fine?.mesh.visible,real:!!real,stands:!!still,points:fine?.mesh.geometry.attributes.position.count??0,fits:!!fitted&&inside.current(),low,high});window.asgStrand={bustCodes,chain,code,use,go:id=>strand.go(chain.find(g=>g.id===id),true),gene:()=>strand.gene().id,read:id=>read(chain.find(g=>g.id===id)),height:()=>high-low}
 size();keep()
 $('genes').onclick=()=>view('dna');$('inspect').onclick=()=>{if(solid)view('map')}
 $('test').onclick=()=>{view('dna');panel('lab');paint();angleView(.86);exercise('walk')}
 initLab();sync();view('dna')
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
 const n=graph.length,pad=new Float32Array(n),firm=padFirm(pads,D),fat=new Float32Array(n)
 for(let i=0;i<n;i++){const b=pads.breast[i],g=.45*pads.glute[i];pad[i]=b+g;fat[i]=Math.max(0,runner.fat[i]-b)}
 tissue.set({fat,meat:runner.muscle,pad,firm,hold:pads.hold,rest,normals:N,genes:D,tight:D.tight/50,density:density});tissue.of=r;return tissue
}
/** The body is jerked aside, up or forward and stands still again: the bones stay in place, the tissue feels it. */
function nudge(way){clearShot();ensureTissue();if(!walk)tissue.reset();shake={way,time:clock};shift=[0,0,0];paused=false;$('pause').classList.remove('on');run()}
let mode='idle',phase=0,tempo=1,tension=0,runner=null,angleIndex=0,anchor5=null,route5=null,samples=[]
let pads={lift:new Float32Array(3*graph.length),breast:new Float32Array(graph.length),glute:new Float32Array(graph.length),hold:new Float32Array(graph.length)}
const seat=group()
seat.visible=false
function ensureRig(){
 if(runner)return runner
 const rig=makeRig(joint,scale(),marks)
 runner=prepare(rig,data.v,built.rest,built.N,graph,thick,meat[D.sex],muscleSize(field))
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
 camera.position.copy(ctl.target).add(V(sin(a),.065,cos(a)).normalize().multiplyScalar(camera.stand));ctl.update();render()
}
function exercise(m){
 atRest(); mode=m;walk=m!=='idle';runner=null;paused=false;phase=peak=0;hit=null;projectile.visible=false;samples=[]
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
 $('aim').textContent='Оцінка в цілі · '+(pads.breast[source]>8?'груди й жир ':'жир ')+runner.fat[source].toFixed(1)+' мм · м’яз '+runner.muscle[source].toFixed(1)+' мм';$('throw').disabled=false
 render()
}
function run(){if(!raf&&!paused&&solid){last=performance.now();raf=requestAnimationFrame(step)}}
function step(now){
 raf=0;if(!solid||paused||!rest)return
 if(now-last<1000/levels[frameLOD].hz-1){raf=requestAnimationFrame(step);return}
 let dt=Math.min(.12,(now-last)/1000)*(slow?.25:1);last=now;clock+=dt
 const prev=phase
 if(walk)phase+=dt*tempo*rate(mode)
 // The body itself moves as the engine says, in every mode of the page the same. Until its tape is ready the quick skeleton of the page moves it.
 const f=walk&&fitted?.sex===D.sex?inside.film({mode,moment:((phase%1)+1)%1,tempo,tension:Math.round(50+45*tension)}):null
 if(f&&!real){real=f;came=clock;look()}else if(!f&&real){atRest();look()}
 const mix=f?Math.min(1,(clock-came)/.35):0
 const state=walk?ensureRig().animate(mode,prev,phase,dt,tempo,tension,clock,mix===1):null
 if(f){
  const k=scale(),{out,nor}=runner,own=new Float32Array(out.length);for(let i=0;i<own.length;i++)own[i]=k*(f.skin[i]+fitted.shift[i%3])
  const n=shade(own,data.tri);for(let i=0;i<own.length;i++){out[i]+=mix*(own[i]+off[Math.floor(i/3)]*n[i]-out[i]);nor[i]+=mix*(n[i]-nor[i])}
  if(fine?.mesh.visible)fine.learn(f.skin)
 }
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
 // A thick soft layer takes up the blow and the shaking before they come to the muscle.
 const damped=i=>1/(1+pads.breast[i]/25),through=waves?damped(source):1
 let max=0
 let colors=skinGeometry.attributes.color
 if(baseColors)colors.array.set(baseColors)
 glow.fill(0)
 for(let i=0;i<rest.length;i+=3){
  let a=0,w=0
  let j=i/3
  if(waves){
   if(highlight){
    const delay=t-basis[layer===0?0:1].dist[j]/(layer===0?780:630)
    if(delay>=0&&delay<.105){
     let shine=1-delay/.105
     colors.setXYZ(j,1,.32+shine*.52,.06);glow[j]=shine
    }
   }
   a=through*waves[0].at(j)*(.67+.33*Math.min(1,meat[D.sex][j]/30))/(1+.24*Math.min(1,meat[D.sex][j]/31))
  }
  if(walk){
   const q=active[runner.which[j]]
   if(land)for(const e of state.events){
    const foot=runner.feet[e.leg],d=foot.dist[j],age=clock-e.time
    if(d>age*1100)continue
    w+=foot.gain[j]*ripple(d,age,e.force,runner.bulk[j],q)
    if(highlight&&age-d/1100<.08){colors.setXYZ(j,1,.62,.09);glow[j]=.7}
   }
   w/=Math.sqrt(density)
  }
  const outer=waves?waves[1].at(j):0
  core.x[i]=a+.44*w*damped(j);core.x[i+1]=.44*a+.56*outer+.85*w;core.x[i+2]=.2*a+.8*outer+w
 }
 if(wobble){for(let i=0;i<rest.length;i+=3){const o=wobble,n=o[i]*dirs[i]+o[i+1]*dirs[i+1]+o[i+2]*dirs[i+2];core.x[i]+=.3*n*damped(i/3);core.x[i+1]+=.8*n;core.x[i+2]+=n}}
 if(waves||walk||wobble){
  const m=core.solve(frameLOD)
  $('solver').innerHTML='<strong>'+m.engine+' · '+m.passes+' ітер.</strong>'+row('Макс. похибка об’єму · шар від 2 мм',m.after===null?'немає ділянок':(m.before*100).toFixed(1)+' → '+(m.after*100).toFixed(1)+'%')+row('Мін. проміжок',m.gap.toFixed(2)+' мм')+row('Контактні корекції',m.contacts)
 }
 for(let i=0;i<rest.length;i+=3){
  const j=i/3
  let a=core.x[i+layer],seen=core.x[i+(layer||2)]                  // the skin moves on, seen or not: it is what the ball meets
  if(Math.abs(a)>Math.abs(disp[layer]))disp=[core.x[i],core.x[i+1],core.x[i+2]]
  max=Math.max(max,Math.abs(a))
  if(layer===1)seen-=1.15*scale()
  // Along the skin the layers slide over each other: the deeper, the less.
  const o=wobble,n=o?o[i]*dirs[i]+o[i+1]*dirs[i+1]+o[i+2]*dirs[i+2]:0,part=layer===1?.9:1
  for(let h=0;h<3;h++)pos.array[i+h]=base[i+h]+seen*dirs[i+h]+(o?part*(o[i+h]-n*dirs[i+h]):0)
 }
 colors.needsUpdate=true;if(fine?.mesh.visible)fine.dye(colors.array,!!waves||walk);steps=waves?waves[0].count()+waves[1].count():0;peak=Math.max(peak,max)
 pos.needsUpdate=true;skinGeometry.computeVertexNormals();skinGeometry.computeBoundingSphere()
 if(anchor5){marker.position.set(0,0,0);anchor5.ids.forEach((j,h)=>marker.position.addScaledVector(V().fromBufferAttribute(pos,j),anchor5.w.getComponent(h)))}
 if(route5){let {seq,line,tip}=route5;tip.position.fromBufferAttribute(pos,probe)
 if(line){let v=line.geometry.attributes.position;seq.forEach((j,h)=>v.setXYZ(h,pos.getX(j),pos.getY(j),pos.getZ(j)));v.needsUpdate=true;line.frustumCulled=false}}
 if(!$('lab').hidden)plot5(state)
 $('hud').textContent='Δ '+max.toFixed(1)+' мм　 пік '+peak.toFixed(1)+' мм'
 $('report').innerHTML=['М’яз','Жир','Шкіра'].map((v,i)=>row(v+' · у хвилі',disp[i].toFixed(1)+' мм')).join('')
 moveBones();if(layer===0){flex(active);inside.wave(core.x,dirs,glow)}
 render();if(hit||shake||(wobble&&tissue.moving>1.5)||(walk&&(mode!=="chair"||mix<1)))raf=requestAnimationFrame(step)
}
function seeBones(on){xray=on;$('xray').checked=$('xrayDNA').checked=on;for(const b of boneList)b.obj.material=tint(b);look();moveBones();render()}
function initLab(){
 try{$('natural').checked=localStorage.asgStance!=='scan'}catch{}
 $('natural').onchange=()=>{try{localStorage.asgStance=$('natural').checked?'natural':'scan'}catch{}stance();look();moveBones();render()}
 for(const id of ['xray','xrayDNA'])$(id).onchange=()=>seeBones($(id).checked)
 $('credit').textContent=credit
 for(let [id,m] of [['plus',1.45],['minus',1/1.45]])$(id).onclick=()=>{camera.zoom=Math.max(.22,Math.min(9,camera.zoom*m));camera.updateProjectionMatrix();render()}
 $('probe').onclick=()=>{picking=!picking;$('probe').textContent=picking?'Торкніться другої точки на тілі':'Виміряти шлях до другої точки'}

 $('front').onchange=()=>{highlight=$('front').checked;run()}
 $('shell').onchange=()=>{layer=+$('shell').value;if(layer!==0)inside.close();look();paint();if(!walk)drawLayer();else if(paused){if(layer===0)flex();const p=skinGeometry.attributes.position;for(let i=0;i<rest.length;i++)p.array[i]=runner.out[i]+runner.nor[i]*(core.x[3*Math.floor(i/3)+(layer||2)]-(layer===1?1.15*scale():0));p.needsUpdate=true;skinGeometry.computeVertexNormals();render()};samples=[];if(probe!==null)trace();run()}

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
const track=group()
let baseColors=null,highlight=true
initDNA()
function showLOD(){
 const ratio=D.height*10*camera.zoom/(camera.top-camera.bottom)
 frameLOD=lod(ratio)
 $('lod').hidden=!solid;$('lod').innerHTML='LOD '+frameLOD+' · '+['детально','огляд','далеко'][frameLOD]+(solid&&!$('lab').hidden?'<br>до '+levels[frameLOD].hz+' Гц'+(steps?' · '+steps+' обч.':''):'')
}
// The muscles of the engine in the pose of the exercise.
function flex(active=[tension,tension]){inside.act({mode:walk?mode:'idle',moment:phase,tempo,tension:50+45*Math.max(...active),skin:bind,film:walk?real:null})}
function drawLayer(){
 if(!solid||!rest)return
 if(layer===0)flex()
 let p=skinGeometry.attributes.position
 for(let i=0;i<rest.length;i++)p.array[i]=rest[i]-N[i]*(layer===1?1.15*scale():0)
 p.needsUpdate=true;skinGeometry.computeVertexNormals();skinGeometry.computeBoundingSphere();render()
}
function paint(){
 suit.vertexColors=true;suit.color.set(0xffffff);suit.needsUpdate=true
 const g=skinGeometry.attributes.color,c=new T.Color(0x56b6ba),fat=layer===1?ensureRig().fat:null,hard=fat&&fatFirm(pads,D)
 for(let i=0;i<g.count;i++){if(fat)fatColour(fat[i],hard[i],c);g.setXYZ(i,c.r,c.g,c.b)}
 baseColors=g.array.slice();g.needsUpdate=true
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
// How the picture is drawn; the choice is kept.
{
 const looks={depth:50,light:100,side:0};try{for(const [k,v] of Object.entries(JSON.parse(localStorage.asgLook??'{}')))if(k in looks&&Number.isFinite(v))looks[k]=v}catch{}
 const keepLook=()=>{try{localStorage.asgLook=JSON.stringify(looks)}catch{}}
 const set={
  // 50% is an eye three metres away, as one looks at a person; twice as much is half as far.
  depth(v){camera.far_=v>0?150000/v:Infinity;camera.position.sub(ctl.target).setLength(camera.stand).add(ctl.target);camera.updateProjectionMatrix();ctl.update();return v>0?'з '+(camera.far_/1000).toFixed(1).replace('.',',')+' м':'немає'},
  light(v){for(const [lamp,p] of lamps)lamp.intensity=p*v/100;return v+'%'},
  side(v){lights.rotation.y=v*rad;return v+'°'}}
 for(const [id,name,min,max] of [['depth','Перспектива',0,100],['light','Яскравість',40,180],['side','Напрям світла',-180,180]]){
  slider('looks','look-'+id,name,min,max,v=>{looks[id]=v;$('look-'+id+'out').value=set[id](v);keepLook();render()},true);$('look-'+id).value=looks[id];$('look-'+id+'out').value=set[id](looks[id])}
 for(const [k,f] of Object.entries(FABRICS))$('fabric').add(new Option(f.name,k))
 $('fabric').value=fabric;$('fabric').onchange=()=>{fabric=$('fabric').value;try{localStorage.asgFabric=fabric}catch{}runner=null;update();inside.retailor();if(walk)run()}
 render()
}
