import {serve} from './engine-serve.js'
const answer=serve()
const buffers=v=>v instanceof Float32Array||v instanceof Uint32Array||v instanceof Uint8Array?[v.buffer]:Array.isArray(v)||v&&typeof v==='object'?Object.values(v).flatMap(buffers):[]
onmessage=async({data:{id,name,args}})=>{try{const result=await answer(name,args);postMessage({id,result},buffers(result))}catch(e){postMessage({id,error:e.message})}}
