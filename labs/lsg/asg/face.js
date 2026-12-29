// The face: the same map of space and the same numbers as in src/face_form.cpp, in mm of the usual body. check-face.mjs holds the two together.
// A slider goes from −100 to 100: to the least and the most that the gene has in src/living_genome.cpp, 0 is as usual.
const G=(id,name,low,high,usual,gene,unit='')=>({id:'x_'+id,name,low,high,usual,gene,unit})
export const face=[
 G('skw','Ширина черепа',.88,1.12,1,'skull.width'),G('skh','Висота черепа',.85,1.15,1,'skull.height'),G('skd','Довжина потилиці',.85,1.15,1,'skull.depth'),
 G('len','Довжина обличчя',-10,12,0,'face.length'),G('fore','Лоб уперед',-6,6,0,'forehead.depth'),G('brow','Надбрівʼя',-4,6,0,'brow.depth'),
 G('gap','Відстань між очима',-4,5,0,'eye.gap'),G('eye','Розмір очей',.85,1.2,1,'eye.size'),G('tilt','Нахил очей',-8,10,0,'eye.tilt'),
 G('zyg','Ширина вилиць',-6,8,0,'cheekbone.width'),G('cheek','Повнота щік',-6,9,0,'cheek.fullness'),G('jaw','Ширина щелепи',-9,11,0,'jaw.width'),
 G('chw','Ширина підборіддя',.75,1.35,1,'chin.width'),G('chd','Підборіддя вперед',-7,9,0,'chin.depth'),
 G('nl','Довжина носа',-5,7,0,'nose.length'),G('nw','Ширина носа',.75,1.4,1,'nose.width'),G('nd','Виступ носа',-6,8,0,'nose.depth'),G('nb','Горбинка носа',-3,4,0,'nose.bridge'),
 G('mw','Ширина рота',.8,1.25,1,'mouth.width'),G('lu','Верхня губа',-2,4,0,'lip.upper'),G('ll','Нижня губа',-2,4,0,'lip.lower'),G('ld','Губи вперед',-3,5,0,'lip.depth'),
 G('es','Розмір вух',.8,1.25,1,'ear.size'),G('eo','Відстовбурченість вух',-4,9,0,'ear.out')]
export const faceGenes=face.map(g=>[g.id,g.name,-100,100,0,'','face'])
// Faces to begin with. What a face does not name is as usual.
export const faces=[['Звичайне',{}],['Мужнє',{x_jaw:73,x_chw:57,x_chd:44,x_brow:83,x_zyg:38,x_len:-30,x_nw:30,x_mw:60}],['Витончене',{x_jaw:-60,x_chw:-45,x_zyg:35,x_nw:-45,x_nd:-20,x_eye:45,x_lu:35,x_ll:35,x_brow:-60}],
 ['Кругле',{x_len:-60,x_cheek:65,x_jaw:25,x_chd:-30,x_nl:-30,x_eye:25}],['Довге',{x_len:80,x_skw:-45,x_jaw:-30,x_nl:55,x_cheek:-50,x_fore:20}],['Орлиний ніс',{x_nb:90,x_nd:70,x_nl:40,x_nw:-25}],['Широкі вилиці',{x_zyg:95,x_cheek:-35,x_tilt:45,x_nw:20,x_nd:-25}]]
export const value=(g,v)=>g.usual+(v<0?v*(g.usual-g.low):v*(g.high-g.usual))/100
// The middle of the lids, the tip of the nose, the line of the lips, the front of the chin; of the man in the place of male.json.
const at={ada:[[31,1634,32],[0,1599,54],[0,1569,46],[0,1536,34]],male:[[30.2729,1636.675,7.7123],[0,1597.7839,26.7941],[0,1567.8682,18.6197],[0,1534.6056,7.7579]]}
const fade=(a,b,x)=>{const t=Math.min(1,Math.max(0,(x-a)/(b-a)));return t*t*(3-2*t)}
/** D: the genes of the page. Returns how a point goes: move([x,y,z],soft), soft for skin and muscle, else for bone; null for the usual face. */
export function faceMap(D){
 if(face.every(g=>!D[g.id]))return null
 const v=Object.fromEntries(face.map(g=>[g.id.slice(2),value(g,D[g.id])])),[eye,nose,mouth,chin]=at[D.sex]
 return ([X,y,z],soft=true)=>{
  const x=Math.abs(X),edge=chin[1]+.33*Math.max(0,chin[2]-z),head=fade(edge-45,edge+5,y);if(!head)return [X,y,z]
  const bump=([a,b,c],[u,w,d])=>{const r=1-((x-a)/u)**2-((y-b)/w)**2-((z-c)/d)**2;return r>0?r*r*(3-2*r):0}
  const front=fade(nose[2]-120,nose[2]-50,z),ear=nose[2]-125,at_chin=bump([0,chin[1]+4,chin[2]],[36,34,45])
  let dx=(v.skw-1)*x+v.gap*bump([eye[0],eye[1],eye[2]-12],[eye[0],30,55])+v.zyg*bump([60,eye[1]-24,eye[2]-38],[42,34,62])+v.jaw*bump([54,mouth[1]-8,mouth[2]-78],[50,48,75])+(v.chw-1)*x*at_chin
  let dy=(v.skh-1)*Math.max(0,y-eye[1])*fade(eye[1],eye[1]+40,y)-v.len*(1-fade(chin[1],eye[1]-5,y))*front
  let dz=-(v.skd-1)*Math.max(0,ear-z)*fade(0,40,ear-z)+v.fore*bump([0,eye[1]+55,nose[2]-25],[75,45,70])+v.brow*bump([20,eye[1]+19,eye[2]],[42,20,40])+v.chd*at_chin
   +v.nb*bump([0,.55*eye[1]+.45*nose[1],.6*nose[2]+.4*eye[2]],[17,22,32])
  if(soft){
   const lid=bump(eye,[28,24,34]),tip=bump([0,nose[1]+2,nose[2]-6],[34,25,34]),full=.7*v.cheek*bump([48,mouth[1]+12,mouth[2]-40],[38,40,55])
   dx+=(v.eye-1)*(x-eye[0])*lid+(v.nw-1)*x*tip+full+(v.mw-1)*x*bump([0,mouth[1],mouth[2]-5],[48,24,40])
   dy+=(v.eye-1)*(y-eye[1])*lid+Math.tan(v.tilt*Math.PI/180)*(x-eye[0])*lid-v.nl*bump([0,nose[1],nose[2]-4],[32,30,34])
   dz+=v.nd*bump(nose,y>nose[1]?[24,eye[1]-nose[1]+6,36]:[24,21,36])+full
   const line=y-mouth[1],up=v.lu*bump([0,mouth[1]+5,mouth[2]],[30,11,22]),low=v.ll*bump([0,mouth[1]-6,mouth[2]],[28,12,22])
   dz+=up+low+v.ld*bump(mouth,[34,25,30]);dy+=.5*up*fade(0,6,line)-.5*low*fade(0,6,-line)
   const root=[66,eye[1]-18,ear+6],shell=bump([80,root[1],root[2]-6],[30,48,44])*fade(66,73,x)
   dx+=v.eo*shell*fade(70,84,x)+(v.es-1)*(x-root[0])*shell;dy+=(v.es-1)*(y-root[1])*shell;dz+=(v.es-1)*(z-root[2])*shell
  }
  return [X+(X<0?-1:1)*dx*head,y+dy*head,z+dz*head]
 }
}
