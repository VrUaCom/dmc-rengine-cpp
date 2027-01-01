// node check-page.mjs   The strand under a finger, in Chromium (needs Playwright; not part of npm test).
import {createRequire} from 'node:module'
import {fileURLToPath} from 'node:url'
import assert from 'node:assert/strict'
const {chromium}=createRequire(import.meta.url)('playwright')
const browser=await chromium.launch({args:['--use-angle=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist']})
const shots=process.env.SHOTS                       // a folder for pictures, when somebody wants to look
async function visit(width,height){
 const context=await browser.newContext({viewport:{width,height},hasTouch:width<500}),page=await context.newPage(),errors=[];page.on('pageerror',e=>errors.push(e.message))
 const open=async()=>{await page.goto('file://'+fileURLToPath(new URL('dist/index.html',import.meta.url)));await page.waitForFunction(()=>window.asgStrand);await page.waitForTimeout(400)}
 await open()
 const ask=(f,a)=>page.evaluate(f,a),gene=()=>ask(()=>asgStrand.gene()),read=id=>ask(id=>asgStrand.read(id),id),code=()=>ask(()=>asgStrand.code()),box=()=>page.locator('#helix').boundingBox()
 const drag=async(dx,dy)=>{const b=await box(),x=b.x+b.width/2,y=b.y+b.height/2;await page.mouse.move(x,y);await page.mouse.down();for(let i=1;i<=6;i++)await page.mouse.move(x+dx*i/6,y+dy*i/6);await page.mouse.up();await page.waitForTimeout(500)}
 // «Форма» shows the skin of the engine, with more points than the scan has.
 const dressed=()=>page.waitForFunction(()=>asgSkin().fine&&asgSkin().fits,null,{timeout:60000});await dressed();assert(await ask(()=>asgSkin().points)>20000)
 // It stands there as people do; as it was scanned only when that is wanted.
 {const stands=on=>page.waitForFunction(on=>asgSkin().stands===on,on,{timeout:60000});await stands(true);await page.uncheck('#natural');await stands(false);await page.check('#natural');await stands(true)}
 const usual=await code(),tall=await ask(()=>asgStrand.height())
 // The suit on the usual body: worn, clear over the mannequin, off; the choice is kept.
 assert.equal(await page.getAttribute('[data-suit=on]','aria-pressed'),'true');assert(await page.isHidden('#gap'))
 {const cloth=()=>ask(()=>asgSkin().cloth),words=()=>page.textContent('#gap');const a=await cloth();assert(a.points>1500&&a.away>15&&a.drawn<.3,'cloth over the body '+JSON.stringify(a));await page.waitForFunction(()=>asgSkin().cloth.calm,null,{timeout:20000})
  await page.click('[data-suit=clear]');assert.match(await words(),/відходить до \d+ мм, розтягнута до \d+%/);await page.click('#render summary');const usually=(await cloth()).away;await page.selectOption('#fabric','loose');await page.waitForFunction(was=>asgSkin().cloth.away>was+5,usually,{timeout:20000});await page.selectOption('#fabric','cotton')
  // The view: an eye 3 m away as a rule, a plan without perspective, and what is kept.
  assert.equal(await ask(()=>asgSkin().far),3000);await page.fill('#look-depth','0');assert.equal(await page.textContent('#look-depthout'),'немає');assert.equal(await ask(()=>asgSkin().far),Infinity);await page.fill('#look-depth','100');await page.fill('#look-light','120');await page.fill('#look-side','40');await page.click('#reset')
  await open();assert.equal(await ask(()=>asgSkin().far),1500);assert.equal(await page.inputValue('#look-light'),'120');await page.click('#render summary');for(const [id,v] of [['depth','50'],['light','100'],['side','0']])await page.fill('#look-'+id,v);await page.click('#render summary')}
 await open();assert.equal(await page.getAttribute('[data-suit=clear]','aria-pressed'),'true');await page.click('[data-suit=off]');assert(await page.isHidden('#gap'));await page.click('[data-suit=on]')
 assert.equal(await gene(),'height');await drag(40,0)
 assert(await read('height')>178);assert(await ask(()=>asgStrand.height())>tall*1.03,'the body follows')
 await page.click('#undo');await page.waitForTimeout(300);assert.equal(await code(),usual);assert(await page.isDisabled('#undo'))
 await drag(0,-60);assert.notEqual(await gene(),'height');assert.equal(await code(),usual,'turning changes nothing')
 await page.click('#chapters button:text-is("Стегна")');await page.waitForTimeout(1200);assert.equal(await gene(),'thigh0')
 const b=await box();await page.mouse.click(b.x+b.width/2,b.y+b.height/2+25);await page.waitForTimeout(500);assert.equal(await gene(),'thigh1')
 await page.focus('#helix');await page.keyboard.press('ArrowUp');await page.waitForTimeout(500);await page.keyboard.press('ArrowRight');assert.equal(await read('thigh0'),101)
 await page.click('#plainGene');assert.equal(await read('thigh0'),100)
 // A ready person comes whole and goes at a step back.
 await page.selectOption('#people',{label:'Атлет'});await page.waitForTimeout(500);assert.equal(await read('m_chest'),180);assert.equal(await page.inputValue('#sex'),'male');assert(await ask(()=>!asgSkin().fine),'no skin of the woman on the man')
 await page.click('#undo');await page.waitForTimeout(500);assert.equal(await code(),usual);assert.equal(await page.inputValue('#sex'),'ada');await dressed()
 // A touch on the shin finds its genes.
 const v=await page.locator('#view canvas').first().boundingBox();let found=false
 for(let y=.72;y<.86&&!found;y+=.03)for(let x=.4;x<.5&&!found;x+=.02){await page.mouse.click(v.x+v.width*x,v.y+v.height*y);await page.waitForTimeout(60);found=await ask(()=>new Promise(r=>setTimeout(()=>r(/^shank/.test(asgStrand.gene())),350)))}
 assert(found,'touching the body turns the strand')
 // Among the muscles the same touch finds the calf or the shin, and its gene can be pulled.
 await page.click('#chapters button:text-is("М’язи")');await page.waitForTimeout(1200);assert.equal(await gene(),'muscle')
 found=false;for(let y=.72;y<.86&&!found;y+=.03)for(let x=.4;x<.5&&!found;x+=.02){await page.mouse.click(v.x+v.width*x,v.y+v.height*y);await page.waitForTimeout(60);found=await ask(()=>new Promise(r=>setTimeout(()=>r(/^m_(calf|shin)$/.test(asgStrand.gene())),350)))}
 assert(found,'touching a muscle turns the strand to it');const lower=await gene();await page.waitForTimeout(600);await drag(30,0);assert(await read(lower)>105);await page.click('#plainGene');assert.equal(await read(lower),100)
 // Fat and skin have chapters of their own.
 for(const [title,id] of [['Жир','fat'],['Шкіра','tight']]){await page.click(`#chapters button:text-is("${title}")`);await page.waitForTimeout(1200);assert.equal(await gene(),id);const before=await read(id);await drag(30,0);assert(await read(id)>before);await page.click('#plainGene')}
 // A type sets its genes together; a push aside shakes the more fat the more, and the picture comes to rest.
 // The face comes near, a ready one changes it, and the usual one brings the old skin back.
 await page.click('#chapters button:text-is("Обличчя")');await page.waitForTimeout(1200);assert.equal(await gene(),'x_skw');await page.click('#types button:text-is("Мужнє")');await page.waitForTimeout(600);assert.equal(await read('x_jaw'),73);if(shots)await page.screenshot({path:shots+'/face-'+width+'.png'})
 await page.click('#types button:text-is("Звичайне")');await page.waitForTimeout(300);assert.equal(await read('x_jaw'),0)
 await page.click('#chapters button:text-is("Сідниці")');await page.waitForTimeout(1200);await page.click('#types button:text-is("Круглі")');await page.waitForTimeout(300);assert.equal(await read('g_depth'),128);await page.click('#types button:text-is("Звичайні")');await page.waitForTimeout(300);assert.equal(await read('g_depth'),100)
 // Ready breasts: each sets its genes and puts the suit on; all fifty codes are whole and different.
 await page.click('[data-suit=off]');await page.click('#chapters button:text-is("Жіночі груди")');await page.waitForTimeout(1200);await page.selectOption('#bust','12');await page.waitForTimeout(500);assert.equal(await page.getAttribute('[data-suit=on]','aria-pressed'),'true')
 await page.click('#bustNext');await page.waitForTimeout(400);assert.equal(await page.inputValue('#bust'),'13');const ready=(await ask(()=>asgStrand.bustCodes())).split('\n\n').map(t=>t.split('\n')[1]);assert.equal(new Set(ready).size,50);assert.equal(ready[13],await code())
 await page.click('#bustNew');await page.waitForTimeout(400);assert.equal(await page.inputValue('#bust'),'0');assert((await ask(()=>asgStrand.bustCodes())).split('\n\n').every((t,i)=>!t.includes(ready[i])),'fifty new ones')
 await page.fill('#code',usual);await page.click('#useCode');await page.waitForTimeout(400);assert.equal(await code(),usual)
 const push=async fat=>{await page.click('#chapters button:text-is("Жир")');await page.waitForTimeout(1200);await page.fill('#geneBar',String(fat));await page.waitForTimeout(700);await page.click('#push button:text-is("Поштовх убік")');await page.waitForTimeout(1500);return +(await page.textContent('#pushSay')).match(/\d+/)[0]}
 const little=await push(5),much=await push(90);assert(little>0&&much>1.3*little,'push '+little+' '+much);await page.click('#plainGene')
 await page.click('#mutate');await page.waitForTimeout(400);const child=await code();assert.notEqual(child,usual)
 await page.fill('#code',child.slice(0,30)+(child[30]==='A'?'C':'A')+child.slice(31));await page.click('#useCode');assert.match(await page.textContent('#codeSay'),/пошкоджений/);assert.equal(await code(),child)
 await page.fill('#code',usual);await page.click('#useCode');await page.waitForTimeout(400);assert.equal(await code(),usual)
 await page.click('#undo');await page.waitForTimeout(400);assert.equal(await code(),child)
 await open();assert.equal(await code(),child,'kept after a restart')
 const cost=await ask(async()=>{const bar=document.getElementById('geneBar'),gaps=[];let last=performance.now(),on=true;const tick=()=>{const t=performance.now();gaps.push(t-last);last=t;if(on)requestAnimationFrame(tick)};requestAnimationFrame(tick);for(let i=0;i<40;i++){bar.value=150+i;bar.oninput();await new Promise(r=>setTimeout(r,40))}on=false;bar.onchange();return [gaps.length,1000*gaps.length/gaps.reduce((a,b)=>a+b)]})
 for(const id of ['#test','#inspect','#genes'])await page.click(id),await page.waitForTimeout(700)
 // Physics: the layer of the muscles is the muscles of the engine; they go with the exercise and the blow of a ball.
 const acts=()=>ask(()=>asgAnatomy());await page.click('#test');await page.waitForTimeout(300);await page.selectOption('#shell','0')
 await page.waitForFunction(()=>asgAnatomy().tied,null,{timeout:40000});let a=await acts();assert.equal(a.visible,742);assert(a.acting&&a.shown);assert(!await ask(()=>asgLayers().shown),'no skin over them');assert(a.off<45,'muscles lie under the skin '+a.off)
 await page.selectOption('#exercise','squat');const p0=(await acts()).points;await page.waitForTimeout(2500);const p1=(await acts()).points;assert(p1.some((x,i)=>Math.abs(x-p0[i])>10),'they move')
 await page.selectOption('#exercise','idle');await page.waitForTimeout(500);{const c=await page.locator('#view canvas').first().boundingBox();await page.mouse.click(c.x+c.width*.5,c.y+c.height*.33)}
 assert(await page.isEnabled('#throw'),'a target on the muscles');await page.click('#throw');await page.waitForFunction(()=>asgAnatomy().moved>.5,null,{timeout:15000,polling:30})
 assert(await ask(()=>{const l=asgLayers();return l.fat.some((f,i)=>l.breast[i]>45&&f>45)}),'the breast is soft tissue')
 await page.selectOption('#shell','2');assert(await ask(()=>!asgAnatomy().shown&&(asgLayers().shown||asgSkin().fine)))
 await page.click('#genes');await page.fill('#code',usual);await page.click('#useCode');await page.waitForTimeout(400);await page.waitForFunction(()=>asgSkin().fits,null,{timeout:20000});await page.click('#test')      // the stock body is there at once
 // The skin of «Фізика» is the body of the engine as well, with all its points, and so is the skeleton in it.
 await page.selectOption('#exercise','walk');await page.waitForFunction(()=>asgSkin().real&&asgSkin().fine,null,{timeout:150000});assert(!await ask(()=>asgAnatomy().film.whole),'it moves before the tape is full');await page.waitForFunction(()=>asgAnatomy().film.whole,null,{timeout:150000});assert.equal(await page.textContent('#skinSay'),'','the tape is ready')
 await page.selectOption('#exercise','chair');await page.waitForFunction(()=>asgSkin().real,null,{timeout:60000});await page.selectOption('#exercise','walk');await page.waitForFunction(()=>asgSkin().real,null,{timeout:60000});await page.check('#xray');await page.waitForTimeout(500);assert(await ask(()=>asgAnatomy().inner&&asgSkin().real));await page.uncheck('#xray');await page.waitForTimeout(300);assert(await ask(()=>!asgAnatomy().inner));await page.click('#genes');assert(await ask(()=>!asgSkin().real))
 // Everything back to the stock DNA, and that can be taken back.
 {await page.click('#mutate');await page.waitForTimeout(400);const mine=await code();assert.notEqual(mine,usual);await page.click('#stock');await page.waitForTimeout(400);assert.equal(await code(),usual);await page.click('#undo');await page.waitForTimeout(400);assert.equal(await code(),mine)}
 // The bodies of the engine: all muscles, one of them with its bones, a pose, and the DNA of the page.
 const body=()=>ask(()=>asgAnatomy()),settled=()=>page.waitForFunction(()=>asgAnatomy().state==='ready'&&asgAnatomy().still&&asgAnatomy().level===14,null,{timeout:40000})
 assert.equal(await ask(()=>document.querySelectorAll('[id]').length-new Set([...document.querySelectorAll('[id]')].map(e=>e.id)).size),0,'every id is one')
 await page.fill('#code',usual);await page.click('#useCode');await page.waitForTimeout(400);await page.click('#inspect');await settled();const first=await body();assert.equal(first.muscles,742);assert.equal(first.visible,742);assert.equal(first.mode,'stand');assert(first.weighs>60&&first.weighs<80)
 // More fat needs no new body, but it weighs, and the stance goes by the weight.
 for(const [fat,ok] of [['60',(w,was)=>w>was+5],['20',(w,was)=>Math.abs(w-was)<.1]]){await page.click('#genes');await ask(()=>asgStrand.go('fat'));await page.waitForTimeout(600);await page.fill('#geneBar',fat);await page.waitForTimeout(300);await ask(()=>asgStrand.go('height'));await page.click('#inspect');await page.waitForTimeout(1500);await settled();const {weighs}=await body();assert(ok(weighs,first.weighs),'fat '+fat+': '+weighs+' kg after '+first.weighs)}
 await page.selectOption('#stance','idle');await settled()
 // What covers the muscles, and the clothes that press it; off again, the flesh is where it was.
 {const set=async(id,v)=>{await page.fill('#see-'+id,v);await page.waitForTimeout(300);await settled()};assert(first.holds&&!first.hiddenHolds&&first.sinews>1000)
  assert(await page.isVisible('#tones [data-of=holds]')&&await page.isHidden('#tones [data-of=fat]'));await set('skin','30');await set('fat','60');assert(await page.isVisible('#tones [data-of=fat]'),'what the colours of fat say');const free=await ask(()=>asgAnatomy().flesh);await set('cloth','50');const b=await body();assert.deepEqual(b.covered,{skin:.3,fat:.6,cloth:.5});assert(b.press>3);assert.notEqual(b.flesh,free,'clothes press the muscles')
  // Fat shows through clear clothes: a yellow body, and not the red of the muscles.
  {await set('fat','100');const [red,all]=await page.evaluate(async d=>{const i=new Image();i.src='data:image/png;base64,'+d;await i.decode();const c=document.createElement('canvas');c.width=i.width;c.height=i.height;const x=c.getContext('2d');x.drawImage(i,0,0);const q=x.getImageData(0,0,c.width,c.height).data;let red=0,all=0;for(let k=0;k<q.length;k+=4)if(q[k]>q[k+2]+12){all++;if(q[k]>q[k+1]*1.7)red++}return [red,all]},(await page.locator('#view').screenshot()).toString('base64'));assert(all>2000&&red<.02*all,'fat lies over the muscles under the clothes: '+red+' of '+all);await set('fat','60')}
  // Off with them: the flesh springs back at once, the print of the clothes fades within seconds.
  await page.fill('#see-cloth','0');const grips=[];for(let k=0;k<5;k++){grips.push((await ask(()=>asgAnatomy().grip)));await page.waitForTimeout(400)}assert(grips[0]<1&&grips.at(-1)<.3&&grips.at(-1)>=0&&grips.some(x=>x>.01),'it lets go little by little '+grips)
  await page.waitForTimeout(5000);await settled();assert(Math.abs((await body()).flesh-free)<.001,'and let them go');await set('skin','0');await set('fat','0')}
 await page.selectOption('#zone','shoulders');assert((await body()).visible<100);await page.selectOption('#oneMuscle',{label:'Дельта, середина · Л'});const delta=await body();assert.equal(delta.muscle,'deltoid middle');assert.match(await page.textContent('#muscleData'),/Плечова/);assert(await page.isVisible('#label'))
 await page.click('#only');assert.equal((await body()).visible,1);await page.fill('#arm','30');await settled();const raised=await body();{const by=(delta.length-raised.length)/(Math.PI/6);assert(by>15&&by<35,'it pulls on a lever of 15 to 35 mm, as in a shoulder, and not '+by.toFixed(1))};assert(Math.abs(raised.volume/delta.volume-1)<.02,'and keeps its volume')
 await page.click('#rest');assert.equal((await body()).mode,'stand');await page.selectOption('#stance','walk');await page.click('#play');const at=await page.inputValue('#moment');await page.waitForFunction(at=>document.getElementById('moment').value!==at,at,{timeout:20000})
 // «Фізика» took this walk before, so it is played at once; another movement is taken anew.
 await page.waitForFunction(()=>asgAnatomy().tape.rolling,null,{timeout:20000});assert.equal(await page.textContent('#tapeSay'),'');await page.selectOption('#stance','march');await page.click('#play');await page.waitForFunction(()=>document.getElementById('tapeSay').textContent,null,{timeout:20000})
 {const tape=async()=>(await body()).tape;assert.match(await page.textContent('#tapeSay'),/Записую рух: \d+ з 24/);await page.waitForFunction(()=>asgAnatomy().tape.rolling&&asgAnatomy().tape.kept.length,null,{timeout:120000});assert.equal(await page.textContent('#tapeSay'),'');assert((await tape()).kept[0]<4e6,'the tape is small')
  const seen=new Set();for(let i=0;i<6;i++){seen.add((await body()).flesh);await page.waitForTimeout(250)}assert(seen.size>4,'the flesh moves from tape')}
 await page.click('#play');await settled()
 // The man has an engine of his own, and it goes back to the woman.
 for(const sex of ['male','ada']){await page.click('#rest');await page.selectOption('#stance','idle');await page.click('#genes');await page.selectOption('#sex',sex);await page.click('#inspect');await settled();await page.selectOption('#zone','shoulders');await page.selectOption('#oneMuscle',{label:'Дельта, середина · Л'});const d=await body();assert.equal(d.muscles,742);assert.equal(Math.abs(d.length/delta.length-1)>.02,sex==='male',sex+' '+d.length+' '+delta.length)}
 for(const n of ['Скелет','Груди','Плече','Спина','М’язи']){await page.click('#nav button:text-is("'+n+'")');await page.waitForTimeout(300)}
 const c=await page.locator('#view canvas').first().boundingBox();found=false;for(let y=.55;y<.75&&!found;y+=.04){await page.mouse.click(c.x+c.width*.46,c.y+c.height*y);found=await ask(()=>!!(asgAnatomy().muscle||asgAnatomy().bone))}assert(found,'a touch finds a muscle or a bone')
 await page.click('#nav button:text-is("Форма")');await page.fill('#geneBar','185');await page.waitForTimeout(500)
 assert(await page.isVisible('#helix'));assert.deepEqual(errors,[])
 console.log(width+'x'+height,'strand holds; while a gene is pulled:',cost[1].toFixed(1),'frames a second in software');await context.close()
}
try{await Promise.all([visit(1200,800),visit(390,780)])}finally{await browser.close()}
