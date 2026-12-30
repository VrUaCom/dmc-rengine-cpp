//! Pictures of the fields: one ray for each point, parallel. Where it meets a bone, the formulas of matter.rs give the
//! relief, the rooms and the colour of that very place. A cut shows what is under the crust.
use crate::{field::Field, matter::{self, Bone}, shape::V};

/// `cut`: everything in front of this plane (a point on it, its normal) is taken away.
pub struct View { pub middle: V, pub right: V, pub up: V, pub height: f32, pub cut: Option<(V, V)> }

struct Hit { at: V, n: V, tone: V, rough: f32, light: f32 }
fn slope(b: &Field, p: V) -> V { let g = |a: V| b.distance(p + a * 0.3) - b.distance(p - a * 0.3); V(g(V(1., 0., 0.)), g(V(0., 1., 0.)), g(V(0., 0., 1.))).unit() }

/// A ray through one bone, from `t` on. `open`: the ray starts on a cut.
fn meet(b: &Field, bone: &Bone, from: V, look: V, light: V, mut t: f32, end: f32, px: f32, open: bool) -> Option<(f32, Hit)> {
    let plain = !b.name.starts_with("cost") && !b.name.starts_with("disc") && !is_tooth(&b.name); let start = t;
    if open && plain && b.distance(from + look * t) < 0. {
        // Inside already: walk through the marrow rooms to the nearest strut.
        while t < end {
            let p = from + look * t; let d = b.distance(p); if d > 0. { break }
            let g = |p: V| matter::inside(p, -b.distance(p), bone.ends(p), bone.seed); let s = g(p);
            if s < 0.02 {
                let deep = t - start; let flat = deep < 0.05; let e = 0.06;
                let n = if flat { look * -1. } else { V(g(p + V(e, 0., 0.)) - s, g(p + V(0., e, 0.)) - s, g(p + V(0., 0., e)) - s).unit() };
                let grain = matter::noise(p * 2.6, bone.seed + 41).0; let tone = V(0.90, 0.83, 0.69).mix(V(0.62, 0.36, 0.25), (deep / 5.).clamp(0., 1.) * 0.85) * (0.9 + 0.16 * grain);
                return Some((t, Hit { at: p, n, tone, rough: 0.7, light: 1. / (1. + 0.35 * deep) }))
            }
            t += s.max(0.04);
        }
    }
    while t < end {
        let p = from + look * t; let q = b.distance(p);
        if q < 0.02 {
            let n = slope(b, p); let n = if n.dot(look) > 0. { n * -1. } else { n };
            if is_tooth(&b.name) { let u = matter::noise(p * 0.4, bone.seed).0; return Some((t, Hit { at: p, n, tone: V(0.93, 0.90, 0.82).mix(V(0.86, 0.78, 0.60), u * 0.6), rough: 0.22, light: 1. })) }
            if !plain { let u = matter::noise(p * 0.5, bone.seed).0; return Some((t, Hit { at: p, n, tone: V(0.70, 0.78, 0.78).mix(V(0.82, 0.84, 0.78), u), rough: 0.35, light: 1. })) }
            let o = matter::look(p, n, look, light, bone.axis, bone.ends(p), bone.seed, px);
            return Some((t, Hit { at: o.at, n: o.n, tone: o.tone, rough: o.rough, light: o.light }))
        }
        t += (q * 0.8).max(0.02);
    }
    None
}
fn is_tooth(name: &str) -> bool { let b = name.as_bytes(); b.len() > 2 && b[0] == b't' && (b[1] == b'u' || b[1] == b'l') && b[2].is_ascii_digit() }

pub fn draw(bones: &[Field], view: &View, w: usize, h: usize) -> Vec<u8> {
    let look = view.right.cross(view.up) * -1.; let px = view.height / h as f32;
    let round: Vec<(V, f32, Bone)> = bones.iter().map(|b| (b.middle, b.corner.len(), Bone::of(b))).collect();
    let light = (view.right * -0.62 + view.up * 0.55 - look * 0.6).unit();
    let point = |x: usize, y: usize| -> [u8; 3] {
        let from = view.middle + view.right * ((x as f32 - w as f32 / 2.) * px) + view.up * ((h as f32 / 2. - y as f32) * px);
        let gate = view.cut.map(|(p, n)| (p - from).dot(n) / look.dot(n)); let mut best = f32::MAX; let mut hit = None;
        for (b, (c, r, bone)) in bones.iter().zip(&round) {
            let d = from - *c; let along = -d.dot(look); let off2 = d.dot(d) - along * along; if off2 > r * r { continue }
            let half = (r * r - off2).sqrt(); let t = along - half; let open = gate.is_some_and(|g| g > t);
            if let Some((t, o)) = meet(b, bone, from, look, light, if open { gate.unwrap() } else { t }, (along + half).min(best), px, open) { best = t; hit = Some(o); }
        }
        let Some(o) = hit else { return [18, 27, 40] };
        // Shadow of the bones on each other, and light from all round, less in corners.
        let mut sun = o.light; let start = o.at + o.n * 0.6;
        if sun > 0. { for (b, (c, r, _)) in bones.iter().zip(&round) {
            let d = start - *c; let along = -d.dot(light); let off2 = d.dot(d) - along * along; if off2 > r * r { continue }
            let half = (r * r - off2).sqrt(); let mut t = (along - half).max(0.);
            while t < along + half { let q = b.distance(start + light * t); if view.cut.is_some_and(|(p, n)| (start + light * t - p).dot(n) > 0.) { break } sun = sun.min((0.5 + q * 9. / (t + 1.)).clamp(0., 1.)); if sun <= 0. { break } t += q.max(0.25); }
            if sun <= 0. { break }
        } }
        let near = |a: f32| bones.iter().zip(&round).filter(|(_, (c, r, _))| (start - *c).len() < r + a).map(|(b, _)| b.distance(o.at + o.n * a)).fold(a, f32::min) / a;
        let open = (0.35 + 0.65 * near(3.).clamp(0., 1.)) * (0.5 + 0.5 * near(14.).clamp(0., 1.));
        let (nl, e) = (o.n.dot(light).max(0.), look * -1.); let half = (e + light).unit(); let nh = o.n.dot(half).max(0.);
        let a = o.rough * o.rough; let gloss = a * a / (nh * nh * (a * a - 1.) + 1.).powi(2) * 0.012;
        let sky = 0.5 + 0.5 * o.n.dot(view.up); let c = |tone: f32, warm: f32, cold: f32| {
            let t = tone * tone; let v = t * (2.1 * warm * nl * sun + (0.16 * warm + 0.34 * cold * sky) * open * (0.35 + 0.65 * o.light)) + gloss * nl * sun * 2.;
            let v = v / (1. + 0.28 * v); (v.max(0.).sqrt() * 255.).min(255.) as u8 };
        [c(o.tone.0, 1.0, 0.85), c(o.tone.1, 0.95, 0.95), c(o.tone.2, 0.86, 1.1)]
    };
    let n = std::thread::available_parallelism().map_or(1, |n| n.get()); let next = std::sync::atomic::AtomicUsize::new(0); let point = &point;
    let mut rows: Vec<(usize, Vec<u8>)> = std::thread::scope(|s| {
        let work: Vec<_> = (0..n).map(|_| s.spawn(|| { let mut out = vec![]; loop { let y = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed); if y >= h { return out } out.push((y, (0..w).flat_map(|x| point(x, y)).collect())); } })).collect();
        work.into_iter().flat_map(|t| t.join().unwrap()).collect()
    });
    rows.sort_by_key(|r| r.0);
    let mut out = format!("P6\n{w} {h}\n255\n").into_bytes(); for (_, r) in rows { out.extend(r); } out
}
