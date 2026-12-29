import {D,defaults} from './dna.js'
import {B} from './shape.js'
import {muscleGroups} from './atlas.js'
import {face,value} from './face.js'
// The genes of the page in the words of the engine. Values outside of what the engine can do are held at its limits.
const bone=(group,axis)=>(B.groups[group]?.[axis]??100)/100,part=(x,y=100)=>x/y,shaft=g=>part(D.thick)*Math.sqrt(bone(g,1)*bone(g,2))
export function wanted(names){
 const out={
  'thigh.length':part(D.legs)*bone('thigh',0),'shank.length':part(D.legs)*bone('shank',0),'upper arm.length':part(D.arms)*bone('upper',0),'forearm.length':part(D.arms)*bone('fore',0),
  'loin.length':bone('spine',0),'chest.length':bone('spine',0)*bone('chest',0),'neck.length':bone('spine',0),
  'chest.width':part(D.width)*bone('chest',1),'chest.depth':part(D.depth)*bone('chest',2),'pelvis.width':part(D.pelvis)*bone('pelvis',1),
  'thigh.shaft':shaft('thigh'),'shank.shaft':shaft('shank'),'upper arm.shaft':shaft('upper'),'forearm.shaft':shaft('fore'),
  muscles:part(D.muscle),fat:part(D.fat,20),definition:Math.max(0,(D.tone-50)/50),'inner fat':part(D.inner),'skin.tension':part(D.tight,50),
  'chest hold.gap':D.pc_gap-8,'chest hold.low':D.pc_low,'chest hold.high':D.pc_high,'chest hold.arm':D.pc_arm,
  'breast.size':part(D.b_size),'breast.depth':part(D.b_depth),'breast.width':part(D.b_width),'breast.gap':D.b_gap,'breast.lift':D.b_lift,'breast.out':D.b_out-20,'breast.tilt':D.b_tilt,'breast.top':part(D.b_top),'breast.sag':part(D.b_sag),'breast.difference':part(D.b_diff),'breast.firmness':part(D.b_firm),
  'buttock.depth':part(D.g_depth),'buttock.width':part(D.g_width),'buttock.gap':D.g_gap,'buttock.lift':D.g_lift,'buttock.hold':D.g_hold,'buttock.out':D.g_out,'buttock.top':part(D.g_top),'buttock.sag':part(D.g_sag),'buttock.firmness':part(D.g_firm),
  'fat.softness':part(D.p_fat),'fat.sideways':part(D.p_side),'muscle.stiffness':part(D.p_muscle),'skin.stiffness':part(D.p_skin),damping:part(D.p_damp)}
 for(const [id] of muscleGroups){const g=id.replace('_',' ');out[g+'.muscle']=part(D['m_'+id]);out[g+'.fat']=part(D['f_'+id])}
 for(const g of face)if(D[g.id])out[g.gene]=value(g,D[g.id])
 if(D.sex==='male')for(const name in out)if(name.startsWith('breast.'))delete out[name]
 return Object.entries(out).map(([name,v])=>{const g=names[name];if(!g)throw Error('no gene '+name);return [g.id,Math.min(g.high,Math.max(g.low,v))]})
}
/** The genes of the body that comes ready with the page. */
export function stock(names){
 const was={...D},bones=[B.groups,B.bones];Object.assign(D,defaults,{sex:was.sex});B.groups={};B.bones={}
 try{return wanted(names)}finally{Object.assign(D,was);[B.groups,B.bones]=bones}
}
const LIMBS=['thigh','shank','upper','fore']
// What the engine takes of a group: length, width, depth. A limb has one thickness there, the mean of its width and depth.
const taken=(id,[l,w,d])=>LIMBS.includes(id)?(t=>[l,t,t])(Math.sqrt(w*d)):id==='spine'?[l,100,100]:id==='chest'?[l,w,d]:id==='pelvis'?[100,w,100]:[100,100,100]
/** Does f as if the DNA had only what the engine knows. */
export function known(f){
 const was=[B.groups,B.bones];B.groups=Object.fromEntries(Object.entries(B.groups).map(([k,v])=>[k,taken(k,v)]).filter(([,v])=>v.some(x=>x!==100)));B.bones={}
 try{return f()}finally{[B.groups,B.bones]=was}
}
/** What of the present DNA the engine has no gene for. */
export function unknown(){
 const other=Object.entries(B.groups).some(([id,v])=>taken(id,v).some((x,k)=>Math.abs(x-v[k])>.01))
 return other||Object.keys(B.bones).length?['частину розмірів кісток']:[]
}
