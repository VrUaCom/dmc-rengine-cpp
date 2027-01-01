// The strand as something to hold: up and down turns it, sideways changes the gene in the middle.
import {chain,chapters,read,bases,opposite,isDefault} from './code.js'
const HUE=Object.fromEntries(chapters.map(([id],i)=>[id,i?(i-1)*29+12:172]))
export const colour=(g,l=62,a=1)=>`hsla(${HUE[g.group]},72%,${l}%,${a})`
/** pick(gene): another gene is in the middle; change(gene,value,done): it was pulled sideways. */
export function helix(canvas,{pick,change}){
 const ctx=canvas.getContext('2d'),calm=matchMedia('(prefers-reduced-motion:reduce)').matches,GAP=25,TURN=.44
 let at=0,goal=0,busy=0,last=0,hold=null,chosen=0
 const clamp=i=>Math.max(0,Math.min(chain.length-1,i))
 function draw(){
  const ratio=Math.min(2.5,devicePixelRatio||1),W=canvas.clientWidth,H=canvas.clientHeight;if(!W||!H)return
  if(canvas.width!==Math.round(W*ratio)||canvas.height!==Math.round(H*ratio)){canvas.width=Math.round(W*ratio);canvas.height=Math.round(H*ratio)}
  ctx.setTransform(ratio,0,0,ratio,0,0);ctx.clearRect(0,0,W,H);ctx.lineCap='round'
  const R=Math.min(W*.33,125),cx=W/2,cy=H/2,reach=H/2/GAP+1
  const y=i=>cy+(i-at)*GAP,x=(i,side)=>cx+side*R*Math.cos((i-at)*TURN),depth=(i,side)=>side*Math.sin((i-at)*TURN)
  const fog=i=>Math.max(.12,1-(Math.abs(i-at)/reach)**2)
  const items=[]
  for(let i=Math.max(0,Math.floor(at-reach));i<=Math.min(chain.length-1,Math.ceil(at+reach));i++)items.push({z:0,i})
  // The two strands in short pieces, so that each passes before or behind the rungs.
  const from=Math.max(-.6,at-reach),to=Math.min(chain.length-.4,at+reach)
  for(const side of [-1,1])for(let i=from;i<to;i+=.2)items.push({z:depth(i+.1,side),i,side})
  items.sort((a,b)=>a.z-b.z)
  for(const {z,i,side} of items){
   if(side){
    ctx.strokeStyle=(k=>{const c=side<0?[120,236,222]:[150,186,214],d=[12,28,42];return `rgb(${c.map((v,n)=>Math.round(d[n]+(v-d[n])*k))})`})((.32+.34*(z+1))*fog(i));ctx.lineWidth=2.5+2*(z+1);ctx.lineCap='butt'
    ctx.beginPath();ctx.moveTo(x(i,side),y(i));ctx.lineTo(x(Math.min(i+.21,to),side),y(Math.min(i+.21,to)));ctx.stroke();continue
   }
   const g=chain[i],share=(read(g)-g.min)/(g.max-g.min),near=Math.max(0,1-Math.abs(i-at)),a=x(i,-1),b=x(i,1),Y=y(i),m=a+(b-a)*share,touched=!isDefault(g)
   ctx.globalAlpha=fog(i);ctx.lineWidth=5+4*near;ctx.lineCap='round'
   ctx.strokeStyle=`rgba(96,124,146,${.45+.2*near})`;ctx.beginPath();ctx.moveTo(m,Y);ctx.lineTo(b,Y);ctx.stroke()
   ctx.strokeStyle=colour(g,touched?68:50,touched?1:.75);ctx.beginPath();ctx.moveTo(a,Y);ctx.lineTo(m,Y);ctx.stroke()
   if(near>.02){
    const usual=a+(b-a)*(g.def-g.min)/(g.max-g.min);ctx.fillStyle=`rgba(255,255,255,${.7*near})`;ctx.fillRect(usual-1,Y-10,2,5)
    ctx.fillStyle='#f4fffd';ctx.beginPath();ctx.arc(m,Y,9*near,0,7);ctx.fill();ctx.strokeStyle=colour(g,45);ctx.lineWidth=2;ctx.stroke()
   }
   // The bases stand outside the strands where the rung faces us.
   const wide=Math.cos((i-at)*TURN);if(wide>.72&&W>250){const s=bases(g);ctx.fillStyle=`rgba(190,214,230,${(wide-.6)*2})`;ctx.font=(near>.5?'bold 12px':'11px')+' monospace';ctx.textBaseline='middle';ctx.textAlign='right';ctx.fillText(s,a-9,Y);ctx.textAlign='left';ctx.fillText(opposite(s),b+9,Y)}
   ctx.globalAlpha=1
  }
 }
 function tell(){const i=clamp(Math.round(at));if(i!==chosen){chosen=i;pick(chain[i])}}
 function step(){
  const d=goal-at,now=performance.now(),k=1-.78**(Math.min(200,now-last)*.06);last=now;at=calm||Math.abs(d)<.004?goal:at+d*k;tell();draw();busy=at===goal?0:requestAnimationFrame(step)
 }
 function go(i,quick=false){goal=clamp(i);if(quick||!canvas.clientWidth){cancelAnimationFrame(busy);busy=0;at=goal;tell();draw()}else if(!busy){last=performance.now();busy=requestAnimationFrame(step)}}
 canvas.onpointerdown=e=>{canvas.setPointerCapture(e.pointerId);hold={x:e.clientX,y:e.clientY,at:goal,was:read(chain[chosen]),way:'',id:e.pointerId}}
 canvas.onpointermove=e=>{
  if(!hold||e.pointerId!==hold.id)return
  const dx=e.clientX-hold.x,dy=e.clientY-hold.y
  if(!hold.way&&Math.hypot(dx,dy)>6){hold.way=Math.abs(dx)>Math.abs(dy)?'value':'turn';if(hold.way==='value'){go(chosen,true)}}
  if(hold.way==='turn'){cancelAnimationFrame(busy);busy=0;at=goal=clamp(hold.at-dy/GAP);tell();draw()}
  if(hold.way==='value'){const g=chain[chosen];change(g,hold.was+dx/(2*Math.min(canvas.clientWidth*.33,125))*(g.max-g.min),false)}
 }
 const end=e=>{
  if(!hold||e.pointerId!==hold.id)return
  const {way,x,y}=hold;hold=null
  if(way==='value')change(chain[chosen],read(chain[chosen]),true)
  else if(way==='turn')go(Math.round(at))
  else if(e.type==='pointerup'&&Math.hypot(e.clientX-x,e.clientY-y)<=6)go(Math.round(at+(e.clientY-canvas.getBoundingClientRect().top-canvas.clientHeight/2)/GAP))
 }
 canvas.onpointerup=canvas.onpointercancel=end
 canvas.addEventListener('wheel',e=>{e.preventDefault();go(goal+Math.sign(e.deltaY))},{passive:false})
 canvas.onkeydown=e=>{
  const g=chain[chosen],move={ArrowUp:-1,ArrowDown:1}[e.key],push={ArrowLeft:-1,ArrowRight:1}[e.key]
  if(!move&&!push)return
  e.preventDefault();if(move)go(Math.round(goal)+move);else change(g,read(g)+push,true)
 }
 new ResizeObserver(draw).observe(canvas)
 return {draw,go:(g,quick)=>go(chain.indexOf(g),quick),gene:()=>chain[chosen]}
}
