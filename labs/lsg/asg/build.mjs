import {build} from 'esbuild'
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {createRequire} from 'node:module'
import {dirname,resolve} from 'node:path'
import {fileURLToPath} from 'node:url'
const here=dirname(fileURLToPath(import.meta.url))
const read=p=>readFileSync(resolve(here,p),'utf8')
const license=resolve(dirname(createRequire(import.meta.url).resolve('three')),'../LICENSE')
const {outputFiles:[worker]}=await build({entryPoints:[resolve(here,'engine-worker.js')],bundle:true,minify:true,target:'es2022',write:false})
const {outputFiles:[js]}=await build({define:{'globalThis.ENGINE_WORKER':JSON.stringify(worker.text)},entryPoints:[resolve(here,'main.js')],bundle:true,loader:{'.wasm':'binary','.gz':'binary','.glsl':'text'},target:'es2022',minify:true,write:false})
const html=read('index.html')+'/*\n'+read(license)+'*/\n'+js.text+'</script></html>\n'
const hash=createHash('sha256').update(html).digest('hex')
console.log(hash,' dist/index.html')
if(process.argv.includes('--verify') && hash!==read('release.sha256').split(/\s/)[0]) throw Error('Output differs from the release. Check pinned dependencies and source changes.')
mkdirSync(resolve(here,'dist'),{recursive:true})
writeFileSync(resolve(here,'dist/index.html'),html)
