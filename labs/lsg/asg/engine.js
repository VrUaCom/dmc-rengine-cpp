// The body of the C++ engine for the page: it wakes in a worker, follows the genes, and shows the newest pose it is asked for.
import packed from './native/living.gz'
import {serve} from './engine-serve.js'
import {wanted} from './engine-genes.js'
import {D} from './dna.js'

/** One engine. other: the skin of the man, for his body. call(name,...) as in engine-core.js. */
export function hire(scan,other=null,code=globalThis.ENGINE_WORKER){
 let worker=null,next=0,stop=()=>{};const waiting=new Map()
 const ended=new Promise((_,no)=>stop=()=>no(Error('stopped')));ended.catch(()=>{})
 const fail=e=>{for(const [,no] of waiting.values())no(e);waiting.clear()}
 let ask
 try{
  const url=URL.createObjectURL(new Blob([code]));worker=new Worker(url)
  worker.onmessage=({data})=>{const w=waiting.get(data.id);waiting.delete(data.id);data.error===undefined?w[0](data.result):w[1](Error(data.error))}
  worker.onerror=e=>{e.preventDefault?.();fail(Error(e.message||'worker'))}
  ask=(name,args)=>new Promise((yes,no)=>{waiting.set(++next,[yes,no]);worker.postMessage({id:next,name,args})})
 }catch{ask=serve()}
 const ready=ask('start',[packed,{v:scan.v,tri:scan.tri},other])
 return {call:(name,...args)=>Promise.race([ready.then(()=>ask(name,args)),ended]),end(){worker?.terminate();stop()}}
}

/** say(state): 'load', 'ready', 'pack', or 'fail' with words. body(names,bones): a new body. show(frame): a new picture of it. */
export function living(scan,man,{say,body,show}){
 let engine=null,packer=null,genes=null,sex='',made='',busy=false,want=null,ready=false
 const words=e=>{if(e.message!=='stopped')say('fail',e.message)}
 async function anew(){const names=await engine.call('names');body(names,await engine.call('bones',names.bones.length,5),await engine.call('weave'))}
 const one=()=>hire(scan,sex==='male'?man.v:null)
 async function pump(){
  if(busy||!want||!ready)return
  busy=true;const now=want;want=null
  const mine=engine;try{const f=now.sinews?(await mine.call('show',{level:now.level}),await mine.call('sinews')):now.weights?await mine.call('weights'):now.cover?await mine.call('cover'):await mine.call('show',now);if(ready&&mine===engine)show(f,now)}catch(e){words(e)}
  busy=false;pump()
 }
 async function open(){
  if(engine){await follow();return}
  sex=D.sex;say('load');const mine=engine=one()
  try{await mine.call('wake');genes=await engine.call('geneNames');await anew();ready=true;made='';await follow();pump()}catch(e){mine.end();if(engine===mine)engine=null;words(e)}
 }
 /** The body of the present DNA. What only changes sizes is seen at once, the rest is packed by a second engine meanwhile. */
 async function follow(){
  // Another body has other bones, so another engine.
  if(engine&&sex!==D.sex){engine.end();packer?.end();engine=packer=null;ready=false;made='';return open()}
  if(!ready)return
  const list=wanted(genes),key=JSON.stringify(list);if(key===made)return
  made=key;packer?.end();packer=null
  try{
   const left=await engine.call('genes',list);if(made!==key)return
   if(!left){say('ready');return}
   say('pack')
   if(await engine.call('swift')){if(made!==key)return;await engine.call('pack');await anew();say('ready');return}
   if(made!==key)return
   const mine=packer=one()
   await mine.call('plan',list);const saved=await mine.call('grow');mine.end();if(packer!==mine)return
   packer=null;const its=engine;await its.call('wake',saved);if(made!==key||engine!==its)return
   await engine.call('genes',list);await anew();say('ready')
  }catch(e){if(made===key)words(e)}
 }
 /** made: the genes of the body that ask() will show. fits(): whether they are those of the page. */
 return {open,follow,ask(o){want=o;pump()},get made(){return made},fits:()=>!!genes&&sex===D.sex&&JSON.stringify(wanted(genes))===made,get busy(){return busy||!!want}}
}
