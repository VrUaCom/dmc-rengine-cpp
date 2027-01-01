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
 bones(out)
 for(const g of face)if(D[g.id])out[g.gene]=value(g,D[g.id])
 if(D.sex==='male')for(const name in out)if(name.startsWith('breast.'))delete out[name]
 return Object.entries(out).map(([name,v])=>{const g=names[name];if(!g)throw Error('no gene '+name);return [g.id,Math.min(g.high,Math.max(g.low,v))]}).sort((a,b)=>a[0]-b[0])
}
/** The genes of the body that comes ready with the page. */
export function stock(names){
 const was={...D},bones=[B.groups,B.bones];Object.assign(D,defaults,{sex:was.sex});B.groups={};B.bones={}
 try{return wanted(names)}finally{Object.assign(D,was);[B.groups,B.bones]=bones}
}
// The bones of the page: groups and single ones, in percent. The engine has a gene for each, left and right alike.
const LIMBS={thigh:'fem',shank:'tib',upper:'h',fore:'ul'},AXES=['length','width','depth'],WHOLE={skull:'head',jaw:'lower jaw',girdle:'girdle',hand:'hand',foot:'foot'}
// Discs and the bone of the tongue are only to be seen in the scan: the engine does not have them.
const absent=id=>/^(disc|hyoid)/.test(id)
function bones(out){
 const own=id=>(B.bones[id]??[100,100,100]).map(x=>x/100),group=id=>[0,1,2].map(k=>bone(id,k)),put=(id,v,from=0)=>{for(let k=from;k<3;k++)if(v[k]!==1)out['bone '+id+'.'+AXES[k]]=v[k]}
 for(const id in B.bones)if(!absent(id)&&!/^(fem|tib|h|ul|ilium|pat|fib|rad|sp\d+)$/.test(id))put(id,own(id))
 // The spine is as wide and deep as its group says, each vertebra by its own; its length is that of loin, chest and neck.
 const spine=group('spine');for(let i=0;i<24;i++){const v=own('sp'+i);put('sp'+i,[v[0],v[1]*spine[1],v[2]*spine[2]])}
 // A limb: the shaft takes the mean of width and depth, and the bone itself is as much flatter as they differ.
 for(const [name,id] of Object.entries(LIMBS)){const g=group(name),v=own(id),flat=Math.sqrt(g[1]/g[2]);if(id!=='ul')out[(name==='upper'?'upper arm':name)+'.length']*=v[0];put(id,[1,v[1]*flat,v[2]/flat],1)
  const by={tib:'fib',ul:'rad'}[id];if(by){const b=own(by);put(by,[b[0],b[1]*flat,b[2]/flat])}}
 const cap=own('pat'),thigh=group('thigh');put('pat',cap.map((x,k)=>x*thigh[k]))
 const hip=own('ilium');out['pelvis.width']*=hip[1];out['pelvis.length']=bone('pelvis',0)*hip[0];out['pelvis.depth']=bone('pelvis',2)*hip[2]
 for(const [id,name] of Object.entries(WHOLE))group(id).forEach((x,k)=>{out[name+'.'+AXES[k]]=x})
}
