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
  // The middle of the picture is the middle of what the panel leaves free.
  assert.equal(await page.evaluate(() => { const v = skeletonView, free = document.querySelector('footer').offsetHeight - document.getElementById('say').getBoundingClientRect().bottom; return v.bones[v.hit(450, 450 - .5 * free).who].id; }), 'patL');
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
  // A bone in the middle distance is whole: no pixel inside it lets the background through.
  const holes = await page.evaluate(() => {
    const v = skeletonView, b = v.bones.find(b => b.id === 'tibL'), keep = {at: [...v.cam.at], dist: v.cam.dist}, c = document.querySelector('canvas'), w = 553;
    v.setMode('ray'); v.setBend(0); v.cam.at = [b.c[0], b.c[1] + 100, b.c[2]]; v.cam.dist = 1100;
    c.width = c.height = w; v.draw(w, w);
    const flat = document.createElement('canvas'); flat.width = flat.height = w;
    const x = flat.getContext('2d'); x.drawImage(c, 0, 0);
    const px = x.getImageData(0, 0, w, w).data, light = i => px[4 * i] + px[4 * i + 1] + px[4 * i + 2], bone = i => light(i) > 124 + 51 + 36 + 60;
    let dark = 0, all = 0;
    for (let y = 2; y < w - 2; ++y) for (let q = 2; q < w - 2; ++q) { const i = y * w + q; all += bone(i); dark += light(i) < Math.min(light(i - 2), light(i + 2), light(i - 2 * w), light(i + 2 * w)) - 60; }
    Object.assign(v.cam, keep); v.setMode('auto'); return [dark, all];
  });
  console.log('pinholes', holes[0], 'in', holes[1], 'pixels of bone');
  assert(holes[1] > 10000 && holes[0] < 30);
  // Breathing: the breastbone goes up and forwards, the pelvis stays, and the button makes it move.
  const breath = await page.evaluate(() => { const v = skeletonView, at = id => [...v.bones.find(b => b.id === id).c]; v.setBend(0); v.setAir(0); const a = [at('stern'), at('sac')]; v.setAir(1); const b = [at('stern'), at('sac')]; v.setAir(0); return a.map((p, i) => p.map((x, k) => b[i][k] - x)); });
  console.log('breath moves the breastbone', breath[0].map(x => x.toFixed(1)).join(' '));
  assert(breath[0][1] > 8 && breath[0][2] > 4 && Math.hypot(...breath[1]) < .01);
  await page.click('#air button[data-air="1"]'); await page.waitForTimeout(1500);
  assert(await page.evaluate(() => skeletonView.air()) > .05);
  await page.click('#air button[data-air="0"]'); await settle();
  // Proportions: the page must change a bone as the engine does (volumes from tests/bone_shape_tests.cpp), and quickly.
  await page.click('#t-shape');
  await page.click('#poses button:first-child', {force: true, timeout: 1000}).catch(() => {});
  const volume = id => page.evaluate(id => skeletonView.bones.find(b => b.id === id).volume, id);
  const first = await page.evaluate(() => Object.fromEntries(skeletonView.bones.map(b => [b.id, b.volume])));
  for (const [piece, gene, id, want] of [[0, {length: 1.15}, 'femL', 441 / 406], [0, {length: 1, shaft: 1.4}, 'femL', 547 / 406], [1, {length: 1.15, shaft: 1.3}, 'fibL', 60 / 36], [1, {}, 'tibR', 307 / 224],
                                         [2, {length: .85, shaft: .8}, 'hL', 88 / 111], [3, {length: 1.2, shaft: 1.2}, 'radL', 52 / 35]]) {
    const usual = first[id];
    await page.evaluate(([p, g]) => skeletonView.change(p, g), [piece, gene]);
    await settle();
    const now = await volume(id) / usual, cost = await page.evaluate(() => skeletonView.cost());
    console.log(id, JSON.stringify(gene), 'volume', now.toFixed(3), 'engine', want.toFixed(3), `${cost[0].toFixed(0)} ms while moving, ${cost[1].toFixed(0)} ms at rest`);
    assert(Math.abs(now / want - 1) < .03);
  }
  if (out) { await page.evaluate(() => { const v = skeletonView; v.cam.dist = 4950; v.touch(); }); await settle(); await page.screenshot({path: `${out}/shape.png`}); }
  await page.click('#reset'); await settle();
  // The trunk: in a lunge every bone must stand where the engine puts it (tests/bone_shape_tests.cpp, "place", build 3).
  const ready = () => page.waitForFunction(() => !skeletonView.waiting(), null, {polling: 100, timeout: 60000});
  const places = () => page.evaluate(() => Object.fromEntries(skeletonView.bones.map(b => { const c = b.corner.map(x => -x / b.cell), m = b.m; return [b.id, [0, 1, 2].map(i => m[i] * c[0] + m[4 + i] * c[1] + m[8 + i] * c[2] + m[12 + i])]; })));
  await ready(); await page.evaluate(() => skeletonView.setPose(4)); await page.evaluate(() => skeletonView.setBend(1));
  const before = await places();
  await page.evaluate(() => skeletonView.change(4, {loin: 1.12, chest: 1.12, neck: 1.12, wide: 1.15, deep: 1.12, hips: 1.1})); await ready();
  const after = await places(); let most = 0;
  for (const [id, ...want] of [['sphen', -0.3, 1688.9, 70.0], ['stern', 0.1, 1342.5, 75.0], ['scR', -113.6, 1402.7, -68.3], ['f11L', 313.6, 877.1, 70.6], ['mc3R', -329.1, 915.0, 20.4], ['patL', 161.8, 930.5, 333.7], ['calcR', -215.1, 497.8, -636.8], ['sp18', -0.5, 1540.8, -3.1], ['iliumR', -76.9, 952.4, -81.3]])
    { const off = after[id].map((x, i) => x - want[i]); if (Math.hypot(...off) > 1) console.log(id, off.map(x => x.toFixed(2)).join(' ')); most = Math.max(most, Math.hypot(...off)); }
  console.log('trunk: at most', most.toFixed(2), 'mm from the engine;', (await page.evaluate(() => skeletonView.cost())).map(x => x.toFixed(0) + ' ms').join(' while moving, '), 'at rest');
  assert(most < 1);
  if (out) { await settle(); await page.screenshot({path: `${out}/trunk.png`}); }
  // Two pieces changed one after the other: neither is lost, and all goes back.
  await page.evaluate(() => { skeletonView.change(4, {loin: .9, chest: 1, neck: 1, wide: 1, deep: 1, hips: 1}); }); await page.waitForTimeout(400);
  await page.evaluate(() => skeletonView.change(0, {length: 1.1})); await ready();
  assert(await volume('sp3') < .97 * first.sp3 && await volume('femL') > 1.03 * first.femL);
  await page.click('#reset'); await ready();
  const back = await places();
  assert(Object.keys(before).every(id => Math.hypot(...back[id].map((x, i) => x - before[id][i])) < .01));
  assert.equal(await volume('sp3'), first.sp3);
  await page.evaluate(() => skeletonView.setBend(0)); await settle();
  assert(Math.abs(await volume('femL') / 405600 - 1) < .02);
  assert.equal(await page.evaluate(() => skeletonView.error()), 0);
  assert.deepEqual(errors, []);
  const {rows} = await page.evaluate(() => skeletonView.measure(400));
  for (const [n, ms, tri] of rows) console.log(n + ':', ms.toFixed(0), 'ms in software,', Math.round(tri), 'triangles');
} finally { await browser.close(); }
