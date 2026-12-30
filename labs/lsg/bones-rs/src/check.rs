//! What is wrong with a skeleton: bones that come out of the skin, and bones that sit in each other.
use crate::{body::Joints, field::Field, shape::V};

pub struct Report { pub bones: usize, pub bytes: usize, pub points: usize, pub outside: usize, pub out: Vec<(String, f32, V)>, pub inside: Vec<(String, String, f32)> }

/// Is the point inside the closed skin: how many times a line to the side crosses it.
fn covered(skin: &[[V; 3]], p: V) -> bool {
    skin.iter().filter(|[a, b, c]| {
        if (a.1 > p.1) == (b.1 > p.1) && (b.1 > p.1) == (c.1 > p.1) { return false }
        let e = |u: &V, v: &V| (v.2 - u.2) * (p.1 - u.1) - (v.1 - u.1) * (p.2 - u.2); let (x, y, z) = (e(a, b), e(b, c), e(c, a));
        if !((x > 0. && y > 0. && z > 0.) || (x < 0. && y < 0. && z < 0.)) { return false }
        (a.0 * y + b.0 * z + c.0 * x) / (x + y + z) > p.0
    }).count() % 2 == 1
}
/// Can the point be seen from afar? The room of the mouth is not covered by the count above, and still it is inside.
fn open(skin: &[[V; 3]], p: V) -> bool {
    (0..26).filter(|i| {
        let i = *i;
        let i = if i >= 13 { i + 1 } else { i }; let d = V((i % 3) as f32 - 1.02, (i / 3 % 3) as f32 - 0.97, (i / 9) as f32 - 1.01).unit();
        !skin.iter().any(|[a, b, c]| {
            let (e, f) = (*b - *a, *c - *a); let h = d.cross(f); let k = e.dot(h); if k.abs() < 1e-9 { return false }
            let s = p - *a; let u = s.dot(h) / k; let q = s.cross(e); let v = d.dot(q) / k; u >= 0. && v >= 0. && u + v <= 1. && f.dot(q) / k > 0.
        })
    }).count() > 4
}
/// Roots of teeth belong in the jaws.
fn rooted(a: &str, b: &str) -> bool { let t = |s: &str| s.starts_with("tu") || s.starts_with("tl"); let j = |s: &str| s == "jaw" || s.starts_with("max"); (t(a) && j(b)) || (t(b) && j(a)) }
fn away(skin: &[[V; 3]], p: V) -> f32 { skin.iter().map(|t| crate::shape::to_face(p, t)).fold(f32::MAX, f32::min) }

pub fn check(bones: &[Field], bytes: usize, body: &Joints, many: usize) -> Report {
    let skin = body.skin();
    let each: Vec<_> = std::thread::scope(|s| {
        let work: Vec<_> = bones.iter().enumerate().map(|(i, b)| s.spawn(move || {
            let points = b.surface(many);
            let far = points.iter().filter(|p| !skin.is_empty() && !covered(skin, **p) && open(skin, **p)).map(|p| (away(skin, *p), *p)).filter(|d| d.0 > 0.5).collect::<Vec<_>>();
            let mut deep = vec![];
            for (j, o) in bones.iter().enumerate() {
                if i == j || rooted(&b.name, &o.name) || (o.middle - b.middle).len() > o.corner.len() + b.corner.len() { continue }
                let d = points.iter().filter(|p| (**p - o.middle).len() < o.corner.len()).map(|p| -o.distance(*p)).fold(0., f32::max);
                if d > 1. { deep.push((b.name.clone(), o.name.clone(), d)); }
            }
            (points.len(), far, deep)
        })).collect();
        work.into_iter().map(|t| t.join().unwrap()).collect()
    });
    let mut r = Report { bones: bones.len(), bytes, points: 0, outside: 0, out: vec![], inside: vec![] };
    for (b, (n, far, deep)) in bones.iter().zip(each) {
        r.points += n; r.outside += far.len(); if let Some(m) = far.into_iter().max_by(|a, b| a.0.total_cmp(&b.0)) { r.out.push((b.name.clone(), m.0, m.1)); }
        for d in deep { if !r.inside.iter().any(|q| q.0 == d.1 && q.1 == d.0) { r.inside.push(d); } }
    }
    r.out.sort_by(|a, b| b.1.total_cmp(&a.1)); r.inside.sort_by(|a, b| b.2.total_cmp(&a.2)); r
}
impl Report {
    pub fn text(&self) -> String {
        let out: Vec<_> = self.out.iter().take(26).map(|(n, d, p)| format!("{n} {d:.1} at {:.0} {:.0} {:.0}", p.0, p.1, p.2)).collect(); let deep: Vec<_> = self.inside.iter().take(16).map(|(a, b, d)| format!("{a}/{b} {d:.1}")).collect();
        format!("{} bones, {} bytes, {} points\nout of the skin: {:.2}% of points, {} bones: {}\nin each other by more than 1 mm: {} pairs: {}", self.bones, self.bytes, self.points,
            100. * self.outside as f32 / self.points.max(1) as f32, self.out.len(), out.join(", "), self.inside.len(), deep.join(", "))
    }
}
