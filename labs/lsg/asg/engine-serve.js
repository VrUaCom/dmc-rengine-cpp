// Answers the calls of engine.js, one after another. In a worker, or in the page itself where there can be none.
import {start,split} from './engine-core.js'
export function serve(){
 let engine,usual,last=Promise.resolve()
 const own={async start(packed,scan){
   const files=split(new Uint8Array(await new Response(new Blob([packed]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()))
   usual=files.usual;engine=await start({...files,scan})},
  wake(saved){engine.wake(saved??usual)}}
 return (name,args)=>last=last.catch(()=>{}).then(()=>own[name]?own[name](...args):engine[name](...args))
}
