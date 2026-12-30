//! Spine, ribs, breast bone, hip bone and shoulder blade, written by hand like the limbs.
use crate::{body::Joints, limbs::Named, shape::{Frame, Solid, V}};
const O: V = V(0., 0., 0.);
const UP: V = V(0., 1., 0.);
const FRONT: V = V(0., 0., 1.);
const ACROSS: V = V(1., 0., 0.);

/// A smooth curve through points; `t` from 0 at the first to 1 at the last, by length.
pub struct Curve(Vec<(V, f32)>);
impl Curve {
    pub fn through(p: &[V]) -> Curve {
        let get = |i: isize| p[i.clamp(0, p.len() as isize - 1) as usize]; let mut out: Vec<(V, f32)> = vec![]; let mut sum = 0.;
        for i in 0..p.len() - 1 { for s in 0..=16 {
            if s == 0 && i > 0 { continue }
            let t = s as f32 / 16.; let [a, b, c, d] = [-1, 0, 1, 2].map(|j| get(i as isize + j));
            let q = b + ((c - a) + ((a * 2. - b * 5. + c * 4. - d) + ((b - c) * 3. + d - a) * t) * t) * (0.5 * t);
            if let Some((last, _)) = out.last() { sum += (q - *last).len(); }
            out.push((q, sum));
        } }
        for q in &mut out { q.1 /= sum; }
        Curve(out)
    }
    pub fn at(&self, t: f32) -> V {
        let i = self.0.partition_point(|q| q.1 < t).clamp(1, self.0.len() - 1); let (a, b) = (self.0[i - 1], self.0[i]);
        a.0.mix(b.0, ((t - a.1) / (b.1 - a.1).max(1e-9)).clamp(-0.2, 1.2))
    }
    pub fn way(&self, t: f32) -> V { (self.at((t + 0.01).min(1.)) - self.at((t - 0.01).max(0.))).unit() }
}

/// Points with radii along a smooth curve through the given ones.
fn smooth(p: &[(V, f32)], many: usize) -> Vec<(V, f32)> {
    let c = Curve::through(&p.iter().map(|q| q.0).collect::<Vec<_>>()); let mut mark = vec![0f32]; for w in p.windows(2) { mark.push(mark[mark.len() - 1] + (w[1].0 - w[0].0).len()); }
    let all = mark[mark.len() - 1];
    (0..many).map(|i| { let t = i as f32 / (many - 1) as f32; let k = mark.partition_point(|m| *m < t * all).clamp(1, p.len() - 1); let s = ((t * all - mark[k - 1]) / (mark[k] - mark[k - 1])).clamp(0., 1.);
        (c.at(t), p[k - 1].1 + (p[k].1 - p[k - 1].1) * s) }).collect()
}

/// What the trunk is built on: the line through the middles of the vertebral bodies and the space inside the chest.
pub struct Trunk { spine: Curve, nape: f32, tall: f32, pub wide: f32 }
/// Heights of the bodies with their discs as shares of the free spine, from the fifth lumbar up to the axis.
const LEVELS: [f32; 24] = [0.053, 0.053, 0.0525, 0.0515, 0.0505, 0.0505, 0.0485, 0.047, 0.0465, 0.046, 0.0455, 0.045, 0.044, 0.0425, 0.041, 0.039, 0.037, 0.031, 0.0285, 0.0275, 0.0275, 0.0275, 0.0335, 0.028];

impl Trunk {
    pub fn of(j: &Joints) -> Result<Trunk, String> {
        let (hip, head) = (j.at("l-upper-leg")?, j.at("head")?);
        // Curves of a standing person: hollow at the loin and the neck, round at the chest, all inside the flesh of the back.
        let back = |y: f32| j.back(y).ok_or(format!("no back at height {y}"));
        let base = hip.1 + 0.137 * (head.1 - hip.1); let tall = head.1 - base;
        let mut p = vec![];
        for (t, deep) in [(0.0, 0.146), (0.09, 0.142), (0.2, 0.128), (0.33, 0.1), (0.48, 0.096), (0.62, 0.111), (0.74, 0.134), (0.84, 0.122)] {
            let y = base + t * tall; p.push(V(0., y, back(y)? + deep * tall));
        }
        // The neck climbs from the chest to the skull, which rests on it under the ear.
        let last = p[p.len() - 1]; let top = V(0., head.1 + 0.012 * tall, head.2 - 0.004 * tall);
        p.push(last.mix(top, 0.5) - FRONT * (0.001 * tall)); p.push(top);
        let spine = Curve::through(&p);
        // The notch between the collar bones lies in front of the disc under the second vertebra of the chest. Necks differ in
        // length far more than chests, so the first vertebra of the chest is found from there, and the neck takes the rest.
        let notch = j.at("l-clavicle")?.1 + 0.075 * tall; let (mut a, mut b) = (0.5, 1.);
        for _ in 0..24 { let m = 0.5 * (a + b); if spine.at(m).1 < notch { a = m } else { b = m } }
        Ok(Trunk { spine, nape: a, tall, wide: hip.0 })
    }
    fn level(&self, n: usize) -> (f32, f32) {
        let (part, from, room) = if n < 17 { (0..17, 0., self.nape) } else { (17..24, self.nape, 1. - self.nape) };
        let k = room / LEVELS[part.clone()].iter().sum::<f32>(); let below: f32 = LEVELS[part.start..n].iter().sum(); (from + (below + LEVELS[n] / 2.) * k, LEVELS[n] * k)
    }
    /// Frame of a vertebra: middle of its body, `up` along the spine; one unit is its height with the disc.
    pub fn vertebra(&self, n: usize) -> Frame {
        let (t, share) = self.level(n); let way = self.spine.way(t); let at = self.spine.at(t);
        let long = (self.spine.at(t + share / 2.) - self.spine.at(t - share / 2.)).len();
        Frame::along(at, at - way * long, FRONT)
    }
    pub fn tall(&self) -> f32 { self.tall }
}

/// One vertebra. `n` counts from the fifth lumbar: 0-4 loin, 5-16 chest (T12..T1), 17-23 neck (C7..C1). Sizes in shares of `tall`.
fn vertebra(t: &Trunk, n: usize) -> Solid {
    let f = t.vertebra(n); let k = t.tall / f.unit * if n >= 17 { 1.2 } else { 1.06 };                 // from shares of the trunk to shares of this bone
    let h = 0.4; let m = |x: f32, y: f32, z: f32| V(x * k, y, z * k); let r = |x: f32| x * k;
    let chest = n.wrapping_sub(5) as f32 / 11.; let s = Solid::new(f);
    if n < 5 {
        let u = n as f32 / 4.; let (w, d) = (0.046 - 0.005 * u, 0.0305 - 0.001 * u);
        body(s, w, d, h, k)
            .rod(&[(m(0.0185, 0.17, -0.026), r(0.009)), (m(0.021, 0.14, -0.047), r(0.0095))], UP, 1.25, r(0.008))
            .rod(&[(m(-0.0185, 0.17, -0.026), r(0.009)), (m(-0.021, 0.14, -0.047), r(0.0095))], UP, 1.25, r(0.008))
            .rod(&[(m(0.021, 0.12, -0.049), r(0.009)), (m(0.013, -0.1, -0.06), r(0.0085)), (m(0., -0.12, -0.067), r(0.008))], FRONT, 0.7, r(0.008))
            .rod(&[(m(-0.021, 0.12, -0.049), r(0.009)), (m(-0.013, -0.1, -0.06), r(0.0085)), (m(0., -0.12, -0.067), r(0.008))], FRONT, 0.7, r(0.008))
            .block(m(0., -0.16, -0.084), V(r(0.0058), 0.3, r(0.0235)), V(-8., 0., 0.), 0.9, r(0.012))
            .rod(&[(m(0.022, 0.1, -0.046), r(0.0095)), (m(0.044 - 0.004 * u, 0.14, -0.051), r(0.0078)), (m(0.0655 - 0.01 * u, 0.22, -0.056), r(0.0072))], FRONT, 0.7, r(0.008))
            .rod(&[(m(-0.022, 0.1, -0.046), r(0.0095)), (m(-0.044 + 0.004 * u, 0.14, -0.051), r(0.0078)), (m(-0.0655 + 0.01 * u, 0.22, -0.056), r(0.0072))], FRONT, 0.7, r(0.008))
            .pair(m(0.0265 - 0.003 * u, 0.46, -0.055), V(r(0.0085), 0.2, r(0.0095)), 14., r(0.008))
            .pair(m(0.0195 - 0.003 * u, -0.42, -0.063), V(r(0.008), 0.22, r(0.0085)), -10., r(0.008))
            .hollow(m(0., 0.05, -0.043), V(r(0.0185), 1.2, r(0.0135)), O, r(0.003))
    } else if n < 17 {
        // Going up the bodies grow narrower and deeper, the tips slope down most in the middle.
        let w = 0.037 - 0.0125 * (1. - (1. - chest).powi(2)) + 0.004 * (chest - 0.8).max(0.) * 5.; let d = 0.029 - 0.0095 * chest;
        let slope = (std::f32::consts::PI * (chest * 0.9 + 0.08)).sin(); let reach = 0.043 + 0.012 * chest;
        let tip = m(0., -0.3 - 0.85 * slope, -0.071 + 0.006 * chest);
        body(s, w, d, h, k)
            .rod(&[(m(0.0145, 0.2, -0.021), r(0.0068)), (m(0.017, 0.16, -0.041), r(0.0075))], UP, 1.2, r(0.007))
            .rod(&[(m(-0.0145, 0.2, -0.021), r(0.0068)), (m(-0.017, 0.16, -0.041), r(0.0075))], UP, 1.2, r(0.007))
            .rod(&[(m(0.016, 0.14, -0.044), r(0.0085)), (m(0.007, -0.05, -0.054), r(0.009)), (m(0., -0.14, -0.059), r(0.008))], FRONT, 0.6, r(0.006))
            .rod(&[(m(-0.016, 0.14, -0.044), r(0.0085)), (m(-0.007, -0.05, -0.054), r(0.009)), (m(0., -0.14, -0.059), r(0.008))], FRONT, 0.6, r(0.006))
            .rod(&[(m(0., -0.1, -0.053), r(0.0125)), (m(0., -0.2 - 0.4 * slope, -0.0625), r(0.0112)), (tip, r(0.0078))], ACROSS, 0.38, r(0.01))
            .rod(&[(m(0.018, 0.14, -0.043), r(0.0085)), (m(0.034, 0.2, -0.055), r(0.0082)), (m(reach - 0.002, 0.27, -0.063), r(0.0085))], FRONT, 0.75, r(0.007))
            .rod(&[(m(-0.018, 0.14, -0.043), r(0.0085)), (m(-0.034, 0.2, -0.055), r(0.0082)), (m(0.002 - reach, 0.27, -0.063), r(0.0085))], FRONT, 0.75, r(0.007))
            .pair(m(0.0145, 0.42, -0.044), V(r(0.0068), 0.2, r(0.0042)), 0., r(0.006))
            .pair(m(0.0125, -0.36, -0.05), V(r(0.0068), 0.2, r(0.0042)), 0., r(0.006))
            .hollow(m(0., 0.05, -0.0345), V(r(0.0125), 1.2, r(0.0118)), O, r(0.003))
    } else if n < 22 {
        let u = (n - 17) as f32 / 4.; let last = if n == 17 { 1. } else { 0. };
        let mut s = body(s, 0.0225 - 0.003 * u, 0.0135, h, k)
            .pair(m(0.0185 - 0.002 * u, 0.36, -0.002), V(r(0.0045), 0.2, r(0.0085)), 0., r(0.006));
        for q in [1., -1.] {
            s = s.rod(&[(m(q * 0.017, 0.06, -0.01), r(0.0052)), (m(q * 0.0255, 0.04, -0.019), r(0.0085)), (m(q * 0.0245, 0.02, -0.027), r(0.0092))], UP, 1., r(0.006))
                .rod(&[(m(q * 0.023, 0.04, -0.028), r(0.0092)), (m(q * 0.011, -0.02, -0.042), r(0.0098)), (m(0., -0.05, -0.047), r(0.01))], FRONT, 0.6, r(0.006))
                .rod(&[(m(q * 0.021, 0.0, -0.006), r(0.0055)), (m(q * (0.031 + 0.006 * last), -0.04, -0.009 - 0.01 * last), r(0.0062))], UP, 1., r(0.007))
                .rod(&[(m(0., -0.02, -0.046), r(0.0095)), (m(q * (0.0045 - 0.004 * last), -0.45 - 0.2 * last, -0.057 - 0.01 * last - 0.004 * (1. - u)), r(0.0075))], ACROSS, 0.55, r(0.006));
        }
        // the hole beside the body, for the vessel to the head
        s.hollow(m(0., 0.05, -0.0255), V(r(0.0155), 1.4, r(0.0108)), O, r(0.003))
            .hollow(m(0.0245, 0., -0.0095), V(r(0.0034), 1.2, r(0.0034)), O, r(0.001)).hollow(m(-0.0245, 0., -0.0095), V(r(0.0034), 1.2, r(0.0034)), O, r(0.001))
    } else if n == 22 {
        // the axis: a tooth above its body, on which the head turns
        let mut s = body(s, 0.019, 0.0135, h, k).rod(&[(m(0., 0.3, 0.), r(0.0092)), (m(0., 0.75, 0.0015), r(0.0088)), (m(0., 1.32, 0.0), r(0.0072))], UP, 1., r(0.006));
        for q in [1., -1.] {
            s = s.ball(m(q * 0.0205, 0.3, -0.004), V(r(0.0125), 0.2, r(0.0115)), V(0., 0., -q * 16.), r(0.008))
                .rod(&[(m(q * 0.023, 0.06, -0.01), r(0.0065)), (m(q * 0.034, -0.12, -0.014), r(0.0052))], UP, 1., r(0.006))
                .rod(&[(m(q * 0.022, 0.1, -0.017), r(0.0085)), (m(q * 0.014, 0.0, -0.04), r(0.0085)), (m(0., 0., -0.049), r(0.0105)), (m(q * 0.006, -0.2, -0.057), r(0.0075))], FRONT, 0.8, r(0.006));
        }
        s.hollow(m(0., 0.05, -0.0265), V(r(0.0155), 1.6, r(0.0115)), O, r(0.003))
    } else {
        // the atlas: a ring with two cups for the skull
        let mut s = s;
        for q in [1., -1.] {
            s = s.ball(m(q * 0.0255, 0., -0.004), V(r(0.0115), 0.34, r(0.0165)), V(0., q * 22., 0.), r(0.006))
                .rod(&[(m(0., -0.02, 0.0125), r(0.0062)), (m(q * 0.013, -0.02, 0.0105), r(0.005)), (m(q * 0.023, 0., 0.004), r(0.006))], UP, 1.2, r(0.005))
                .rod(&[(m(0., 0., -0.0475), r(0.0055)), (m(q * 0.016, 0., -0.041), r(0.0048)), (m(q * 0.026, 0., -0.018), r(0.006))], UP, 1., r(0.005))
                .rod(&[(m(q * 0.03, 0., -0.008), r(0.0075)), (m(q * 0.05, -0.04, -0.012), r(0.0068))], UP, 1., r(0.007));
        }
        s.hollow(m(0.0265, 0.52, -0.004), V(r(0.0105), 0.3, r(0.016)), V(0., 0., -14.), r(0.002)).hollow(m(-0.0265, 0.52, -0.004), V(r(0.0105), 0.3, r(0.016)), V(0., 0., 14.), r(0.002))
            .hollow(m(0.039, 0., -0.0085), V(r(0.0034), 1.2, r(0.0034)), O, r(0.001)).hollow(m(-0.039, 0., -0.0085), V(r(0.0034), 1.2, r(0.0034)), O, r(0.001))
    }
}
/// The drum of a vertebra: two rims and a waist, a little hollow behind.
fn body(s: Solid, w: f32, d: f32, h: f32, k: f32) -> Solid {
    let (w, d) = (w * k * 0.92, d * k * 0.8); let e = 0.07;
    s.drum(V(0., 0., -0.05 * d), V(w * 1.06, h, d * 1.06), e, 0.15)
}

fn sacrum(t: &Trunk) -> Solid {
    let top = t.vertebra(0); let start = top.point(V(0., -0.84, -0.08)); let k = t.tall;
    // It leans back under the last lumbar, then curls forward to the tail.
    let f = Frame { at: start, side: ACROSS, up: V(0., 0.80, 0.6).unit(), front: ACROSS.cross(V(0., 0.80, 0.6).unit()), unit: k, turn: 0., near: 1., far: 1., low: 1. };
    let mut s = Solid::new(f)
        .ball(V(0., -0.012, 0.004), V(0.042, 0.024, 0.025), O, 0.02)
        .rod(&[(V(0., -0.02, -0.006), 0.058), (V(0., -0.07, -0.026), 0.054), (V(0., -0.125, -0.03), 0.04), (V(0., -0.17, -0.014), 0.02)], FRONT, 0.33, 0.02)
        .plate(&[[V(-0.088, -0.03, -0.016), V(0., -0.03, -0.018), V(0.088, -0.03, -0.016)], [V(-0.08, -0.08, -0.03), V(0., -0.08, -0.033), V(0.08, -0.08, -0.03)], [V(-0.05, -0.13, -0.032), V(0., -0.13, -0.036), V(0.05, -0.13, -0.032)], [V(-0.018, -0.17, -0.014), V(0., -0.17, -0.016), V(0.018, -0.17, -0.014)]], 0.012, 0.02)
        .rod(&[(V(0., -0.18, -0.008), 0.0125), (V(0., -0.2, 0.004), 0.0095), (V(0., -0.215, 0.019), 0.0065)], FRONT, 0.7, 0.008);
    for q in [1., -1.] {
        // the wings stay broad down to the third piece, where the hip bones let go of them
        s = s.ball(V(q * 0.066, -0.03, -0.012), V(0.042, 0.032, 0.022), V(0., q * 18., q * -8.), 0.03)
            .rod(&[(V(q * 0.09, -0.042, -0.022), 0.018), (V(q * 0.082, -0.08, -0.032), 0.018), (V(q * 0.063, -0.116, -0.034), 0.0155), (V(q * 0.04, -0.15, -0.024), 0.012), (V(q * 0.012, -0.176, -0.01), 0.009)], FRONT, 0.85, 0.02)
            .rod(&[(V(q * 0.026, 0.006, -0.036), 0.008), (V(q * 0.027, 0.028, -0.038), 0.009)], FRONT, 0.7, 0.01);
        for i in 0..4 {
            let g = i as f32; let y = -0.045 - 0.031 * g; let x = q * (0.031 - 0.0035 * g);
            s = s.hollow(V(x, y, 0.004 - 0.006 * g), V(0.0125 - 0.0012 * g, 0.0118 - 0.001 * g, 0.036), O, 0.002).hollow(V(x * 1.04, y, -0.056 + 0.004 * g), V(0.006, 0.0056, 0.03), O, 0.005)
                .ball(V(x * 1.7, y + 0.014, -0.046 + 0.002 * g), V(0.005, 0.008, 0.006), O, 0.01);
        }
    }
    for i in 0..4 { s = s.ball(V(0., -0.022 - 0.031 * i as f32, -0.046 + 0.002 * i as f32), V(0.0045, 0.012, 0.012 - 0.0015 * i as f32), O, 0.008); }
    s
}

/// A rib runs out and back from the spine, turns at its angle, goes round the chest and down to the front.
fn rib(t: &Trunk, j: &Joints, n: usize) -> Result<(Solid, V), String> {
    let v = t.vertebra(16 - n); let k = t.tall;
    let head = v.at + v.side * (0.02 * k) + v.up * (0.32 * v.unit) - v.front * (0.016 * k);
    let knob = v.at + v.side * (0.05 * k) + v.up * (0.12 * v.unit) - v.front * ([0.034, 0.042].get(n).copied().unwrap_or(0.054) * k);
    // The chest is an egg. Its half-width and depth come from the body itself, less the flesh over the ribs.
    let drop = [0.105, 0.135, 0.133, 0.14, 0.158, 0.16, 0.166, 0.175, 0.2, 0.23, 0.32, 0.385][n] * k;
    let wide = [0.1, 0.148, 0.167, 0.18, 0.192, 0.198, 0.206, 0.207, 0.21, 0.208, 0.177, 0.145][n] * k;
    let deep = [0.135, 0.196, 0.238, 0.275, 0.297, 0.318, 0.306, 0.291, 0.255, 0.22, 0.219, 0.105][n] * k;
    let end = [2.5, 2.7, 2.76, 2.76, 2.66, 2.62, 2.5, 2.32, 2.14, 1.95, 1.5, 1.0][n];
    // Its angle lies behind the tip of the vertebra, the more the lower the rib; there the drop is steepest.
    let hind = knob.2 - [0., 0., 0., 0.005, 0.005, 0.006, 0.009, 0.012, 0.016, 0.021, 0.029, 0.028][n] * k - 0.061 * deep; let middle = V(0., 0., hind + deep / 2.);
    let early = [0.9, 0.95, 0.9, 0.8, 0.68, 0.58, 0.46, 0.42, 0.42, 0.45, 0.6, 0.8][n];
    let mut p = vec![(head, 0.0085), (head.mix(knob, 0.55), 0.0062), (knob, 0.0078)];
    let steps = 9;
    for i in 1..=steps {
        let a = 0.5 + (end - 0.5) * i as f32 / steps as f32;        // from behind (0) round the side to the front (pi)
        let down = drop * (end - 0.35) / 2.3 * ((a - 0.35) / (end - 0.35)).powf(early);
        let x = wide * a.sin().max(0.).powf(0.82); let z = middle.2 - deep * 0.5 * a.cos() * 1.0;
        let y = knob.1 - down - if n > 0 { 0. } else { 0.004 * k };
        // Never through the skin: stay a finger's breadth of flesh inside.
        let q = V(x, y, z); let q = j.within(q, V(0., y, middle.2), [0.045, 0.036, 0.031, 0.028, 0.025, 0.023, 0.023, 0.023, 0.023, 0.025, 0.03, 0.045][n] * k);
        p.push((q, if i == steps { 0.012 } else { 0.0114 }));
    }
    // The frame lies in the plane of the rib: the grid then needs no numbers for the empty chest.
    let (a, b) = (p[p.len() / 2].0 - knob, p[p.len() - 1].0 - knob); let up = a.cross(b).unit(); let up = if up.1 < 0. { up * -1. } else { up }; let front = (a + b * 1.0001).unit();
    let f = Frame { at: knob, side: up.cross(front), up, front, unit: k, turn: 0., near: 1., far: 1., low: 1. };
    let local: Vec<(V, f32)> = p.iter().map(|(q, r)| (f.local(*q), *r)).collect(); let flat = V(f.side.1, f.up.1, f.front.1);
    let last = p[p.len() - 1].0;
    // The blade of a rib stands on edge; the first one lies flat.
    let mut s = Solid::new(f).rod(&local[..3], ACROSS, 1., 0.004);
    s = s.blade(&local[2..], if n == 0 { flat } else { V(0., 0., 0.) }, 0.5, 0.006);
    if n < 10 { s = s.ball(O, V(0.0085, 0.0085, 0.0085), O, 0.008); }
    Ok((s, last))
}

fn breast_bone(t: &Trunk, j: &Joints) -> Result<(Solid, Frame), String> {
    let k = t.tall; let top = t.vertebra(15); let low = t.vertebra(8);
    let skin = |y: f32| j.front(y).ok_or(format!("no chest at height {y}"));
    let (a, b) = (top.at.1 - 0.035 * k, low.at.1 - 0.014 * k);
    let a = V(0., a, skin(a)? - 0.026 * k); let b = V(0., b, skin(b)? - 0.033 * k);
    let f = Frame { at: a, side: ACROSS, up: (a - b).unit(), front: ACROSS.cross((a - b).unit()), unit: (a - b).len(), turn: 0., near: 1., far: 1., low: 1. };
    Ok((Solid::new(f)
        .rod(&[(V(0., -0.05, -0.006), 0.165), (V(0., -0.17, 0.003), 0.135), (V(0., -0.28, 0.011), 0.105), (V(0., -0.5, 0.006), 0.118), (V(0., -0.72, 0.), 0.13), (V(0., -0.85, 0.), 0.1)], FRONT, 0.36, 0.04)
        .ball(V(0., -0.275, 0.032), V(0.08, 0.018, 0.012), O, 0.03)
        .rod(&[(V(0., -0.88, -0.002), 0.045), (V(0., -1.02, -0.012), 0.03)], FRONT, 0.4, 0.03)
        .hollow(V(0., 0.115, 0.), V(0.075, 0.05, 0.1), O, 0.03)
        .hollow(V(0.165, 0.085, 0.), V(0.05, 0.05, 0.07), O, 0.02).hollow(V(-0.165, 0.085, 0.), V(0.05, 0.05, 0.07), O, 0.02), f))
}

/// A point of a bone drawn in until `flesh` millimetres and the skin lie over it.
fn tuck(j: &Joints, f: &Frame, q: V, heart: V, flesh: f32) -> V { let p = f.point(q); f.local(j.within(p, V(heart.0, p.1, heart.2), flesh)) }

/// The hip bone, built around the socket. One unit is from the socket to the middle of the body.
fn hip_bone(t: &Trunk, j: &Joints, hip: V) -> Solid {
    let u = 0.215 * t.tall; let sac = t.vertebra(0); let joint = V(0.098 * t.tall, sac.at.1 - 0.06 * t.tall, sac.at.2 - 0.048 * t.tall);
    let f = Frame { at: hip, side: ACROSS, up: UP, front: FRONT, unit: u, turn: 0., near: 1., far: 1., low: 1. };
    let l = |q: V| (q - hip) * (1. / u); let sj = l(joint); let mid = -hip.0 / u;
    let pubis = V(mid + 0.07, -0.15, 0.35); let seat = V(-0.28, -0.31, -0.22);
    let heart = V(0.35 * hip.0, 0., 0.5 * (hip.2 + sac.at.2)); let k = |q: V| tuck(j, &f, q, heart, 12.);
    // The crest: an S seen from above, highest over the middle of the wing.
    let row = |p: [V; 6], r: f32| smooth(&p.map(|q| (k(q), r)), 11);
    let crest = row([V(0.23, 0.54, 0.43), V(0.31, 0.79, 0.33), V(0.2, 1.0, 0.19), V(0.0, 1.04, 0.02), V(sj.0 + 0.04, 0.86, -0.25), V(sj.0 - 0.02, 0.56, -0.38)], 0.047);
    let middle = row([V(0.13, 0.34, 0.27), V(0.15, 0.52, 0.17), V(0.08, 0.6, 0.04), V(-0.05, 0.62, -0.1), V(sj.0 + 0.08, 0.56, -0.25), V(sj.0 + 0.02, 0.42, -0.32)], 0.);
    let under = row([V(0.12, 0.18, 0.24), V(0.08, 0.2, 0.1), V(0.02, 0.24, -0.04), V(-0.05, 0.29, -0.14), V(sj.0 + 0.09, 0.35, -0.21), V(sj.0 + 0.05, 0.31, -0.26)], 0.);
    let base = row([V(0.12, 0.03, 0.2), V(0.07, 0.04, 0.1), V(0.0, 0.08, 0.0), V(-0.07, 0.14, -0.1), V(-0.09, 0.23, -0.17), V(sj.0 + 0.05, 0.29, -0.24)], 0.);
    let points = |r: &[(V, f32)]| -> [V; 11] { std::array::from_fn(|i| r[i].0) };
    let ring = smooth(&[(V(-0.1, -0.1, -0.12), 0.16), (V(-0.18, -0.21, -0.2), 0.135), (seat, 0.13), (V(-0.4, -0.36, -0.09), 0.1), (V(0.68 * mid, -0.33, 0.08), 0.075), (pubis + V(0.02, -0.1, -0.05), 0.085)], 14);
    Solid::new(f)
        // the wing: a bent plate between crest, front spine and the sacrum
        .plate(&[points(&crest), points(&middle), points(&under), points(&base)], 0.034, 0.06)
        .rod(&crest, ACROSS, 0.95, 0.07)
        .ball(sj + V(0.035, -0.02, -0.02), V(0.07, 0.17, 0.12), V(-20., 0., 0.), 0.1)
        .ball(V(0.17, 0.27, 0.25), V(0.05, 0.08, 0.05), O, 0.14)
        // the stout bar that carries the load from the sacrum to the socket
        .rod(&[(sj + V(0.03, -0.12, 0.03), 0.1), (V(-0.05, 0.28, 0.03), 0.13), (V(-0.05, 0.1, 0.05), 0.18)], ACROSS, 0.9, 0.12)
        .ball(V(0.03, 0.2, 0.11), V(0.13, 0.2, 0.12), V(-18., 0., -12.), 0.14)
        // the block around the socket
        .ball(V(-0.085, 0.0, 0.), V(0.17, 0.225, 0.225), O, 0.12)
        // front bridge to the middle, down to the seat bone and back up
        .rod(&[(V(-0.05, 0.02, 0.14), 0.13), (V(0.5 * mid, 0.01, 0.29), 0.09), (pubis + V(0.03, 0.08, 0.), 0.09)], FRONT, 0.9, 0.1)
        .ball(pubis, V(0.06, 0.16, 0.085), V(-35., 0., 0.), 0.08)
        .ball(pubis + V(0.09, 0.0, -0.03), V(0.12, 0.14, 0.07), V(-30., -20., 0.), 0.06)
        .rod(&ring, FRONT, 1., 0.07)
        .ball(seat + V(0.02, 0.02, -0.02), V(0.09, 0.14, 0.11), V(-18., 0., 0.), 0.08)
        .rod(&[(V(-0.13, -0.08, -0.24), 0.06), (V(-0.24, -0.13, -0.34), 0.024)], UP, 1., 0.07)
        .hollow(O, V(0.158, 0.158, 0.158), O, 0.012)
        .hollow(V(0.13, 0., 0.02), V(0.13, 0.145, 0.145), O, 0.02)
        .hollow(V(0.5 * mid, -0.17, 0.09), V(0.165, 0.105, 0.12), V(0., -40., 0.), 0.05)
}

/// The shoulder blade on the back of the ribs, its socket under the collar bone.
fn blade(t: &Trunk, j: &Joints, shoulder: V) -> Solid {
    let k = t.tall; let f = Frame { at: shoulder, side: V(0.89, 0., 0.456).unit(), up: UP, front: V(-0.456, 0., 0.89).unit(), unit: 0.23 * k, turn: 0., near: 1., far: 1., low: 1. };
    // Points of the plate: inner edge, upper corner, lower corner; `side` runs from the inner edge to the socket.
    let heart = V(0., 0., t.vertebra(11).at.2 + 0.05 * k); let g = |q: V| tuck(j, &f, q, heart, 9.);
    let (up, low, root, neck) = (V(-0.68, 0.2, -0.04), V(-0.62, -0.95, -0.09), V(-0.86, 0.0, -0.07), V(-0.24, -0.03, -0.03));
    let (up, low, root) = (g(up), g(low), g(root));
    Solid::new(f)
        .plate(&[[up, V(-0.42, 0.24, -0.1), V(-0.24, 0.1, -0.04)], [root, V(-0.52, -0.02, -0.1), neck], [g(V(-0.86, -0.4, -0.15)), g(V(-0.62, -0.38, -0.13)), g(V(-0.37, -0.32, -0.07))], [low + V(-0.09, 0.08, 0.), low, low + V(0.09, 0.09, 0.02)]], 0.017, 0.03)
        .rod(&[(up, 0.027), (g(V(-0.82, 0.1, -0.09)), 0.023), (root, 0.023), (g(V(-0.86, -0.4, -0.15)), 0.023), (g(V(-0.73, -0.83, -0.17)), 0.028), (low, 0.04)], FRONT, 0.8, 0.03)
        .rod(&[(low, 0.045), (g(V(-0.39, -0.46, -0.09)), 0.042), (V(-0.22, -0.15, -0.05), 0.055)], FRONT, 0.8, 0.04)
        // the neck and the shallow socket
        .rod(&[(V(-0.27, -0.03, -0.03), 0.07), (V(-0.2, -0.03, -0.01), 0.09)], FRONT, 0.8, 0.06)
        .ball(V(-0.185, -0.03, 0.), V(0.04, 0.14, 0.1), O, 0.05)
        .hollow(O, V(0.17, 0.17, 0.17), O, 0.01)
        // the ridge behind and the roof over the shoulder
        .rod(&[(root + V(0.02, 0.01, -0.02), 0.022), (V(-0.56, 0.05, -0.15), 0.03), (V(-0.37, 0.11, -0.2), 0.04), (V(-0.2, 0.2, -0.2), 0.052)], FRONT, 0.9, 0.05)
        .plate(&[[root + V(0.03, 0.0, -0.01), V(-0.52, 0.01, -0.1), V(-0.3, 0.04, -0.05)], [root + V(0.03, 0.02, -0.03), V(-0.56, 0.04, -0.15), V(-0.35, 0.13, -0.2)]], 0.015, 0.03)
        .rod(&[(V(-0.19, 0.21, -0.2), 0.066), (V(-0.12, 0.235, -0.12), 0.095), (V(-0.1, 0.25, 0.01), 0.078)], UP, 0.48, 0.04)
        // the beak in front
        .rod(&[(V(-0.22, 0.09, 0.02), 0.052), (V(-0.21, 0.17, 0.1), 0.044), (V(-0.13, 0.13, 0.22), 0.036)], UP, 1., 0.05)
}

pub fn trunk(j: &Joints) -> Result<Vec<Named>, String> {
    let t = Trunk::of(j)?; let (hip, shoulder) = (j.at("l-upper-leg")?, j.at("l-shoulder")?); let mut out = vec![];
    let mut add = |name: String, part, solid| out.push(Named { name, part, solid });
    for n in 0..24 { add(format!("sp{n}"), "trunk", vertebra(&t, n)); }
    add("sac".into(), "trunk", sacrum(&t)); add("iliumL".into(), "trunk", hip_bone(&t, j, hip)); add("scL".into(), "girdle", blade(&t, j, shoulder));
    let (stern, plate) = breast_bone(&t, j)?; add("stern".into(), "trunk", stern);
    // The collar bone goes from the corner of the breast bone to the roof over the shoulder.
    let unit = 0.23 * t.tall(); add("clL".into(), "girdle", crate::limbs::collar(plate.point(V(0.16, 0.06, -0.01)), shoulder + V(-0.21 * unit, 0.255 * unit, 0.01 * unit)));
    for n in 0..12 {
        let (s, last) = rib(&t, j, n)?; add(format!("rib{n}L"), "trunk", s);
        // Cartilage: seven ribs reach the breast bone.
        if n < 7 {
            let k = t.tall(); let y = [-0.06, -0.28, -0.46, -0.63, -0.77, -0.85, -0.91][n];
            let goal = plate.point(V([0.17, 0.12, 0.11, 0.12, 0.13, 0.13, 0.11][n], y, -0.005));
            let f = Frame { at: last, side: ACROSS, up: UP, front: FRONT, unit: k, turn: 0., near: 1., far: 1., low: 1. }; let l = |q: V| (q - last) * (1. / k);
            let bend = last.mix(goal, 0.42) + UP * ([0., -0.005, -0.01, -0.015, -0.02, -0.026, -0.042][n] * k) + FRONT * ([0.008, 0.008, 0.008, 0.008, 0.012, 0.018, 0.022][n] * k);
            add(format!("cost{n}L"), "trunk", Solid::new(f).rod(&[(l(bend).unit() * 0.011, 0.0112), (l(bend), 0.0118), (l(goal), 0.011)], FRONT, 0.66, 0.004));
        }
    }
    // Discs fill the room between two bodies: from the axis (0) down to the sacrum (22). The head turns on its two highest
    // vertebrae without one.
    for disc in 0..23 {
        let low = t.vertebra(0); let k = t.tall(); let n = 21usize.saturating_sub(disc);
        let (p, q, up) = if disc == 22 { (low.point(V(0., -0.66, -0.03)), low.point(V(0., -0.4, 0.)), low.up.mix(V(0., 0.8, 0.6), 0.5).unit()) }
            else { let (a, b) = (t.vertebra(n), t.vertebra(n + 1)); (a.point(V(0., 0.4, 0.)), b.point(V(0., -0.4, 0.)), (b.at - a.at).unit()) };
        let f = Frame { at: p.mix(q, 0.5), side: ACROSS, up, front: ACROSS.cross(up), unit: k, turn: 0., near: 1., far: 1., low: 1. }; let u = (n as f32 / 22.).min(1.);
        let (w, d) = if n < 5 { (0.042, 0.026) } else if n < 17 { (0.034 - 0.013 * u, 0.0235 - 0.006 * u) } else { (0.024, 0.0145) };
        add(format!("disc{disc}"), "trunk", Solid::new(f).drum(O, V(w, (0.5 * (q - p).len() / k - 0.0006).max(0.0025), d), 0.0022, -0.05));
    }
    Ok(out)
}
