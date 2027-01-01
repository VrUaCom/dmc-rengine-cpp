// The «Анатомія» screen: bones and muscles of the C++ engine, for the DNA of the page.
import {grain,living as surfaced} from './bone-surface.js'
import * as T from 'three'
import scan from './ada.json'
import man from './male.json'
import {D,scale} from './dna.js'
import {living} from './engine.js'
import {stance,away} from './stance.js'
import {called,sideOf,zones} from './muscle-names.js'
import {modes,rate} from './motion.js'
import {roots,KINDS} from './roots.js'
import {shell,nearest,tuck,fatColour} from './shell.js'
import {FRAMES,note,play,pack,unpack} from './tape.js'
const $=s=>document.getElementById(s),row=(l,v)=>'<div class="row"><span>'+l+'</span><b>'+v+'</b></div>'
const TONE={quadriceps:0xc9473f,hamstrings:0xb23a3f,'inner thigh':0xd96a4e,glutes:0xc4503c,hip:0xa83b45,calf:0xc84a45,shin:0xd8704f,feet:0xb9473f,belly:0xcf5a47,back:0xbb4040,chest:0xd05244,shoulders:0xc85a3d,arms:0xbd3f43,forearms:0xd4694c,hands:0xc4544a,neck:0xc9604a,head:0xd0705a,throat:0xa8434e,eyes:0xb84c4c,breath:0xb4524f,'pelvic floor':0xa6424c,ligaments:0xd9cfb4}
const SINEW=new T.Color(KINDS[0][1]),HOT=new T.Color(0xffc04a)

// The sheets between the ribs, for the skin to lie on: the muscles there are shown themselves.
const sheet=name=>name.startsWith('intercostals')

/** skin(points,weave): the skin of the present DNA, while worn; told(state,words): how far the engine is. scene: where the body goes. changed(): draw again. named(id): the scanned bone of that name, if any. */
export function anatomy({scene,changed,named,skin,told,cut,graph,firm,fabric}){
 const group=new T.Group(),bones=new T.Group();group.add(bones);group.visible=false;scene.add(group)
 const plain=surfaced(new T.MeshStandardMaterial({color:0xe4ddca,roughness:.5,metalness:0,side:T.DoubleSide})),hot=new T.MeshStandardMaterial({color:0xffaf47,emissive:0x642608,roughness:.5,side:T.DoubleSide})
 const flesh=new T.Mesh(new T.BufferGeometry(),new T.MeshStandardMaterial({vertexColors:true,roughness:.55,metalness:.03,side:T.DoubleSide}));flesh.frustumCulled=false;group.add(flesh)
 const holds=roots(SINEW);group.add(holds.seen,holds.hidden,holds.webs,holds.rings)
 const over=shell({...cut,fabric,openings:()=>D.sex==='male'?3:5},graph);group.add(over.group);let clad='',pressed=new Map(),covers=null,heavy=null,weighed='',raf=0
 let list=[],boneNames=[],frame=null,owner=null,state='',why='',since=0,muscle=-1,bone=-1,zone='all',only=false,shown=null,view=null,timer=0,playing=false,last=0,floor=0
 // A movement is worked out once, frame by frame, and then played from tape. Tapes: of this body, the last few.
 let reel=null,taking=null,rolling=0;const tapes=new Map(),shot={}
 const named_=(o,breath,tempo)=>[body.made,D.sex,o.mode,o.tension,breath,tempo].join('|')+(['stand','still'].includes(o.mode)&&weighed!==body.made?'|even':''),take=()=>named_(pose,pose.breath,1)
 // The movement of «Фізика», for the whole body: taken while there is nothing more urgent.
 let film={of:''},weighing='';const inner=new T.Group();inner.visible=false;scene.add(inner);let resting=null
 // Every other frame comes first: from those the movement can already be played, and the rest makes it exact meanwhile.
 const ORDER=[0,1].flatMap(s=>Array.from({length:FRAMES/2},(_,k)=>2*k+s))
 function onward(){const {mode,tempo,count,got}=film,k=count>1?ORDER[got]:0;if(mode!=='still')told('tape','Записую рух: '+got+' з '+count);body.later('film',{film:k,of:film.of,skin:true,pose:stance({mode,moment:k/count,tempo,weights:weighed===body.made?heavy:null}),tension:film.tension/100,level:2})}
 function filmed(f,{film:k,of}){
  if(film.of!==of||!film.frames||film.frames[k])return
  film.frames[k]=note(f);film.got++
  const {sections,rays,volumes}=f,all=film.got===film.count,reel=frames=>({frames,plain:{sections,rays,volumes:[...volumes]}})
  if(!all){if(film.got===FRAMES/2){film.reel=reel(film.frames.filter((_,i)=>i%2===0));changed()}return onward()}
  film.reel=reel(film.frames);film.at=null;film.frames=null;told(state,'');keepTape(of,film.reel);changed()
 }
 const keepTape=(of,made)=>pack(made).then(b=>{tapes.set(of,b);if(tapes.size>8)tapes.delete(tapes.keys().next().value)}).catch(()=>{})   // without it the movement is only taken again
 const layers={muscles:true,bones:true,holds:true,webs:true,hidden:false}
 // For «Фізика»: the exercise, and which point of the skin lies over every point of the muscles, for each level of detail.
 let drive=null,tying=false,tie=null,plainColor=null,lit=false,last3=null;const ties=new Map()
 const pose={mode:'stand',moment:0,arm:0,bend:0,breath:0,tension:50}
 const body=living(scan,man,{say(s,words=''){if(s!==state)since=Date.now();state=s;why=words;speak();if(s==='ready'||s==='pack')look();if(s==='ready')fit()},body:born,show:draw})

 function speak(){
  const gone=Math.round((Date.now()-since)/1000)
  $('engineSay').textContent=(state==='load'?'Завантажую кістки й м’язи…':state==='pack'?'Перераховую м’язи під вашу ДНК, '+gone+' с. Поки видно попереднє тіло.':state==='fail'?'Рушій зупинився: '+why:state==='ready'?list.length+' м’язів, їхніх пучків і зв’язок, '+boneNames.filter(n=>!sheet(n)).length+' кісток, хрящів і зубів. Усе з формул, за вашою ДНК.':'')
  told(state,state==='load'?'Завантажую рушій…':state==='pack'?'Рушій рахує тіло, '+gone+' с':state==='fail'?'Рушій зупинився, форма наближена':'')
  $('shellSay').textContent=drive?$('engineSay').textContent:''
  clearTimeout(speak.next);if(state==='pack'&&(group.visible||worn))speak.next=setTimeout(speak,1000)
 }
 // The skin for «Форма»: soon the middle level, then the full one.
 let worn=false,weaving=null,fitted=''
 function fit(level=1){if(worn&&(!group.visible||drive)&&state==='ready')body.later('fit',{level,skin:true,made:body.made})}
 function born(names,meshes,threads){
  weaving=threads;heavy=null;weighed='';clad='';covers=null;pressed.clear();holds.know([])
  ties.clear();tie=null;tying=false
  const keptMuscle=list[muscle]?.name,keptBone=boneNames[bone]
  list=names.muscles;boneNames=names.bones;frame=null
  for(const m of bones.children)m.geometry.dispose();bones.clear();inner.clear();floor=Infinity
  meshes.forEach(({pos,tri},i)=>{
   const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(pos,3));g.setIndex(new T.BufferAttribute(tri,1));g.computeVertexNormals();grain(g,boneNames[i],kindOf(boneNames[i]))
   const m=new T.Mesh(g,plain);m.matrixAutoUpdate=false;m.userData.bone=i;m.visible=!sheet(boneNames[i]);bones.add(m);
   const own=new T.Mesh(g,plain);own.matrixAutoUpdate=false;own.visible=m.visible;inner.add(own);for(let k=1;k<pos.length;k+=3)floor=Math.min(floor,pos[k])
  })
  muscle=list.findIndex(m=>m.name===keptMuscle);bone=boneNames.indexOf(keptBone)
  $('zone').replaceChildren(new Option('Усі м’язи','all'),new Option('Ділянка цього виду','view'),...Object.keys(zones).filter(z=>list.some(m=>m.group===z)).map(z=>new Option(zones[z],z)));$('zone').value=shown?'view':zone
  const known=boneNames.map((n,i)=>[title(n),i]).filter(([,i])=>!sheet(boneNames[i])).sort((a,b)=>a[0].localeCompare(b[0],'uk'));$('bone').replaceChildren(new Option('Виберіть кістку',-1),...known.map(([n,i])=>new Option(n,i)))
  fill()
 }
 const EXTRA={cricoid:'Перснеподібний хрящ',thyroid:'Щитоподібний хрящ',windpipe:'Трахея',meniscus:'Меніск',sesam:'Сесамоподібна кістка',malleus:'Молоточок',incus:'Коваделко',stapes:'Стремінце',eye:'Око'}
 const kindOf=n=>{const k=named(n)?.scan.kind;return k==='bone'||/^(sesam|malleus|incus|stapes)/.test(n)?'bone':k==='tooth'?'tooth':/^eye/.test(n)?'plain':'soft'}
 const title=n=>named(n)?.name??(EXTRA[/^[a-z]+/.exec(n)?.[0]]?EXTRA[/^[a-z]+/.exec(n)[0]]+n.replace(/^[a-z]+/,'').replace(/ ?(\d+)/,' $1').replace(/L$/,' · Л').replace(/R$/,' · П'):n)
 const visible=i=>only&&muscle>=0?i===muscle:shown?shown.includes(list[i].group):zone==='all'||list[i].group===zone
 const label=i=>(called(list[i].name)??list[i].name)+' · '+sideOf(list[i].name)
 function fill(){
  const kept=$('oneMuscle').value
  $('oneMuscle').replaceChildren(new Option('Торкніться м’яза або виберіть',-1),...list.map((_,i)=>i).filter(i=>shown?shown.includes(list[i].group):zone==='all'||list[i].group===zone).map(i=>[label(i),i]).sort((a,b)=>a[0].localeCompare(b[0],'uk')).map(([n,i])=>new Option(n,i)))
  $('oneMuscle').value=muscle;if(kept!==$('oneMuscle').value&&$('oneMuscle').selectedIndex<0)$('oneMuscle').value=-1
 }
 // Triangles of the muscles in sight: rings of every section, and a cap at both ends.
 function weave(){
  const {sections:S,rays:R}=frame,each=S*R+2,idx=[];owner=[]
  for(let m=0;m<list.length;m++){
   if(!visible(m))continue
   const at=m*each,before=idx.length
   for(let i=0;i+1<S;i++)for(let j=0;j<R;j++){const k=(j+1)%R,a=at+i*R+j,b=at+i*R+k;idx.push(a,b,a+R,b,b+R,a+R)}
   for(let j=0;j<R;j++){const k=(j+1)%R,e=at+(S-1)*R;idx.push(at+S*R,at+k,at+j,at+S*R+1,e+j,e+k)}
   owner.push([before/3,idx.length/3,m])
  }
  flesh.geometry.setIndex(new T.BufferAttribute(Uint32Array.from(idx),1));holds.weave(frame,list.length,visible);holds.move(flesh.geometry.attributes.position.array,frame)
 }
 function dye(){
  const {sections:S,rays:R}=frame,each=S*R+2,color=new Float32Array(3*each*list.length),c=new T.Color(),base=new T.Color()
  for(let m=0;m<list.length;m++){
   base.set(TONE[list[m].group]??0xc05048);const h=(m*37%11-5)*.008;base.offsetHSL(h*.25,0,h)
   for(let i=0;i<each;i++){
    const u=i<S*R?Math.floor(i/R)/(S-1):i-S*R,end=Math.min(u,1-u)
    c.copy(base);if(!list[m].cord)c.lerp(SINEW,Math.max(0,1-end/.13)*.85);else c.copy(SINEW);if(m===muscle)c.lerp(HOT,.75)
    c.toArray(color,3*(m*each+i))
   }
  }
  plainColor=color.slice();lit=false;flesh.geometry.setAttribute('color',new T.BufferAttribute(color,3));holds.dye(color)
 }
 // The nearest point of the skin, both at rest: the waves of the skin's model reach the muscles this way.
 const fasten=f=>nearest(f.points,drive.skin,scale(),group.position.y,group.position.z)
 function sway(){
  if(!drive||!frame||!tie||!last3)return
  const [ways,out,glow]=last3,g=flesh.geometry,to=g.attributes.position,from=frame.points,k=scale(),{at,part}=tie
  for(let i=0;i<at.length;i++){const j=at[i],a=ways[3*j]*part[i]/k;for(let h=0;h<3;h++)to.array[3*i+h]=from[3*i+h]+a*out[3*j+h]}
  to.needsUpdate=true;g.computeVertexNormals();holds.move(to.array,frame)
  const now=glow.some(x=>x>0),color=g.attributes.color;if(!now&&!lit)return
  lit=now;color.array.set(plainColor)
  if(now)for(let i=0;i<at.length;i++){const w=glow[at[i]];if(w){color.array[3*i]+=w*(HOT.r-color.array[3*i]);color.array[3*i+1]+=w*(HOT.g-color.array[3*i+1]);color.array[3*i+2]+=w*(HOT.b-color.array[3*i+2])}}
  color.needsUpdate=true
 }
 function draw(f,asked){
  if(asked.film!==undefined){filmed(f,asked);return}
  if('made' in asked){if(asked.made===body.made&&state==='ready'&&body.fits()){resting={of:body.made+D.sex,places:f.places};skin(f.skin,weaving);if(asked.level)fit(0);else fitted=asked.made}return}
  if(asked.tie){tying=false;if(drive){dress();ties.set(asked.level,fasten(f));ask(asked.level)}else ask(1);return}
  if(asked.weights){heavy=f;weighed=asked.of;if(group.visible)ask(asked.level);else changed();return}
  if(asked.sinews){holds.know(f);if(frame){weave();dye()}ask(asked.level);return}
  if(asked.cover){covers=f;const {press}=over.body(weaving,f.fat,f.skin,firm());clad=body.made+D.sex;$('coverSay').textContent=over.see.cloth?'Одяг втискає тіло до '+Math.round(press)+' мм':'';over.pressing=press;ask(1);return}
  if(asked.tape!==undefined&&!record(f,asked)){look();return}
  picture(f,asked);tell()
  if(playing&&!drive&&group.visible){if(state==='ready')ask(2)}                                            // else it goes on with the new body
  else if(asked.level===2)timer=setTimeout(()=>{timer=0;ask(1)},160)
 }
 function picture(f,asked){
  if(asked.skin&&f.skin.length&&over.ready&&(over.wanted||over.settling))press(f);else loose.clear()
  const fresh=!frame||frame.sections!==f.sections||frame.rays!==f.rays||frame.points.length!==f.points.length;frame=f
  if(fresh){flesh.geometry.dispose();flesh.geometry=new T.BufferGeometry()}
  tie=drive?ties.get(asked.level):null
  const kept=flesh.geometry.attributes.position;if(kept?.array.length===f.points.length){kept.array.set(f.points);kept.needsUpdate=true}else flesh.geometry.setAttribute('position',new T.BufferAttribute(f.points.slice(),3));if(fresh){weave();dye()}else holds.move(f.points,f)
  if(tie&&last3)sway();else flesh.geometry.computeVertexNormals()
  flesh.geometry.boundingSphere=null
  lay_(bones,f.places)
  dress()
 }
 function lay_(bones,p){
  bones.children.forEach((m,i)=>{const o=12*i;m.matrix.set(p[o],p[o+1],p[o+2],p[o+3],p[o+4],p[o+5],p[o+6],p[o+7],p[o+8],p[o+9],p[o+10],p[o+11],0,0,0,1);m.matrixWorldNeedsUpdate=true})
 }
 function record(f,{tape,of}){
  if(!playing||of!==take())return false
  if(!tape)taking={of,frames:[]}
  if(taking?.of!==of||taking.frames.length!==tape)return false
  taking.frames.push(note(f));pose.moment=tape/FRAMES;at()
  if(tape+1===FRAMES){
   const {sections,rays,volumes}=f,made=reel={of,frames:taking.frames,plain:{sections,rays,volumes:[...volumes]}};taking=null;keepTape(of,made)
  }
  return true
 }
 const at=()=>{$('moment').value=100*pose.moment;$('momentout').value=Math.round(100*pose.moment)+'%';$('tapeSay').textContent=taking?'Записую рух: '+taking.frames.length+' з '+FRAMES:''}
 let told_=0                                                        // when the numbers of the chosen muscle were last written
 function roll(){
  rolling=0;if(!playing||drive||!group.visible)return
  if(reel?.of!==take()){look();return}
  const now=performance.now(),dt=Math.min(.1,(now-last)/1000);last=now;pose.moment=(pose.moment+dt*rate(pose.mode)*.5)%1;at()
  picture(play(reel,pose.moment,shot),{level:2,skin:true});if(muscle>=0&&now-told_>200){told_=now;tell()}rolling=requestAnimationFrame(roll)
 }
 // What covers the flesh keeps it in: it goes along with the skin above, the less the deeper it lies, and never comes out of it.
 const loose=new Map()
 function press(f){
  const raw=f.points.slice();loose.set('raw',raw);loose.set('skin',f.skin);lay(f.points,raw,f.skin,f.sections)
 }
 function lay(p,raw,from,key){
  const now=over.move(from);if(!pressed.has(key))pressed.set(key,nearest(raw,from,1,0,0))
  tuck(p,raw,now,pressed.get(key),over.under,over.sides)
 }
 // Clothes that went on or off: the flesh follows, frame by frame, without another word from the engine.
 function settle(){
  raf=0;if(!group.visible||drive||!over.wanted&&!over.settling||!frame||!loose.has('raw'))return
  if(!playing){const g=flesh.geometry,to=g.attributes.position;lay(to.array,loose.get('raw'),loose.get('skin'),frame.sections);to.needsUpdate=true;g.computeVertexNormals();holds.move(to.array,frame);changed()}
  if(over.settling)raf=requestAnimationFrame(settle);else if(!over.wanted)look()
 }
 function ask(level){
  clearTimeout(timer);timer=0;if(!group.visible||tying)return
  if(drive){
   if(!ties.has(level)){tying=true;body.ask({tie:true,level});return}
   body.ask({pose:stance(drive),tension:drive.tension/100,level});return
  }
  if(playing&&state==='ready'&&body.fits()&&clad===(over.wanted?body.made+D.sex:clad)&&holds.known.length){
   const of=take();if(reel?.of===of){if(!rolling){last=performance.now();rolling=requestAnimationFrame(roll)}return}
   const kept=tapes.get(of);if(kept){tapes.delete(of);unpack(kept).then(r=>{reel={of,...r};tapes.set(of,kept);look()}).catch(()=>look());return}
   const next=taking?.of===of?taking.frames.length:0
   body.ask({skin:true,tape:next,of,pose:stance({...pose,moment:next/FRAMES,weights:heavy}),depth:pose.breath/100,effort:pose.breath/100,tension:pose.tension/100,level:2});return
  }
  // A new body tells once what its sinews are, and how skin, fat and clothes lie on it when it stands.
  if(!holds.known.length){body.ask({sinews:true,level});return}
  if(pose.mode==='stand'&&(!heavy||weighed!==body.made)){body.ask({weights:true,of:body.made,level});return}  // fat and flesh change without a new body, and weigh
  if(over.wanted&&clad!==body.made+D.sex){body.ask({cover:true,level:1,skin:true});return}
  body.ask({skin:over.wanted||over.settling,pose:stance({...pose,weights:heavy}),depth:pose.breath/100,effort:pose.breath/100,tension:pose.tension/100,level})
 }
 const look=()=>ask(playing&&!drive?2:1),drag=()=>ask(2)
 function dress(){
  const k=scale();group.scale.setScalar(k);group.position.y=-(Number.isFinite(floor)?floor:0)*k;group.position.z=-away()*k
  flesh.visible=layers.muscles;bones.visible=layers.bones;holds.seen.visible=layers.holds;holds.hidden.visible=layers.holds&&layers.hidden;holds.rings.visible=layers.holds;holds.webs.visible=layers.webs&&layers.muscles;over.dress();$('tones').children[0].hidden=!over.see.fat;$('tones').children[1].hidden=!layers.holds&&!layers.webs;for(const m of bones.children)m.material=m.userData.bone===bone?hot:plain
  for(const b of $('layers').children)b.classList.toggle('on',layers[b.dataset.layer]);$('only').classList.toggle('on',only);$('only').disabled=muscle<0
  changed()
 }
 function tell(){
  const k=scale(),m=list[muscle]
  $('muscleData').innerHTML=m&&frame?row('Ділянка',zones[m.group]??m.group)+row('Довжина',(frame.lengths[muscle]*k).toFixed(0)+' мм')+row('Об’єм',(frame.volumes[muscle]*k**3/1000).toFixed(1)+' см³')+(m.from?row('Початок',title(m.from)):'')+(m.to?row('Кінець',title(m.to)):'')+sinewsOf(muscle):''
  const b=bones.children[bone];$('bone').value=bone;$('toGene').disabled=!named(boneNames[bone])
  if(b){b.geometry.boundingBox??(b.geometry.computeBoundingBox());$('stats').innerHTML=row('Габарити X · Y · Z',b.geometry.boundingBox.getSize(new T.Vector3()).multiplyScalar(k).toArray().map(x=>x.toFixed(0)).join(' × ')+' мм')+row('Тримає м’язів',list.filter(m=>m.from===boneNames[bone]||m.to===boneNames[bone]).length)}else $('stats').textContent=''
  $('oneMuscle').value=muscle
 }
 // By which sinews the muscle holds, and with whom it shares them.
 function sinewsOf(i){
  return holds.known.filter(s=>s.kind<3&&s.ends.some(e=>e>>1===i)).map(s=>{
   const with_=[...new Set(s.ends.map(e=>e>>1).filter(m=>m!==i).map(m=>called(list[m].name)??list[m].name))].filter(n=>n!==called(list[i].name))
   return row(s.ends.find(e=>e>>1===i)&1?'Кріпиться':'Починається',KINDS[s.kind][0]+(with_.length?': разом із '+with_.slice(0,4).join(', ')+(with_.length>4?' та ще '+(with_.length-4):''):''))}).join('')
 }
 function pickMuscle(i){muscle=i;bone=-1;if(i<0)only=false;if(i>=0&&!layers.muscles)layers.muscles=true;if(frame){weave();dye()}tell();dress()}
 function pickBone(i){bone=i;muscle=-1;only=false;layers.bones=true;if(frame){weave();dye()}tell();dress()}
 $('zone').onchange=()=>{zone=$('zone').value;shown=zone==='view'?view:null;if(zone==='view'&&!view)zone=$('zone').value='all';only=false;muscle=-1;layers.muscles=true;fill();if(frame){weave();dye()}tell();dress()}
 $('oneMuscle').onchange=()=>pickMuscle(+$('oneMuscle').value);$('bone').onchange=()=>pickBone(+$('bone').value)
 $('only').onclick=()=>{only=!only;if(frame){weave();dye()}dress()}
 for(const [id,name] of [['muscles','М’язи'],['bones','Кістки'],['holds','Сухожилля'],['webs','Фасція'],['hidden','Приховані кріплення']]){const b=document.createElement('button');b.textContent=name;b.dataset.layer=id;b.onclick=()=>{layers[id]=!layers[id];if(id==='hidden'&&layers.hidden)layers.holds=true;dress();if(id==='webs'&&frame){holds.move(flesh.geometry.attributes.position.array,frame);changed()}};$('layers').append(b)}
 // What covers the muscles, each as thick as the slider says.
 for(const [id,name] of [['skin','Шкіра'],['fat','Жир'],['cloth','Одяг']]){
  const box=document.createElement('div');box.innerHTML='<div class="row">'+name+'<output id="see-'+id+'out">0%</output></div><input type="range" aria-label="'+name+': непрозорість" id="see-'+id+'" min="0" max="100" value="0">';$('covers').append(box)
  $('see-'+id).oninput=()=>{const was=over.see[id],now=$('see-'+id).value/100;over.see[id]=now;$('see-'+id+'out').value=Math.round(100*now)+'%';$('coverSay').textContent=over.see.cloth&&over.pressing?'Одяг втискає тіло до '+Math.round(over.pressing)+' мм':'';dress();if((was>0)!==(now>0)){look();if(id==='cloth')raf||=requestAnimationFrame(settle)}}
 }
 // What the colours say.
 const hue=(mm,k)=>'#'+fatColour(mm,k).getHexString(),scaleOf=(name,from,to,colours)=>'<div class="tones" role="img" aria-label="'+name+': '+from+' … '+to+'"><small>'+name+'</small><i style="background:linear-gradient(90deg,'+colours.join()+')"></i><small>'+from+'</small><small>'+to+'</small></div>'
 const key=document.createElement('div');key.id='tones';$('covers').after(key)
 key.innerHTML='<div data-of="fat">'+scaleOf('Товщина жиру','0 мм','40 мм',[0,5,10,20,30,40].map(mm=>hue(mm,1)))+scaleOf('Пружність жиру','м’який','пружний',[.55,.75,1,1.5,2,2.5].map(k=>hue(40,k)))+'</div>'+
  '<div data-of="holds" class="dots">'+KINDS.map(([name,c],i)=>'<span><b style="background:#'+c.toString(16).padStart(6,'0')+'"></b>'+(i===5?'Фасція':name)+'</span>').join('')+'</div>'
 // The pose.
 for(const [id,[title]] of Object.entries(modes))$('stance').add(new Option(id==='idle'?'Поза скана':title,id))
 const bars=[['moment','Момент руху',0,100,'%'],['arm','Руки вбік',0,100,'°'],['bend','Згин ліктів',0,135,'°'],['breath','Вдих',0,100,'%'],['tension','Напруга м’язів',0,100,'%']]
 for(const [id,name,min,max,unit] of bars){
  const box=document.createElement('div');box.dataset.for=id;box.innerHTML='<div class="row">'+name+'<output id="'+id+'out"></output></div><input type="range" aria-label="'+name+'" id="'+id+'" min="'+min+'" max="'+max+'">';$('poseBars').append(box)
  $(id).oninput=()=>{pose[id]=id==='moment'?$(id).value/100:+$(id).value;$(id+'out').value=$(id).value+unit;drag()}
 }
 function bar(){
  for(const [id,,,,unit] of bars){const v=id==='moment'?Math.round(100*pose.moment):pose[id];$(id).value=v;$(id+'out').value=v+unit}
  const still=pose.mode==='idle';$('stance').value=pose.mode;for(const b of $('poseBars').children)b.hidden=b.dataset.for==='moment'?still||!rate(pose.mode):['arm','bend'].includes(b.dataset.for)&&!still
  if(!playing)$('tapeSay').textContent='';$('play').hidden=!rate(pose.mode);$('play').textContent=playing?'Зупинити':'Рух';$('play').classList.toggle('on',playing)
 }
 $('stance').onchange=()=>{pose.mode=$('stance').value;pose.moment=0;playing=false;bar();look()}
 $('play').onclick=()=>{playing=!playing;last=performance.now();bar();look()}
 $('rest').onclick=()=>{Object.assign(pose,{mode:'stand',moment:0,arm:0,bend:0,breath:0,tension:50});playing=false;bar();look()}
 bar()

 return {
  groups:[bones,inner],
  group,
  /** What a view shows: groups of muscles, or all of them, or bones alone. */
  open({groups=null,muscles=true}={}){
   drive=last3=null
   shown=groups;zone='all';only=false;muscle=bone=-1;layers.muscles=muscles;layers.bones=true;group.visible=true
   view=groups;$('zone').value=groups?'view':'all';if(list.length)fill();if(frame){weave();dye()}tell();dress();speak();body.open();look()
  },
  close(){drive=last3=null;tying=false;ties.clear();$('shellSay').textContent='';group.visible=false;playing=false;bar();clearTimeout(timer)},
  follow(){if(group.visible||worn)body.follow()},
  /** Other clothes: another person wears them. */
  tailor(){clad=''},
  /** Of other stuff. */
  retailor(){clad='';if(group.visible&&!drive)look()},
  /** Whether «Форма» is open, which wants the skin. */
  current:()=>state==='ready'&&body.fits(),
  wear(on){worn=on;if(!on)return;speak();body.open();if(body.made!==fitted)fit()},
  /** «Фізика»: all muscles in the pose of an exercise. skin: the skin at rest. */
  act(o){
   const first=!drive,other=first||drive.skin!==o.skin;drive=o;if(other&&!first){ties.clear();tie=null}
   if(first){playing=false;bar();shown=view=null;zone='all';only=false;muscle=bone=-1;layers.muscles=layers.bones=group.visible=true;if(list.length)fill();if(frame){weave();dye()}dress();speak();body.open()}
   // With the tape of this movement the muscles come from it, and go with the skin to the frame.
   if(o.film&&ties.has(2)){picture(o.film,{level:2});tell();return}
   ask(2)
  },
  /** The whole body at a moment of a movement, as the engine has it; null while that is still being worked out. */
  film({mode,moment=0,tempo=1,tension=50}){
   if(state!=='ready'||!body.fits())return null
   // To stand it has to know what it weighs, and where.
   if(mode==='still'&&weighed!==body.made){if(weighing!==body.made){weighing=body.made;body.later('weights',{weights:true,of:body.made,level:2})}return null}
   const of=named_({mode,tension},0,tempo)
   if(film.of!==of){
    film={of,mode,tempo,tension,frames:[],got:0,count:mode!=='still'&&rate(mode)?FRAMES:1,shot:{},reel:null}
    const kept=tapes.get(of),mine=film;if(kept)unpack(kept).then(r=>{mine.reel=r;changed()}).catch(onward);else onward()
   }
   if(!film.reel)return null
   if(film.at!==moment){play(film.reel,moment,film.shot);film.at=moment}
   return film.shot
  },
  /** The skeleton of formulas inside the body. at: where it goes; f: a frame of film(), or nothing for the resting pose; lit(name): whether that bone is chosen. Returns whether there is one. */
  skeleton(on,at,f,lit){
   const places=f?.places??(resting?.of===body.made+D.sex?resting.places:null);inner.visible=!!(on&&places&&inner.children.length)
   if(!inner.visible)return false
   const k=scale();inner.scale.setScalar(k);inner.position.set(...at.map(x=>x*k));lay_(inner,places)
   inner.children.forEach((m,i)=>m.material=lit(boneNames[i])?hot:plain);return true
  },
  /** ways: three numbers for each point of the skin, the first is how far the muscle under it moves along `out`; glow: 0..1. */
  wave(ways,out,glow){last3=[ways,out,glow];sway()},
  touch(ray){
   const hits=[];if(flesh.visible&&frame)hits.push(...ray.intersectObject(flesh,false).slice(0,1));if(bones.visible)hits.push(...ray.intersectObjects(bones.children.filter(m=>m.visible),false).slice(0,1))
   const h=hits.sort((a,b)=>a.distance-b.distance)[0];if(!h)return
   if(h.object===flesh)pickMuscle(owner.find(([a,b])=>h.faceIndex>=a&&h.faceIndex<b)[2]);else pickBone(h.object.userData.bone)
  },
  bone:()=>boneNames[bone],
  /** Name and place of what is chosen. */
  mark(){
   if(!frame)return null
   if(muscle>=0&&layers.muscles){const {sections:S,rays:R,points:p}=frame,at=3*(muscle*(S*R+2)+(S>>1)*R),v=new T.Vector3();for(let j=0;j<R;j++)v.add(new T.Vector3(p[at+3*j],p[at+3*j+1],p[at+3*j+2]));return {text:label(muscle),at:group.localToWorld(v.divideScalar(R))}}
   const b=bones.children[bone];if(!b||!layers.bones)return null
   b.geometry.computeBoundingSphere();return {text:title(boneNames[bone]),at:group.localToWorld(b.geometry.boundingSphere.center.clone().applyMatrix4(b.matrix))}
  },
  /** For the checks. */
  report:()=>({tape:{taken:taking?.frames.length??0,ready:reel?.of===take(),rolling:!!rolling,kept:[...tapes.values()].map(b=>b.length)},weighs:heavy?heavy.filter((_,i)=>i%4===0).reduce((a,x)=>a+x,0):0,mode:pose.mode,holds:holds.seen.visible,hiddenHolds:holds.hidden.visible,sinews:holds.known.length,flesh:frame?flesh.geometry.attributes.position.array.reduce((a,x)=>a+Math.abs(x),0)/flesh.geometry.attributes.position.array.length:0,covered:{...over.see},press:over.pressing??0,grip:over.grip,ends:frame&&Array.from(frame.ends),acting:!!drive,shown:group.visible,tied:!!tie,moved:tie?flesh.geometry.attributes.position.array.reduce((m,x,i)=>Math.max(m,Math.abs(x-frame.points[i])),0):0,film:{ready:!!film.reel,whole:!!film.reel&&!film.frames,taken:film.got??0},inner:inner.visible,lit,off:tie?tie.part.reduce((s,x)=>s-60*Math.log(x||1e-9),0)/tie.part.length:0,state,still:!body.busy&&!timer&&!playing,why,muscles:list.length,bones:boneNames.length,muscle:list[muscle]?.name,bone:boneNames[bone],length:frame?.lengths[muscle],volume:frame?.volumes[muscle],level:frame?.sections,visible:owner?.length,points:frame?Array.from(frame.points.subarray(0,3000)):[],place:frame?Array.from(frame.places):[]})
 }
}
