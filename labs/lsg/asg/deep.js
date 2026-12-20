// Named bilateral paths. Each anchor uses the bone's transported elliptical frame.
// Values are authored prototype coordinates, not scan-derived anatomical landmarks.
export const deep=[]
const add=(zone,name,start,end,r,bend,flat=.78)=>deep.push({zone,name,start,end,r,bend,flat})
const neck='Шия',trunk='Тулуб',pelvis='Таз',arm='Рука',leg='Нога'
add(neck,'Довгий м’яз шиї',['sp15',.5,10],['sp22',.45,25],7,[6,0,9])
add(neck,'Довгий м’яз голови',['sp18',.6,45],['sk',.1,140],8,[10,0,12])
add(neck,'Великий задній прямий голови',['sp22',.4,164],['sk',.19,158],6,[9,0,-13])
add(neck,'Верхній косий голови',['sp23',.6,100],['sk',.24,125],7,[14,0,-11])
add(neck,'Підіймач лопатки',['sp21',.65,120],['sc',.6,40],10,[8,0,-16])
add('Щелепа','Медіальний крилоподібний',['mx',.63,142],['jaw',.13,0],7,[8,0,-7])
add('Щелепа','Латеральний крилоподібний',['mx',.87,138],['jaw',.03,20],6,[8,6,-5])
add(trunk,'Малий грудний',['rib4',.9,5],['sc',.98,0],15,[20,10,37],.39)
add(trunk,'Підключичний',['rib0',.91,60],['cl',.7,30],6,[0,8,2])
add(trunk,'Підлопатковий',['sc',.32,0],['h',.08,35],17,[8,5,21],.45)
add(trunk,'Квадратний м’яз попереку',['ilium',.89,134],['rib11',.5,70],17,[-11,1,-9],.57)
add(trunk,'Поперечний м’яз живота',['ilium',.85,45],['rib7',.96,45],21,[56,0,30],.26)
add(trunk,'Задній нижній зубчастий',['sp4',.2,110],['rib10',.41,98],12,[8,-11,-20],.34)
add(trunk,'Задній верхній зубчастий',['sp17',.72,110],['rib3',.48,125],11,[8,6,-21],.36)
for(let i=0;i<16;i++)add('Хребет','Багатороздільний · '+(i+1),['sp'+i,.15,113],['sp'+(i+3),.65,166],5.5,[9,0,-8])
for(let i=0;i<11;i++)add('Грудна клітка','Внутрішній міжреберний · '+(i+1),['rib'+i,.42,160],['rib'+(i+1),.57,18],8,[1,0,1],.32)
add(arm,'Дзьобо-плечовий',['sc',.97,10],['h',.52,145],8,[-8,4,12])
add(arm,'Ліктьовий',['h',.97,154],['ul',.15,128],7,[12,3,-8])
add(arm,'Супінатор',['ul',.09,97],['rad',.28,30],9,[12,4,4])
add(arm,'Квадратний пронатор',['ul',.88,72],['rad',.96,19],9,[0,0,8],.44)
add(arm,'Глибокий згинач пальців',['ul',.24,14],['mc2',.74,32],11,[0,-9,16])
add(arm,'Довгий згинач великого пальця',['rad',.32,62],['mc0',.85,63],7,[-6,0,14])
for(let i=0;i<4;i++)add('Кисть','Червоподібний кисті · '+(i+1),['mc'+i,.3,30],['mc'+(i+1),.98,15],3,[1,-3,6])
add(pelvis,'Великий поперековий',['sp4',.5,48],['fem',.13,45],17,[12,-10,52])
add(pelvis,'Клубовий',['ilium',.9,28],['fem',.12,47],16,[-22,0,25])
add(pelvis,'Грушоподібний',['sac',.52,115],['fem',.075,145],13,[7,12,-30])
add(pelvis,'Внутрішній затульний',['pub',.55,144],['fem',.09,165],10,[14,-22,-48])
add(pelvis,'Зовнішній затульний',['isch',.61,21],['fem',.11,140],10,[1,4,-21])
add(pelvis,'Квадратний м’яз стегна',['isch',.4,135],['fem',.17,135],9,[0,2,-13],.68)
add(pelvis,'Верхній близнюковий',['isch',.14,155],['fem',.075,162],5,[10,6,-22])
add(pelvis,'Нижній близнюковий',['isch',.27,156],['fem',.125,151],5,[5,6,-23])
add(leg,'Проміжний широкий',['fem',.18,7],['pat',.1,0],19,[0,3,33])
add(leg,'Короткий привідний',['pub',.73,120],['fem',.37,90],14,[-17,0,5])
add(leg,'Гребінний',['pub',.56,20],['fem',.25,85],10,[-7,0,15])
add(leg,'Підколінний',['fem',.93,194],['tib',.15,175],10,[-10,0,-14],.51)
add(leg,'Задній великогомілковий',['tib',.18,139],['mt1',.16,124],12,[3,0,-47])
add(leg,'Довгий згинач пальців стопи',['tib',.24,115],['mt3',.84,89],9,[-7,0,-39])
add(leg,'Довгий згинач великого пальця стопи',['fib',.34,135],['mt1',.9,101],8,[3,-6,-37])
for(let i=1;i<5;i++)add('Стопа','Тильний міжкістковий · '+i,['mt'+i,.13,12],['mt'+(i+1),.93,40],4,[0,5,0])
export function paths(bones,xf,V,size,muscle,pose){
 const routes=[]
 for(let [index,g] of deep.entries())for(let d of [1,-1]){
  const anchor=([key,t,q],moving)=>{
   let b=bones[key+(d>0?'L':'R')]||bones[key]
   if(key==='jaw'&&d>0)t=1-t
   const a=pose&&moving?xf(b,t,d*q*Math.PI/180):b.sample(t,d*q*Math.PI/180)
   return {id:b.id,name:b.name,p:a.p}
  }
  let a=anchor(g.start,true),b=anchor(g.end,true)

  const dist=a.p.distanceTo(b.p)
  const offset=V(g.bend[0]*d,g.bend[1],g.bend[2]).multiplyScalar(size)
  if(pose){
   const matrix=bones[a.id].obj.matrix
   offset.applyMatrix4(matrix).sub(V().setFromMatrixPosition(matrix))
  }
  const via=a.p.clone().lerp(b.p,.5).add(offset)
  const length=a.p.distanceTo(via)+via.distanceTo(b.p)
  const ra=anchor(g.start,false).p,rb=anchor(g.end,false).p
  const restMid=ra.clone().lerp(rb,.5).add(V(g.bend[0]*d,g.bend[1],g.bend[2]).multiplyScalar(size))
  const ref=ra.distanceTo(restMid)+rb.distanceTo(restMid)
  const r=g.r*size*Math.sqrt(muscle*Math.min(2.2,ref/Math.max(1,length)))
  if(!Number.isFinite(r+dist)||dist<.01)throw Error(g.name)
  routes.push({index,g,d,a,b,via,r,length,ref})
 }
 return routes
}
