import {D} from './dna.js'
import {B} from './shape.js'
import {muscleGroups} from './atlas.js'
import {face,value} from './face.js'
// The genes of the page in the words of the engine. Values outside of what the engine can do are held at its limits.
const bone=(group,axis)=>(B.groups[group]?.[axis]??100)/100,part=(x,y=100)=>x/y
export function wanted(names){
 const out={
  'thigh.length':part(D.legs)*bone('thigh',0),'shank.length':part(D.legs)*bone('shank',0),'upper arm.length':part(D.arms)*bone('upper',0),'forearm.length':part(D.arms)*bone('fore',0),
  'chest.width':part(D.width),'chest.depth':part(D.depth),'pelvis.width':part(D.pelvis),
  'thigh.shaft':part(D.thick),'shank.shaft':part(D.thick),'upper arm.shaft':part(D.thick),'forearm.shaft':part(D.thick),
  muscles:part(D.muscle),fat:part(D.fat,20),definition:Math.max(0,(D.tone-50)/50),'inner fat':part(D.inner),'skin.tension':part(D.tight,50),
  'chest hold.gap':D.pc_gap-8,'chest hold.low':D.pc_low,'chest hold.high':D.pc_high,'chest hold.arm':D.pc_arm,
  'breast.size':part(D.b_size),'breast.depth':part(D.b_depth),'breast.width':part(D.b_width),'breast.gap':D.b_gap,'breast.lift':D.b_lift,'breast.out':D.b_out-20,'breast.tilt':D.b_tilt,'breast.top':part(D.b_top),'breast.sag':part(D.b_sag),'breast.firmness':part(D.b_firm),
  'buttock.depth':part(D.g_depth),'buttock.width':part(D.g_width),'buttock.gap':D.g_gap,'buttock.lift':D.g_lift,'buttock.hold':D.g_hold,'buttock.out':D.g_out,'buttock.top':part(D.g_top),'buttock.sag':part(D.g_sag),'buttock.firmness':part(D.g_firm),
  'fat.softness':part(D.p_fat),'fat.sideways':part(D.p_side),'muscle.stiffness':part(D.p_muscle),'skin.stiffness':part(D.p_skin),damping:part(D.p_damp)}
 for(const [id] of muscleGroups){const g=id.replace('_',' ');out[g+'.muscle']=part(D['m_'+id]);out[g+'.fat']=part(D['f_'+id])}
 for(const g of face)if(D[g.id])out[g.gene]=value(g,D[g.id])
 if(D.sex==='male')for(const name in out)if(name.startsWith('breast.'))delete out[name]
 return Object.entries(out).map(([name,v])=>{const g=names[name];if(!g)throw Error('no gene '+name);return [g.id,Math.min(g.high,Math.max(g.low,v))]})
}
const LONG=['thigh','shank','upper','fore']
/** Does f as if the DNA had only what the engine knows. */
export function known(f){
 const was=[B.groups,B.bones,D.b_diff];B.groups=Object.fromEntries(LONG.filter(k=>B.groups[k]).map(k=>[k,[B.groups[k][0],100,100]]));B.bones={};D.b_diff=0
 try{return f()}finally{[B.groups,B.bones,D.b_diff]=was}
}
/** What of the present DNA the engine has no gene for. */
export function unknown(){
 const out=[],other=Object.entries(B.groups).some(([id,v])=>v.some((x,k)=>x!==100&&!(k===0&&LONG.includes(id))))
 if(other||Object.keys(B.bones).length)out.push('розміри окремих кісток')
 if(D.b_diff)out.push('різницю між грудьми')
 return out
}
