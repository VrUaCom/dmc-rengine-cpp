// node check.mjs [folder for pictures]   The page draws, bends, finds bones under a finger, and WebGL reports no error.
import {createRequire} from 'node:module';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert';
const {chromium} = createRequire(import.meta.url)('playwright');
const out = process.argv[2];
const browser = await chromium.launch({args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist']});
try {
  const page = await browser.newPage({viewport: {width: 900, height: 900}}), errors = [];
  page.on('pageerror', e => errors.push(e.message));
  page.on('console', m => m.type() === 'error' && !/Failed to load resource/.test(m.text()) && errors.push(m.text()));
  await page.goto('file://' + fileURLToPath(new URL('index.html', import.meta.url)), {waitUntil: 'domcontentloaded'});
  await page.waitForFunction(() => window.skeletonView || document.getElementById('bar').hidden, null, {timeout: 60000});
  assert(await page.evaluate(() => !!window.skeletonView), await page.textContent('#stage'));
  const info = await page.evaluate(() => skeletonView.info);
  console.log(JSON.stringify(info));
  assert(info.bones > 250 && info.formulas < info.bones);
  const settle = () => page.waitForFunction(() => new Promise(r => setTimeout(() => r(true), 900)));
  const look = async (id, dist, name) => {
    await page.evaluate(([id, dist]) => { const v = skeletonView, b = v.bones.find(b => b.id === id); v.cam.at = [...b.c]; v.cam.dist = dist; v.touch(); }, [id, dist]);
    await settle();
    if (out) await page.screenshot({path: `${out}/${name}.png`});
    return page.evaluate(() => skeletonView.shown());
  };
  await settle();
  if (out) await page.screenshot({path: `${out}/whole.png`});
  const whole = await page.evaluate(() => skeletonView.shown()), skull = await look('sphen', 700, 'skull'), knee = await look('patL', 420, 'knee');
  console.log('whole', JSON.stringify(whole), 'skull', JSON.stringify(skull), 'knee', JSON.stringify(knee));
  assert(whole.ray === 0 && knee.ray > 3 && knee.mesh === 0);           // far: mesh, near: formula
  assert.equal(await page.evaluate(() => { const v = skeletonView; return v.bones[v.hit(450, 450).who].id; }), 'patL');
  // The mesh and the formula must show the same picture.
  const apart = await page.evaluate(async () => {
    const v = skeletonView, c = document.getElementById('view'), read = async m => { v.setMode(m); await new Promise(r => setTimeout(r, 900)); const k = document.createElement('canvas'); k.width = k.height = 300; const x = k.getContext('2d'); await new Promise(r => requestAnimationFrame(() => { v.touch(); requestAnimationFrame(() => { x.drawImage(c, 0, 0, 300, 300); r(); }); })); return x.getImageData(0, 0, 300, 300).data; };
    const a = await read('ray'), b = await read('mesh'); let sum = 0, lit = 0;
    for (let i = 0; i < a.length; i++) { sum += Math.abs(a[i] - b[i]); lit += a[i]; }
    v.setMode('auto'); return [sum / a.length, lit / a.length];
  });
  console.log('mesh and formula differ by', apart[0].toFixed(2), 'of 255');
  assert(apart[1] > 70 && apart[0] < 4);
  for (const name of await page.locator('#poses button').allTextContents()) {
    await page.click(`#poses button:text-is("${name}")`);
    await page.waitForFunction(() => { const n = document.getElementById('amount'); const same = window.lastBend === n.value; window.lastBend = n.value; return same && (n.value === '1' || n.value === '0'); }, null, {polling: 400, timeout: 30000});
  }
  assert.equal(await page.evaluate(() => skeletonView.error()), 0);
  assert.deepEqual(errors, []);
  const {rows} = await page.evaluate(() => skeletonView.measure(400));
  for (const [n, ms, tri] of rows) console.log(n + ':', ms.toFixed(0), 'ms in software,', Math.round(tri), 'triangles');
} finally { await browser.close(); }
