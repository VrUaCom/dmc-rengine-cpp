//! What a bone is made of, as a formula of the place in it: relief, vessel beds, rooms with real depth, colour, and the sponge
//! under the crust. No pictures. The same formulas for a graphics card: matter.glsl, where each step is explained.
use crate::{field::Field, shape::V};

pub fn mixed(mut h: u32) -> u32 { h ^= h >> 15; h = h.wrapping_mul(0x2C9277B5); h ^= h >> 13; h = h.wrapping_mul(0x5F356495); h ^ (h >> 16) }
fn cell(c: [i32; 3], seed: u32) -> u32 {
    mixed((c[0] as u32).wrapping_mul(0x9E3779B1) ^ mixed((c[1] as u32).wrapping_mul(0x85EBCA77) ^ mixed((c[2] as u32).wrapping_mul(0xC2B2AE3D) ^ seed)))
}
fn rnd(h: u32) -> f32 { (h >> 8) as f32 / 16777216. }
fn step(a: f32, b: f32, x: f32) -> f32 { let t = ((x - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) }
fn mix(a: f32, b: f32, t: f32) -> f32 { a + (b - a) * t }
fn each(p: V, f: impl Fn(f32) -> f32) -> V { V(f(p.0), f(p.1), f(p.2)) }
fn times(a: V, b: V) -> V { V(a.0 * b.0, a.1 * b.1, a.2 * b.2) }

/// Turned away from the axes and back, so that no edge of the noise's own grid shows.
fn turned(p: V) -> V { V(0.36 * p.0 - 0.8 * p.1 - 0.48 * p.2, 0.48 * p.0 + 0.6 * p.1 - 0.64 * p.2, 0.8 * p.0 + 0.6 * p.2) }
fn back(p: V) -> V { V(0.36 * p.0 + 0.48 * p.1 + 0.8 * p.2, -0.8 * p.0 + 0.6 * p.1, -0.48 * p.0 - 0.64 * p.1 + 0.6 * p.2) }
/// Smooth noise from 0 to 1 and its slope.
pub fn noise(p: V, seed: u32) -> (f32, V) {
    let f = each(p, f32::floor); let t = p - f; let c = [f.0 as i32, f.1 as i32, f.2 as i32];
    let u = each(t, |t| t * t * t * (t * (t * 6. - 15.) + 10.)); let s = each(t, |t| 30. * t * t * (t * (t - 2.) + 1.));
    let v: [f32; 8] = std::array::from_fn(|i| { let i = i as i32; rnd(cell([c[0] + (i & 1), c[1] + ((i >> 1) & 1), c[2] + (i >> 2)], seed)) });
    let (a, b, d, e) = (v[0], v[1] - v[0], v[2] - v[0], v[4] - v[0]);
    let (k, l, m) = (v[0] - v[1] - v[2] + v[3], v[0] - v[2] - v[4] + v[6], v[0] - v[1] - v[4] + v[5]);
    let n = -v[0] + v[1] + v[2] - v[3] + v[4] - v[5] - v[6] + v[7];
    (a + b * u.0 + d * u.1 + e * u.2 + k * u.0 * u.1 + l * u.1 * u.2 + m * u.2 * u.0 + n * u.0 * u.1 * u.2,
        times(s, V(b + k * u.1 + m * u.2 + n * u.1 * u.2, d + l * u.2 + k * u.0 + n * u.2 * u.0, e + m * u.0 + l * u.1 + n * u.0 * u.1)))
}
/// A round room, one at most in a cell and never across its walls.
fn room(p: V, size: f32, least: f32, most: f32, share: f32, seed: u32) -> Option<(V, f32)> {
    let c = each(p * (1. / size), f32::floor); let h = cell([c.0 as i32, c.1 as i32, c.2 as i32], seed); if rnd(h) >= share { return None }
    let r = least + (most - least) * rnd(mixed(h.wrapping_add(1))).powi(3); let j = |k: u32| rnd(mixed(h.wrapping_add(k))) - 0.5;
    Some(((c + V(0.5, 0.5, 0.5)) * size + V(j(2), j(3), j(4)) * (size - 2. * r), r))
}
pub struct Look { pub at: V, pub n: V, pub tone: V, pub rough: f32, pub light: f32, pub deep: f32 }
/// Which bone it is: its long way, its half length, and a number of its own.
#[derive(Clone, Copy)]
pub struct Bone { pub middle: V, pub axis: V, pub half: f32, pub long: bool, pub seed: u32 }
impl Bone {
    pub fn of(b: &Field) -> Bone {
        let span = [0, 1, 2].map(|i| (b.size[i] as f32 - 5.) * b.cell); let i = (0..3).max_by(|a, c| span[*a].total_cmp(&span[*c])).unwrap();
        let wide = (0..3).filter(|k| *k != i).map(|k| span[k]).fold(0., f32::max);
        Bone { middle: b.middle, axis: b.axes[i], half: span[i] / 2., long: span[i] > 2.6 * wide, seed: b.name.bytes().fold(7, |h, c| mixed(h ^ c as u32)) }
    }
    /// 0 in the middle of a shaft, 1 at a joint or in a flat or short bone.
    pub fn ends(&self, p: V) -> f32 { if self.long { step(0.6, 0.93, (p - self.middle).dot(self.axis).abs() / self.half) } else { 0.7 } }
}
pub fn look(p: V, n: V, v: V, l: V, axis: V, ends: f32, seed: u32, pix: f32) -> Look {
    let seen = |size: f32| 1. - step(0.3, 0.9, pix / size); let squash = |p: V| p + axis * (p.dot(axis) * -0.86); let q = squash(p);
    let w = turned(p);
    let (wide, wide_s) = noise(w * (1. / 9.), seed + 11); let (wear, _) = noise(w * (1. / 23.), seed + 12); let (hold, hold_s) = noise(p * (1. / 2.1), seed + 13);
    let mut g = back(wide_s) * (0.55 / 9.);
    let grip = step(0.5, 0.75, wear) * (0.35 + 0.65 * ends); g = g + hold_s * (0.3 / 2.1 * grip * seen(2.1));
    let k = seen(0.5); let mut fibre = 0.5;
    if k > 0. { let (f, s) = noise(q * 2., seed + 14); fibre = mix(0.5, f, k); g = g + squash(s * 2.) * (0.026 * k * (1. - 0.6 * ends)); }
    let (way, way_s) = noise(w * (1. / 15.) + noise(p * 0.2, seed + 15).1 * 0.09, seed + 16); let way_s = back(way_s); let steep = way_s.len().max(0.25); let off = (way - 0.5) * 15. / steep; let mut bed = 0.;
    let k = seen(0.8) * step(0.45, 0.62, noise(V(w.2, w.0, w.1) * 0.1, seed + 19).0) * step(0.3, 0.55, wear);
    if k > 0. && off.abs() < 0.45 { let x = off / 0.45; let y = 1. - x * x; bed = y * y * k; g = g + way_s * (4. * x * y * 0.17 / 0.45 * k / steep); }
    let mut line = 0.; let k = seen(0.16);
    if k > 0. { let h = hold * 0.12; let (crack, s) = noise(q * (1. / 6.) + V(h, h, h), seed + 17); let x = (crack - 0.5).abs() * 6. / s.len().max(0.3); line = (1. - step(0.02, 0.1, x)) * k * step(0.55, 0.7, noise(p * (1. / 7.), seed + 18).0); }
    let m = (n - (g - n * g.dot(n))).unit();
    let shift = |d: f32| V(d, d, d); let there = |r: Option<(V, f32)>, d: f32| r.map(|(c, r)| (c - shift(d), r));
    let see = [seen(1.), seen(0.45), seen(0.16)];
    let rooms = [room(p, 11., 0.45, 1.5, 0.45, seed + 21), there(room(p + shift(3.1), 2.4, 0.12, 0.75, mix(0.22, 0.85, ends), seed + 22), 3.1), there(room(p - shift(1.7), 0.85, 0.05, 0.24, mix(0.4, 0.9, ends), seed + 23), -1.7)];
    let (mut at, mut wall, mut part) = (p, m, 0f32);
    for turn in 0..2 { for i in 0..3 { if let Some((c, r)) = rooms[i] && see[i] > 0. {
        let d = at - c; let inside = r * r - d.dot(d); if inside <= 0. { continue }
        if turn == 0 { part = part.max(see[i] * ((r - d.len()) / pix.max(0.03)).clamp(0., 1.)); }
        let b = d.dot(v); at = at + v * ((b * b + inside).sqrt() - b); wall = (c - at) * (1. / r);
    } } }
    let deep = (p - at).dot(n).max(0.); let mut lit = 1.;
    if deep > 0. {
        let up = l.dot(n); lit = 0.;
        if up > 0.02 { let o = at + l * (deep / up); for (c, r) in rooms.into_iter().zip(see).filter(|q| q.1 > 0.).filter_map(|q| q.0) { lit = f32::max(lit, step(-0.08, 0.08, (r - (o - c).len()) / r)); } }
    }
    let far = 0.4 * wide + 0.4 * wear + 0.2 * hold; let mut tone = V(0.85, 0.755, 0.585).mix(V(0.93, 0.88, 0.785), step(0.2, 0.75, far));
    tone = tone.mix(V(0.71, 0.55, 0.36), 0.5 * grip * (1. - hold)) * (0.965 + 0.07 * fibre); tone = tone.mix(times(tone, V(0.78, 0.62, 0.52)), 0.55 * bed).mix(V(0.25, 0.17, 0.11), 0.6 * line);
    tone = tone * (1. - 0.10 * ends * (1. - see[1]) - 0.05 * (1. - see[2]));
    let hole = V(0.47, 0.30, 0.19).mix(V(0.20, 0.085, 0.055), (deep / 1.2).clamp(0., 1.));
    Look { at: p.mix(at, part), n: m.mix(wall, if deep >= 1e-4 { part } else { 0. }).unit(), tone: tone.mix(hole, part * (deep / 0.25).clamp(0., 1.)),
        light: mix(1., lit * (1. - 0.3 * deep.clamp(0., 1.)), part), rough: (0.50 + 0.22 * grip + 0.12 * (fibre - 0.5) + 0.3 * part - 0.1 * wear).clamp(0.3, 0.95), deep: deep * part }
}
/// Under the crust: struts and marrow rooms. Below 0 is bone.
pub fn inside(p: V, depth: f32, ends: f32, seed: u32) -> f32 {
    let crust = mix(4.2, 1.1, ends) * (0.8 + 0.4 * noise(p * (1. / 8.), seed + 31).0); if depth < crust { return (-depth).max(depth - crust) }
    let w = |k| noise(p * (1. / 2.7), seed + k).0 - 0.5; let q = (p + V(w(32), w(33), w(34)) * 2.2) * 3.3;
    let g = (q.0.sin() * q.1.cos() + q.1.sin() * q.2.cos() + q.2.sin() * q.0.cos()).abs() - mix(0.62, 0.40, step(0., 6., depth - crust)) * step(0., 1., ends * 1.6 + 0.55 - (depth - crust) * (1. - ends) * 0.35);
    g / (3.3 * 1.5)
}
/// Values at chosen points, for matter.points: the graphics card must give the same.
pub fn table() -> String {
    let mut out = String::from("# x y z | ends pix | tone rough light deep | inside at 3 mm\n");
    for i in 0..24u32 {
        // Every other point lies where a room is open.
        let (p, ends, pix, o) = (0u32..).map(|t| {
            let r = |k: u32| rnd(mixed(mixed(i * 16 + k).wrapping_add(t))); let p = V(r(1) * 200. - 100., r(2) * 1700., r(3) * 200. - 100.); let (ends, pix) = (r(4), 0.02 * 1.3f32.powi(i as i32 % 12));
            (p, ends, pix, look(p, V(0.6, 0., 0.8), V(-0.6, 0., -0.8), V(0.36, 0.48, 0.8), V(0., 1., 0.), ends, 1000 + i, pix))
        }).find(|q| i % 2 == 0 || q.3.deep > 0.05).unwrap();
        out += &format!("{} {} {} {} {} {:.4} {:.4} {:.4} {:.4} {:.4} {:.4} {:.4}\n", p.0, p.1, p.2, ends, pix, o.tone.0, o.tone.1, o.tone.2, o.rough, o.light, o.deep, inside(p, 3., ends, 1000 + i));
    }
    out
}
