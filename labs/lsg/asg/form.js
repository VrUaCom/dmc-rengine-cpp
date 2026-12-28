// Forms that no single muscle or fat layer gives: where the great chest muscle holds on, the female breast, the buttocks.
// All in the space of the usual female mesh (mm, left side); the other mesh has the same vertices.
const P=(id,name,a,b,def,unit,group)=>[id,name,a,b,def,unit,group]
export const formGenes=[
 P('pc_gap','Кріплення до грудини · проміжок',0,40,8,' мм','pec'),
 P('pc_low','Нижній край · нижче',-30,30,0,' мм','pec'),
 P('pc_high','Кріплення до ключиці · вище',-30,25,0,' мм','pec'),
 P('pc_arm','Кріплення до плеча · далі',-25,25,0,' мм','pec'),
 P('pc_full','Повнота: низ − · верх +',-100,100,0,'%','pec'),
 P('b_size','Об’єм',2,250,100,'%','breast'),
 P('b_diff','Різниця: ліва більша − · права +',-60,60,0,'%','breast'),
 P('b_depth','Виступ уперед',50,170,100,'%','breast'),
 P('b_width','Ширина основи',70,140,100,'%','breast'),
 P('b_gap','Відстань між грудьми',-15,30,0,' мм','breast'),
 P('b_lift','Висота розміщення',-35,35,0,' мм','breast'),
 P('b_out','Напрям убік',0,45,20,'°','breast'),
 P('b_tilt','Напрям угору',-30,30,0,'°','breast'),
 P('b_top','Повнота: низ − · верх +',-100,100,0,'%','breast'),
 P('b_sag','Обвисання',0,100,0,'%','breast'),
 P('b_firm','Щільність',40,250,100,'%','breast'),
 P('g_depth','Виступ назад',50,160,100,'%','glutes'),
 P('g_width','Ширина основи',80,125,100,'%','glutes'),
 P('g_gap','Відстань від середини',-15,25,0,' мм','glutes'),
 P('g_lift','Висота розміщення',-35,35,0,' мм','glutes'),
 P('g_hold','Кріплення до стегна · нижче',-30,30,0,' мм','glutes'),
 P('g_out','Напрям убік',-20,35,0,'°','glutes'),
 P('g_top','Повнота: низ − · верх +',-100,100,0,'%','glutes'),
 P('g_sag','Обвисання',0,100,0,'%','glutes'),
 P('g_firm','Щільність',40,250,100,'%','glutes'),
 P('p_fat','М’якість жиру',30,250,100,'%','physics'),
 P('p_side','Бокова рухливість жиру',30,250,100,'%','physics'),
 P('p_muscle','Пружність м’язів',40,250,100,'%','physics'),
 P('p_skin','Пружність шкіри',30,250,100,'%','physics'),
 P('p_damp','Затухання коливань',40,250,100,'%','physics')]
// Types to begin with. What a type does not name is as usual.
export const types={
 pec:[['Звичайний',{}],['Щільно до середини',{pc_gap:1,pc_full:15}],['Широкий проміжок',{pc_gap:30}],['Квадратний',{pc_low:16,pc_arm:12,pc_full:-20}],['Високий',{pc_low:-20,pc_high:14,pc_full:60}],['Округлий низ',{pc_low:10,pc_full:-75}]],
 breast:[['Звичайні',{}],['Малі',{b_size:45,b_firm:140}],['Круглі',{b_top:70,b_width:108,b_firm:130}],['Краплеподібні',{b_top:-55,b_sag:25}],['Конічні',{b_width:84,b_depth:120,b_firm:130}],['Широкі',{b_width:125,b_depth:80}],['Розведені',{b_gap:22,b_out:38}],['Важкі',{b_size:165,b_sag:70,b_firm:70}]],
 glutes:[['Звичайні',{}],['Круглі',{g_depth:128,g_top:20,g_firm:125}],['Високі',{g_lift:20,g_top:70,g_hold:-15,g_firm:140}],['Серце',{g_top:-60,g_width:112,g_out:15,g_hold:10}],['Квадратні',{g_width:115,g_depth:78,g_hold:15}],['Плоскі',{g_depth:58}],['М’які',{g_sag:65,g_firm:60,g_top:-30}]]}
export const usualForm=Object.fromEntries(formGenes.map(g=>[g[0],g[4]]))
const smooth=(a,b,x)=>{const t=Math.min(1,Math.max(0,(x-a)/(b-a)));return t*t*(3-2*t)}
const RAD=Math.PI/180

// A mound on the wall of the body: a base with its own upper and lower height, a top that looks some way, weight that draws it down.
// The numbers of the buttock are the same in src/body_form.cpp.
export const kGlute={x:97,y:885,wide:100,up:112,low:106,deep:62,front:-1,out:0,tilt:-6}
export function mound(m,x,y,z,o){
 const u=(x-m.x)/m.wide,h=y-m.y,v=h/(h>0?m.up:m.low),r=1-u*u-v*v
 if(r<=0){o[0]=o[1]=o[2]=o[3]=0;return}
 const f=r*Math.sqrt(r)*smooth(2,24,x)*smooth(-62,-105,z),d=f*m.deep*(1+.35*m.full*Math.max(-1,Math.min(1,v)))
 o[0]=d*Math.sin(m.out*RAD)*Math.cos(m.tilt*RAD);o[1]=d*(Math.sin(m.tilt*RAD)-.45*m.sag);o[2]=m.front*d*Math.cos(m.out*RAD)*Math.cos(m.tilt*RAD);o[3]=d
}
const shaped=(k,D,p,grow)=>({...k,x:k.x+D[p+'gap'],y:k.y+D[p+'lift'],wide:k.wide*D[p+'width']/100*grow,up:k.up*grow*(1+.12*D[p+'top']/100),low:k.low*grow*(1-.12*D[p+'top']/100)+(D[p+'hold']??0),
 out:k.out+D[p+'out'],tilt:k.tilt+(D[p+'tilt']??0),full:D[p+'top']/100,sag:D[p+'sag']/100})
const plain=k=>({...k,full:0,sag:0})

// The breast is a formula of its own on the wall of the chest, which is the scan without its breasts. Its volume is what the gene
// says, whatever the other genes do: a wider base lies flatter, one that stands out further has a smaller base.
export const kBreast={x:88,y:1268,wide:78,up:96,low:86,out:20,volume:1200}      // mm, left side; cm3 of one breast of the scan
/** The breast of these genes. Asked with a point of the wall, gives its way in o[0..2] and how thick it is in o[3]. */
export function bust(D){
 const k=kBreast,size=D.b_size/100,d=D.b_depth/100,w=D.b_width/100,top=D.b_top/100,sag=D.b_sag/100
 // A small breast is wide and flat, a great one stands out: the base grows slower than the volume.
 const grow=size**.21*d**-.4,W=k.wide*grow*w,U=k.up*size**.1*d**-.4*w**-.3*(1+.1*top+.1*sag),L=k.low*grow*w**-.3*(1-.1*top),X=k.x+D.b_gap,Y=k.y+D.b_lift
 const above=Math.max(.7,1.6-.75*top+.5*sag),below=Math.max(.6,.95+.45*top-.2*sag)
 const rise=(x,y)=>{
  const u=(x-X)/W,h=y-Y,v=h/(h>0?U:L),r=u*u+v*v;if(r>=1)return 0
  const lean=.5+.5*v/Math.sqrt(r+1e-4)
  return (1-r)**(below+(above-below)*lean)*smooth(1,20,x)
 }
 const step=4;let sum=0;for(let x=2;x<X+W;x+=step)for(let y=Y-L;y<Y+U;y+=step)sum+=rise(x,y)*step*step
 const out=D.b_out*RAD,tilt=D.b_tilt*RAD,ahead=Math.cos(out)*Math.cos(tilt),deep=Math.min(170,k.volume*1000*size/(sum*Math.max(.6,ahead)))
 // Its own weight draws it down, the greater the more.
 const down=.42*size**.6+.6*sag
 return (x,y,o)=>{const h=rise(x,y)*deep;o[0]=h*Math.sin(out)*Math.cos(tilt);o[1]=h*(Math.sin(tilt)-down);o[2]=h*ahead;o[3]=h}
}
export const bustVolume=D=>Math.round(kBreast.volume*D.b_size/1000)*10      // cm3
// What stands out over the wall of the body: the surface less a sheet stretched across the edge of the place.
function standing(v,usual,graph,inside){
 const n=graph.length,own=new Float32Array(3*n),ids=[];for(let i=0;i<n;i++)if(inside(Math.abs(usual[3*i]),usual[3*i+1],usual[3*i+2]))ids.push(i)
 const w=Float64Array.from(v)
 for(let pass=0;pass<500;pass++)for(const i of ids){const near=graph[i];for(let k=0;k<3;k++){let s=0;for(const j of near)s+=w[3*j+k];w[3*i+k]+=1.7*(s/near.length-w[3*i+k])}}
 for(const i of ids)for(let k=0;k<3;k++)own[3*i+k]=v[3*i+k]-w[3*i+k]
 return own
}
const kept=new WeakMap()
function stands(v,usual,graph,female){
 let o=kept.get(v);if(o)return o
 const oval=(k,x,y)=>((x-k.x)/k.wide)**2+((y-k.y)/(y>k.y?k.up:k.low))**2<1
 o={glute:standing(v,usual,graph,(x,y,z)=>z<-75&&x>3&&oval(kGlute,x,y)),breast:female?standing(v,usual,graph,(x,y,z)=>z>-15&&x>5&&oval({x:108,y:1240,wide:104,up:158,low:96},x,y)):null}
 kept.set(v,o);return o
}
/** The wall of the body: the scan without its breasts. The muscle of the chest lies on it, and is the same for everybody. */
export function walled(v,usual,graph,female){
 if(!female)return v
 const o=stands(v,usual,graph,true).breast;return Float32Array.from(v,(x,i)=>x-o[i])
}
/** How the muscle lies on the chest, 0..1 and more where it is full: x from the breastbone, y up. */
export function sheet(D,x,y,z){
 const low=1262-D.pc_low+.52*Math.max(0,x-45),high=1398+D.pc_high,end=180+D.pc_arm
 return smooth(D.pc_gap-6,D.pc_gap+16,x)*smooth(low-12,low+18,y)*(1-smooth(high-34,high+8,y))*(1-smooth(end-42,end+8,x))*smooth(-62,-20,z)*(1+.55*D.pc_full/100*Math.max(-1,Math.min(1,(y-1325)/58)))
}
/** The skin with its breasts made anew, all else grows from it; and how thick they are. The usual breast is the scan itself,
 *  the first steps away from it lead over to the formula. */
export function busted(D,v,usual,graph,female,tri){
 const breast=new Float32Array(graph.length);if(!female)return {aim:v,breast}
 const o=stands(v,usual,graph,female).breast,aim=Float32Array.from(v),a=[0,0,0,0],[left,right]=[-1,1].map(s=>bust({...D,b_size:D.b_size*(1+s*D.b_diff/200)}))
 const away=formGenes.reduce((s,[id,,lo,hi,def,,g])=>s+(g==='breast'&&id!=='b_firm'?Math.abs(D[id]-def)/(hi-lo):0),0),fresh=smooth(0,.12,away)
 // What is laid on the curved wall and drawn down holds another volume than on a table: it is measured and set right.
 const fit=[1,1],own=[left,right]
 if(fresh)for(const side of [0,1]){
  const want=kBreast.volume*1000*D.b_size/100*(1+(side?1:-1)*D.b_diff/200),at=new Map(),place=(i,f)=>{const p=at.get(i),j=3*i;return p?p.wall.map((w,k)=>w+f*p.way[k]):[usual[j],usual[j+1],usual[j+2]]},faces=[]
  for(let i=0;i<graph.length;i++){const j=3*i;if(usual[j]<0!==!!side||!(usual[j+1]>1100&&usual[j+1]<1440&&Math.abs(usual[j])<215&&usual[j+2]>-70))continue
   const wall=[0,1,2].map(k=>usual[j+k]-o[j+k]),on=smooth(-55,-15,wall[2]);own[side](Math.abs(wall[0]),wall[1],a);at.set(i,{wall,way:[(side?-1:1)*on*a[0],on*a[1],on*a[2]]})}
  for(let f=0;f<tri.length;f+=3)if(at.has(tri[f])||at.has(tri[f+1])||at.has(tri[f+2]))faces.push(f)
  const holds=q=>{let s=0;for(const f of faces){const [A,B,C]=[0,1,2].map(e=>place(tri[f+e],q));s+=A[0]*(B[1]*C[2]-B[2]*C[1])+A[1]*(B[2]*C[0]-B[0]*C[2])+A[2]*(B[0]*C[1]-B[1]*C[0])}return s/6}
  const none=holds(0);for(let round=0;round<5;round++)fit[side]=Math.min(1.8,Math.max(.4,fit[side]*(want/Math.max(want*.2,holds(fit[side])-none))**.9))
 }
 for(let i=0,j=0;i<graph.length;i++,j+=3){
  const y=usual[j+1];if(!(y>1100&&y<1440&&Math.abs(usual[j])<215&&usual[j+2]>-70))continue
  const wx=usual[j]-o[j],on=smooth(-55,-15,usual[j+2]-o[j+2]),was=Math.hypot(o[j],o[j+1],o[j+2]);(usual[j]<0?right:left)(Math.abs(wx),y-o[j+1],a);for(let k=0;k<4;k++)a[k]*=fit[usual[j]<0?1:0]
  breast[i]=was+fresh*(on*a[3]-was);if(fresh)for(let k=0;k<3;k++)aim[j+k]+=fresh*(on*a[k]*(k||usual[j]>=0?1:-1)-o[j+k])
 }
 return {aim,breast}
}
/** Moves of every vertex in mm of the usual body, and how thick the soft tissue of the buttock is there. */
export function forms(D,v,usual,graph,female,normals){
 const n=graph.length,way=new Float32Array(3*n),glute=new Float32Array(n),a=[0,0,0,0],b=[0,0,0,0]
 const own=stands(v,usual,graph,female),back=D.g_depth/100
 const nowG=shaped(kGlute,D,'g_',1),wasG=plain(kGlute)
 const pecs=formGenes.some(([id,,,,def,,g])=>g==='pec'&&D[id]!==def),thick=15*Math.sqrt(D.muscle*D.m_chest)/100
 for(let i=0;i<n;i++){
  const x=Math.abs(usual[3*i]),y=usual[3*i+1],z=usual[3*i+2],s=usual[3*i]<0?-1:1
  if(y>1100&&y<1440&&x<215&&z>-70){
   if(pecs){const g=thick*(sheet(D,x,y,z)-sheet(usualForm,x,y,z));if(g)for(let k=0;k<3;k++)way[3*i+k]+=g*normals[3*i+k]}
  }else if(y>700&&y<1080&&x<240&&z<-55){
   mound(nowG,x,y,z,a);mound(wasG,x,y,z,b);glute[i]=back*Math.max(a[3],0)
   for(let k=0;k<3;k++)way[3*i+k]+=own.glute[3*i+k]*(back-1)+back*(a[k]-b[k])*(k?1:s)
  }
 }
 return {way,glute}
}
