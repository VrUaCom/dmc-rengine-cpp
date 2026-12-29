import * as T from 'three'
export function renderer(){
 const c=document.createElement('canvas'),gl=c.getContext('webgl2',{alpha:true,antialias:true,preserveDrawingBuffer:true})
 if(gl)return new T.WebGLRenderer({canvas:c,context:gl,alpha:true,antialias:true,preserveDrawingBuffer:true})
 const ctx=c.getContext('2d')
 let img,Z
 return {domElement:c,setPixelRatio(){},setSize(w,h){if(!w||!h)return;c.width=w;c.height=h;img=ctx.createImageData(w,h);Z=new Float32Array(w*h)},
 render(scene,cam){
 if(!img)return
 scene.updateMatrixWorld();cam.updateMatrixWorld()
 const w=c.width,h=c.height,buf=img.data,VP=new T.Matrix4().multiplyMatrices(cam.projectionMatrix,cam.matrixWorldInverse)
 buf.fill(0);Z.fill(10)
 let items=[],lines=[]
 scene.traverseVisible(o=>{if(o.isMesh)items.push(o);if(o.isLine)lines.push(o)})
 items.sort((a,b)=>a.renderOrder-b.renderOrder||b.material.opacity-a.material.opacity)
 for(let o of items){
 let g=o.geometry,mat=o.material,col=mat.color,arr=g.attributes.position.array,idx=g.index?.array,
 m=VP.clone().multiply(o.matrixWorld),n=new T.Matrix3().getNormalMatrix(cam.matrixWorldInverse.clone().multiply(o.matrixWorld)),v=new T.Vector3(),a=new Float32Array(arr.length*2),rgb=new T.Color()
 for(let j=0;j<arr.length;j+=3){
  v.fromArray(arr,j).applyMatrix4(m)
  let k=j*2;a[k]=(v.x+1)*w*.5;a[k+1]=(1-v.y)*h*.5;a[k+2]=v.z
  let L=1
  if(mat.isMeshStandardMaterial&&g.attributes.normal){
   v.fromArray(g.attributes.normal.array,j).applyNormalMatrix(n)
   L=.5+.49*Math.abs(-.45*v.x+.64*v.y+.62*v.z)
  }
  if(mat.vertexColors)rgb.fromArray(g.attributes.color.array,j);else rgb.copy(col)
  rgb.convertLinearToSRGB()
  a[k+3]=rgb.r*255*L;a[k+4]=rgb.g*255*L;a[k+5]=rgb.b*255*L
 }
 let op=mat.opacity
 for(let j=0;j<(idx?idx.length:arr.length/3);j+=3){
 let A=(idx?idx[j]:j)*6,B=(idx?idx[j+1]:j+1)*6,C=(idx?idx[j+2]:j+2)*6
 let x=a[A],y=a[A+1],b=a[B]-x,d=a[B+1]-y,e=a[C]-x,f=a[C+1]-y,det=b*f-d*e
 if(Math.abs(det)<.001)continue
 let x0=Math.max(0,Math.ceil(x+Math.min(0,b,e))),x1=Math.min(w-1,Math.floor(x+Math.max(0,b,e))),y0=Math.max(0,Math.ceil(y+Math.min(0,d,f))),y1=Math.min(h-1,Math.floor(y+Math.max(0,d,f)))
 for(let Y=y0;Y<=y1;Y++)for(let X=x0;X<=x1;X++){
 let u=((X-x)*f-(Y-y)*e)/det,t=((Y-y)*b-(X-x)*d)/det,l=1-u-t
 if(u<0||t<0||l<0)continue
 let z=a[A+2]*l+a[B+2]*u+a[C+2]*t,I=Y*w+X
 if(mat.depthTest&&Z[I]<z)continue
 if(mat.depthWrite)Z[I]=z
 let p=4*I,alpha=op+buf[p+3]/255*(1-op)
 for(let k=0;k<3;k++)buf[p+k]=((a[A+k+3]*l+a[B+k+3]*u+a[C+k+3]*t)*op+buf[p+k]*(alpha-op))/alpha
 buf[p+3]=255*alpha
 }
 }
 }
 ctx.putImageData(img,0,0)
 for(let o of lines){
 let m=VP.clone().multiply(o.matrixWorld),v=new T.Vector3(),p=o.geometry.attributes.position
 ctx.beginPath();ctx.strokeStyle=o.material.color.getStyle()
 for(let i=0;i<p.count;i++){v.fromBufferAttribute(p,i).applyMatrix4(m);ctx.lineTo((v.x+1)*w/2,(1-v.y)*h/2)}ctx.stroke()
 }
 }}
}
