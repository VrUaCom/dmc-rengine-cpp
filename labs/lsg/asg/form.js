// Forms that no single muscle or fat layer gives: where the great chest muscle holds on, the female breast, the buttocks.
// All in the space of the usual female mesh (mm, left side); the other mesh has the same vertices.
const P=(id,name,a,b,def,unit,group)=>[id,name,a,b,def,unit,group]
export const formGenes=[
 P('pc_gap','Кріплення до грудини · проміжок',0,40,8,' мм','pec'),
 P('pc_low','Нижній край · нижче',-30,30,0,' мм','pec'),
 P('pc_high','Кріплення до ключиці · вище',-30,25,0,' мм','pec'),
 P('pc_arm','Кріплення до плеча · далі',-25,25,0,' мм','pec'),
 P('pc_full','Повнота: низ − · верх +',-100,100,0,'%','pec'),
 P('b_size','Об’єм',10,220,100,'%','breast'),
 P('b_depth','Виступ уперед',60,140,100,'%','breast'),
 P('b_width','Ширина основи',80,130,100,'%','breast'),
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
// The numbers are the same in src/body_form.cpp.
export const kBreast={x:108,y:1236,wide:80,up:84,low:76,deep:70,front:1,out:20,tilt:0},kGlute={x:97,y:885,wide:100,up:112,low:106,deep:62,front:-1,out:0,tilt:-6}
export function mound(m,x,y,z,o){
 const u=(x-m.x)/m.wide,h=y-m.y,v=h/(h>0?m.up:m.low),r=1-u*u-v*v
 if(r<=0){o[0]=o[1]=o[2]=o[3]=0;return}
 const f=r*Math.sqrt(r)*smooth(2,24,x)*(m.front>0?smooth(-12,22,z):smooth(-62,-105,z)),d=f*m.deep*(1+.35*m.full*Math.max(-1,Math.min(1,v)))
 o[0]=d*Math.sin(m.out*RAD)*Math.cos(m.tilt*RAD);o[1]=d*(Math.sin(m.tilt*RAD)-.45*m.sag);o[2]=m.front*d*Math.cos(m.out*RAD)*Math.cos(m.tilt*RAD);o[3]=d
}
const shaped=(k,D,p,grow)=>({...k,x:k.x+D[p+'gap'],y:k.y+D[p+'lift'],wide:k.wide*D[p+'width']/100*grow,up:k.up*grow*(1+.12*D[p+'top']/100),low:k.low*grow*(1-.12*D[p+'top']/100)+(D[p+'hold']??0),
 out:k.out+D[p+'out']-(p==='b_'?20:0),tilt:k.tilt+(D[p+'tilt']??0),full:D[p+'top']/100,sag:D[p+'sag']/100})
const plain=k=>({...k,full:0,sag:0})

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
 o={glute:standing(v,usual,graph,(x,y,z)=>z<-75&&x>3&&oval(kGlute,x,y)),breast:female?standing(v,usual,graph,(x,y,z)=>z>12&&x>12&&oval(kBreast,x,y)):null}
 kept.set(v,o);return o
}
/** How the muscle lies on the chest, 0..1 and more where it is full: x from the breastbone, y up. */
export function sheet(D,x,y,z){
 const low=1262-D.pc_low+.52*Math.max(0,x-45),high=1398+D.pc_high,end=180+D.pc_arm
 return smooth(D.pc_gap-6,D.pc_gap+16,x)*smooth(low-12,low+18,y)*(1-smooth(high-34,high+8,y))*(1-smooth(end-42,end+8,x))*smooth(-62,-20,z)*(1+.55*D.pc_full/100*Math.max(-1,Math.min(1,(y-1325)/58)))
}
/** Moves of every vertex in mm of the usual body, and how thick the soft tissue of breast and buttock is there. */
export function forms(D,v,usual,graph,female,normals){
 const n=graph.length,way=new Float32Array(3*n),breast=new Float32Array(n),glute=new Float32Array(n),a=[0,0,0,0],b=[0,0,0,0]
 const own=stands(v,usual,graph,female),tall=Math.sqrt(D.b_size/100)*D.b_depth/100,back=D.g_depth/100
 const nowB=shaped(kBreast,D,'b_',Math.sqrt(Math.sqrt(D.b_size/100))),nowG=shaped(kGlute,D,'g_',1),wasB=plain(kBreast),wasG=plain(kGlute)
 const pecs=formGenes.some(([id,,,,def,,g])=>g==='pec'&&D[id]!==def),thick=15*Math.sqrt(D.muscle*D.m_chest)/100
 for(let i=0;i<n;i++){
  const x=Math.abs(usual[3*i]),y=usual[3*i+1],z=usual[3*i+2],s=usual[3*i]<0?-1:1
  if(y>1100&&y<1440&&x<215&&z>-70){
   if(pecs){const g=thick*(sheet(D,x,y,z)-sheet(usualForm,x,y,z));if(g)for(let k=0;k<3;k++)way[3*i+k]+=g*normals[3*i+k]}
   if(female){
    mound(nowB,x,y,z,a);mound(wasB,x,y,z,b);breast[i]=tall*Math.max(a[3],0)
    for(let k=0;k<3;k++)way[3*i+k]+=own.breast[3*i+k]*(tall-1)+tall*(a[k]-b[k])*(k?1:s)
   }
  }else if(y>700&&y<1080&&x<240&&z<-55){
   mound(nowG,x,y,z,a);mound(wasG,x,y,z,b);glute[i]=back*Math.max(a[3],0)
   for(let k=0;k<3;k++)way[3*i+k]+=own.glute[3*i+k]*(back-1)+back*(a[k]-b[k])*(k?1:s)
  }
 }
 return {way,breast,glute}
}
