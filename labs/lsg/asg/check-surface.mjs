// node check-surface.mjs   The formulas of the surface of bones give the same in the shader as in Rust (needs Playwright; not part of npm test).
import {createRequire} from 'node:module'
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'
const {chromium}=createRequire(import.meta.url)('playwright')
const read=p=>readFileSync(new URL('../bones-rs/'+p,import.meta.url),'utf8')
const rows=read('matter.points').trim().split('\n').slice(1).map(l=>l.split(' ').map(Number))
const browser=await chromium.launch({args:['--use-angle=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist']})
try{
 const page=await browser.newPage(),got=await page.evaluate(([formulas,rows])=>{
  const c=document.createElement('canvas');c.width=2;c.height=1;const gl=c.getContext('webgl2');if(!gl.getExtension('EXT_color_buffer_float'))return 'no float pictures'
  const p=gl.createProgram();for(const [t,s] of [[gl.VERTEX_SHADER,'#version 300 es\nvoid main(){gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.);}'],[gl.FRAGMENT_SHADER,'#version 300 es\nprecision highp float;precision highp int;uniform vec3 at;uniform vec2 how;uniform uint seed;out vec4 o;\n'+formulas+
   '\nvoid main(){BoneMatter b=boneMatter(at,vec3(.6,0.,.8),vec3(-.6,0.,-.8),vec3(.36,.48,.8),vec3(0.,1.,0.),how.x,seed,how.y);o=gl_FragCoord.x<1.?vec4(b.tone,b.rough):vec4(b.light,b.deep,boneInside(at,3.,how.x,seed),1.);}']]){
   const h=gl.createShader(t);gl.shaderSource(h,s);gl.compileShader(h);if(!gl.getShaderParameter(h,gl.COMPILE_STATUS))return gl.getShaderInfoLog(h);gl.attachShader(p,h)}
  gl.linkProgram(p);gl.useProgram(p);const t=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,t);gl.texStorage2D(gl.TEXTURE_2D,1,gl.RGBA32F,2,1);gl.bindFramebuffer(gl.FRAMEBUFFER,gl.createFramebuffer());gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0,gl.TEXTURE_2D,t,0);gl.viewport(0,0,2,1)
  const u=n=>gl.getUniformLocation(p,n);return rows.map((r,i)=>{gl.uniform3f(u('at'),r[0],r[1],r[2]);gl.uniform2f(u('how'),r[3],r[4]);gl.uniform1ui(u('seed'),1000+i);gl.drawArrays(gl.TRIANGLES,0,3);const a=new Float32Array(8);gl.readPixels(0,0,2,1,gl.RGBA,gl.FLOAT,a);return [...a].slice(0,7)})
 },[read('matter.glsl'),rows])
 assert(Array.isArray(got),got);assert.equal(got.length,24)
 let worst=0;got.forEach((g,i)=>g.forEach((x,k)=>{const d=Math.abs(x-rows[i][5+k]);worst=Math.max(worst,d);assert(d<.004,`row ${i}, number ${k}: ${x} in the shader, ${rows[i][5+k]} in Rust`)}))
 assert(rows.filter(r=>r[10]>0).length>=1,'no point falls into a room')
 console.log('the shader agrees with Rust at 24 points, worst difference '+worst.toFixed(5))
}finally{await browser.close()}
