// Bundles browser modules, with their JSON data, for the Node checks.
import {build} from 'esbuild'
import {dirname} from 'node:path'
import {fileURLToPath} from 'node:url'
globalThis.localStorage??={}
export async function load(contents){
 const {outputFiles:[code]}=await build({stdin:{contents,resolveDir:dirname(fileURLToPath(import.meta.url))},bundle:true,loader:{'.wasm':'binary'},target:'es2022',platform:'node',format:'esm',write:false})
 return import('data:text/javascript;base64,'+Buffer.from(code.contents).toString('base64'))
}
