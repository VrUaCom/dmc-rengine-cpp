// The workshop for a model of the user's own file: see it, change its build and its pictures, and write the same file back.
import * as T from 'three'
import {open,look,repaint,build,store,limbs,zip} from './mod-file.js'
import {denser,regild} from './mod-build.js'
import {puppet,carry} from './puppet.js'
import {modes,rate} from './motion.js'
const $=id=>document.getElementById(id),MOST=64<<20,LARGEST=2048,FULL={arms:1,legs:1,trunk:1}
export function workshop({scene,changed,aim}){
 const group=new T.Group();group.visible=false;scene.add(group)
 let file=null,source=null,art=[],name='',meshes=[],skins=[],px=[],by={arms:1,legs:1,trunk:1},doll=null,forms=[],mode='rest',moment=0,running=0,last=0
 const say=(t,bad=false)=>{$('modSay').textContent=t;$('modSay').style.color=bad?'#ffb08a':''}
 const drop=()=>{for(const m of meshes){m.geometry.dispose();m.material.dispose()}for(const t of skins)t.dispose();group.clear();meshes=[];skins=[]}
 /** The points as the sliders ask, before any pose; these go into the file. */
 function shape(){return forms=file.models.map(m=>limbs(m.joints)?build(m,by):m.objects.map(o=>o.pos))}
 function place(dt=0){
  const m=doll?.frame(mode,moment,dt);let i=0
  file.models.forEach((f,k)=>f.objects.forEach((o,q)=>{const g=meshes[i++].geometry.attributes,home=forms[k][q]
   if(m&&f.joints.length)carry(o,home,m[k],g.position.array,g.normal.array);else{g.position.array.set(home);g.normal.array.set(o.nor)}
   g.position.needsUpdate=g.normal.needsUpdate=true}))
 }
 function tick(now){if(!file||!running)return;const dt=Math.min(.06,Math.max(.001,(now-last)/1000));last=now;moment=(moment+dt*rate(mode))%1;place(dt);changed();running=requestAnimationFrame(tick)}
 function play(on){cancelAnimationFrame(running);running=0;if(on&&mode!=='rest'){last=performance.now();running=requestAnimationFrame(tick)}$('modPlay').textContent=running?'Стоп':'Рух'}
 function choose(next){mode=next;moment=0;$('modMove').value=mode;place(0);play(mode!=='rest');changed()}
 function paint(i){const {w,h}=art[i];skins[i].dispose();skins[i].image={data:px[i],width:w,height:h};skins[i].needsUpdate=true}
 function show(){const i=+$('modPicture').value,p=art[i],c=$('modLook');if(!p)return;c.width=p.w;c.height=p.h;c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(px[i]),p.w,p.h),0,0)}
 /** Shows a file; with kept, the one that is open already with another mesh, and all else that was chosen. */
 function load(bytes,called,kept=false){
  const next=open(bytes);if(!next.models.some(m=>m.objects.length))throw Error('У моделі немає поверхні')
  const hidden=kept?meshes.map(m=>!m.visible):[],moved=kept&&!!running;play(false);drop();file=next;name=called
  if(!kept){source=bytes;by={...FULL};px=file.pictures.map(p=>look(bytes,p));art=file.pictures.map(({w,h})=>({w,h,changed:false}));$('modDetail').value=1}
  skins=file.pictures.map((p,i)=>{const t=new T.DataTexture(px[i],art[i].w,art[i].h);t.colorSpace=T.SRGBColorSpace;t.wrapS=t.wrapT=T.RepeatWrapping;t.magFilter=T.LinearFilter;t.minFilter=T.LinearMipmapLinearFilter;t.generateMipmaps=true;t.anisotropy=8;t.needsUpdate=true;return t})
  doll=puppet(file);shape();
  file.models.forEach((m,k)=>{const g=new T.Group();group.add(g)
   m.objects.forEach(o=>{
    const geo=new T.BufferGeometry();geo.setAttribute('position',new T.BufferAttribute(o.pos.slice(),3));geo.setAttribute('normal',new T.BufferAttribute(o.nor.slice(),3));geo.setAttribute('uv',new T.BufferAttribute(o.uv,2));geo.setIndex(new T.BufferAttribute(o.tri,1))
    const pic=file.pictures[o.picture],mesh=new T.Mesh(geo,new T.MeshStandardMaterial({map:pic?skins[o.picture]:null,color:pic?0xffffff:0x9fb4c4,roughness:.62,metalness:0,side:T.DoubleSide,alphaTest:pic&&pic.kind!=='DXT1'?.35:0}))
    mesh.frustumCulled=false;mesh.userData.name=(k?'Частина ':'Тіло ')+(k?k+'.':'')+o.object;mesh.visible=!hidden[meshes.length];g.add(mesh);meshes.push(mesh)})})
  group.scale.setScalar(1);group.position.set(0,0,0);group.updateMatrixWorld(true)
  const box=new T.Box3().setFromObject(group.children[0]),k=1780/Math.max(1e-3,box.max.y-box.min.y);group.scale.setScalar(k);group.position.set(0,-box.min.y*k,-75)
  $('modParts').replaceChildren(...meshes.map(m=>{const b=document.createElement('button');b.textContent=m.userData.name;b.className=m.visible?'on':'';b.onclick=()=>{m.visible=!m.visible;b.classList.toggle('on',m.visible);changed()};return b}))
  if(!kept){$('modPicture').value='';listed()}
  $('modBuild').hidden=$('modMove').hidden=$('modPlay').hidden=!doll;for(const id of Object.keys(by)){const v=Math.round(100*by[id]);$('mod-'+id).value=v;$('mod-'+id+'out').value=v+'%'}
  document.body.classList.add('guest');$('modTools').hidden=false;group.visible=true;if(!kept)mode='rest';$('modMove').value=mode;place(0);play(moved);show()
  say(called+': '+meshes.length+' частин, '+Math.round(meshes.reduce((s,m)=>s+m.geometry.index.count/3,0)).toLocaleString('uk')+' трикутників, '+file.models[0].joints.length+' кісток.');if(!kept)aim();changed()
 }
 function listed(){const box=$('modPicture'),at=box.value||0;box.replaceChildren(...file.pictures.map((p,i)=>new Option((i+1)+' · '+art[i].w+'×'+art[i].h+' · '+p.kind,i)));box.value=at}
 const grown=i=>art[i].w!==file.pictures[i].w||art[i].h!==file.pictures[i].h
 const result=()=>{let b=store(file,shape());file.pictures.forEach((p,i)=>{if(art[i].changed&&!grown(i))b=repaint(b,p,px[i])})
  return art.some((_,i)=>grown(i))?regild(b,art.map((a,i)=>grown(i)?{...a,px:px[i]}:null)):b}
 /** Gives a file away: by the app, by the place the page stands in, or by the browser itself. True when it was taken as it is. */
 async function save(bytes,as){
  if(window.Rengine?.save){const f=new FileReader();f.onload=()=>window.Rengine.save(as,f.result.split(',')[1]);f.readAsDataURL(new Blob([bytes]));return 'Оберіть, куди зберегти '+as+'.'}
  if(window.claude?.use){
   const to=await window.claude.use('downloads'),plain=as.endsWith('.png'),name=plain?as:as+'.zip';if(!to)throw Error('Тут зберегти файл не можна.')
   try{await to.save({filename:name,data:plain?bytes:zip(as,bytes)})}catch(e){throw Error(e?.code==='declined'?'Збереження скасовано.':'Не вдалося зберегти: '+(e?.code??'невідома причина'))}
   return plain?'Збережено '+name+'.':'Збережено '+name+'. Розпакуйте його: усередині '+as+'.'}
  const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([bytes]));a.download=as;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000);return 'Збережено '+as+'.'
 }
 for(const [id,title] of [['arms','Обʼєм рук'],['legs','Обʼєм ніг'],['trunk','Обʼєм тулуба']]){
  const d=document.createElement('div');d.innerHTML='<div class="row">'+title+'<output id="mod-'+id+'out">100%</output></div><input type="range" min="80" max="130" value="100" id="mod-'+id+'" aria-label="'+title+'">';$('modBuild').append(d)
  $('mod-'+id).oninput=()=>{by[id]=$('mod-'+id).value/100;$('mod-'+id+'out').value=$('mod-'+id).value+'%';shape();place(0);changed()}}
 $('modFile').onchange=async()=>{const f=$('modFile').files[0];if(!f)return;try{if(f.size>MOST)throw Error('Файл завеликий');load(new Uint8Array(await f.arrayBuffer()),f.name)}catch(e){say(e instanceof RangeError?'Пошкоджений файл':e.message,true)}$('modFile').value=''}
 $('modMove').replaceChildren(new Option('Як у файлі','rest'),...Object.entries(modes).filter(([k])=>k!=='idle').map(([k,[t]])=>new Option(t,k)));$('modMove').onchange=()=>choose($('modMove').value)
 $('modPlay').onclick=()=>running?play(false):mode==='rest'?choose('walk'):play(true)
 $('modDetail').onchange=()=>{try{load(denser(source,+$('modDetail').value),name,true)}catch(e){$('modDetail').value=1;load(source,name,true);say(e.message,true)}}
 $('modPicture').onchange=show
 $('modTake').onclick=()=>$('modLook').toBlob(async b=>{try{say(await save(new Uint8Array(await b.arrayBuffer()),name.replace(/\.\w+$/,'')+'-'+(+$('modPicture').value+1)+'.png'))}catch(e){say(e.message,true)}})
 $('modPut').onclick=()=>$('modPaint').click()
 $('modPaint').onchange=async()=>{const f=$('modPaint').files[0],i=+$('modPicture').value,p=file?.pictures[i];if(!f||!p)return
  try{const pic=await createImageBitmap(f,{premultiplyAlpha:'none',colorSpaceConversion:'none'}),two=v=>2**Math.round(Math.log2(v)),k=Math.max(1,Math.min(two(pic.width/p.w),LARGEST/Math.max(p.w,p.h))),w=p.w*k,h=p.h*k,c=document.createElement('canvas');c.width=w;c.height=h;const x=c.getContext('2d');x.imageSmoothingQuality='high';x.drawImage(pic,0,0,w,h);px[i]=new Uint8Array(x.getImageData(0,0,w,h).data);art[i]={w,h,changed:true};paint(i);listed();show();changed();say('Текстуру '+(i+1)+' замінено, '+w+'×'+h+'.')}catch{say('Не вдалося прочитати зображення.',true)}$('modPaint').value=''}
 $('modSave').onclick=async()=>{try{const b=result();open(b);say(await save(b,name)+' '+(b.length===source.length?'Розмір той самий':'Розмір '+(b.length/1048576).toFixed(1)+' МБ')+'; сховані частини лишаються у файлі.')}catch(e){say(e.message,true)}}
 $('modClose').onclick=()=>{play(false);document.body.classList.remove('guest');drop();file=source=null;group.visible=false;$('modTools').hidden=true;say('');changed()}
 return {get open(){return !!file},
  /** Draws the scene; with a model open, that alone and the lights. */
  draw(go){if(!file)return go();const was=scene.children.filter(o=>o!==group&&!o.isLight&&o.visible&&!o.children.some(c=>c.isLight));const lit=[]
   // The coloured side light of the body would paint the pictures of the model: here it is nearly white and weak.
   scene.traverse(o=>{if(!o.isLight||!o.color)return;const c=o.color.toArray();if(Math.max(...c)-Math.min(...c)>.4&&!o.isHemisphereLight){lit.push([o,o.color.clone(),o.intensity]);o.color.lerp(new T.Color(1,1,1),.85);o.intensity*=.35}})
   for(const o of was)o.visible=false;try{go()}finally{for(const o of was)o.visible=true;for(const [o,c,i] of lit){o.color.copy(c);o.intensity=i}}},
  /** One still moment of a movement, after the chains had the time to settle. */
  still(m,at){play(false);mode=m;$('modMove').value=m;moment=at-1;place(0);for(let i=0;i<60;i++){moment=at-(59-i)/60;moment=(moment%1+1)%1;place(1/60*2)}changed()},
  report:()=>file?{tall:Math.round(new T.Box3().setFromObject(group.children[0],true).getSize(new T.Vector3()).y),parts:meshes.length,pictures:file.pictures.length,joints:file.models.map(m=>m.joints.length),same:(b=>b.length===file.bytes.length&&b.reduce((s,v,i)=>s+(v!==file.bytes[i]),0))(result())}:null}
}
