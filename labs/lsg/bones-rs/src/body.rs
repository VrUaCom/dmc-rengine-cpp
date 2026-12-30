//! The joints of a body: {"J": {"l-knee": [x, y, z], ...}} in millimetres, y up, z to the front, the left side at +x.
use crate::shape::V;
use std::collections::BTreeMap;

pub struct Joints { at: BTreeMap<String, V>, skin: Vec<[V; 3]> }
fn numbers<'a>(text: &'a str, key: &str) -> Option<impl Iterator<Item = f32> + 'a> {
    let rest = &text[text.find(&format!("\"{key}\""))? + key.len() + 2..]; let rest = &rest[rest.find('[')? + 1..];
    Some(rest[..rest.find(']')?].split(',').filter_map(|x| x.trim().parse().ok()))
}
impl Joints {
    pub fn read(text: &str) -> Result<Joints, String> {
        let start = text.find("\"J\"").ok_or("no joints in the file")?;
        let rest = &text[start + 3..]; let open = rest.find('{').ok_or("no joints in the file")?;
        let rest = &rest[open + 1..rest.find('}').ok_or("the joints are cut short")?];
        let mut out = BTreeMap::new();
        for piece in rest.split(']') {
            let Some((name, numbers)) = piece.split_once('[') else { continue };
            let name = name.trim_matches(|c: char| !c.is_alphanumeric()).to_string();
            let n: Result<Vec<f32>, _> = numbers.split(',').map(|x| x.trim().parse::<f32>()).collect();
            match n { Ok(n) if n.len() == 3 && n.iter().all(|x| x.is_finite()) => { out.insert(name, V(n[0], n[1], n[2])); } _ => return Err(format!("joint {name}: three numbers are needed")) }
        }
        let v: Vec<f32> = numbers(text, "v").map(Iterator::collect).unwrap_or_default();
        let t: Vec<usize> = numbers(text, "tri").map(|t| t.map(|x| x as usize).collect()).unwrap_or_default();
        if t.iter().any(|i| 3 * i + 2 >= v.len()) { return Err("the skin names points it does not have".into()) }
        let skin = t.chunks_exact(3).map(|t| [0, 1, 2].map(|k| V(v[3 * t[k]], v[3 * t[k] + 1], v[3 * t[k] + 2]))).collect();
        Ok(Joints { at: out, skin })
    }
    pub fn at(&self, name: &str) -> Result<V, String> { self.at.get(name).copied().ok_or(format!("the body has no joint {name}")) }
    pub fn skin(&self) -> &[[V; 3]] { &self.skin }
    /// Where a line from `p` meets the skin: the nearest way along `d` and against it.
    fn walls(&self, p: V, d: V, most: f32) -> Option<(f32, f32)> {
        let (mut on, mut back) = (f32::MAX, f32::MAX);
        for [a, b, c] in &self.skin {
            let (e, f) = (*b - *a, *c - *a); let h = d.cross(f); let k = e.dot(h);
            if k.abs() < 1e-9 { continue }
            let s = p - *a; let u = s.dot(h) / k; let q = s.cross(e); let v = d.dot(q) / k;
            if u < 0. || v < 0. || u + v > 1. { continue }
            let t = f.dot(q) / k; if t >= 0. { on = on.min(t) } else { back = back.min(-t) }
        }
        (on < most && back < most).then_some((on, back))
    }
    /// The trunk at a height: how far back and how far to the front the skin goes in the middle of the body.
    pub fn back(&self, y: f32) -> Option<f32> { self.line(y).map(|(a, _)| a) }
    pub fn front(&self, y: f32) -> Option<f32> { self.line(y).map(|(_, b)| b) }
    fn line(&self, y: f32) -> Option<(f32, f32)> {
        let (mut a, mut b) = (f32::MAX, f32::MIN);
        for f in &self.skin { for (p, q) in [(f[0], f[1]), (f[1], f[2]), (f[2], f[0])] {
            if (p.1 - y) * (q.1 - y) > 0. || p.1 == q.1 { continue }
            let c = p.mix(q, (y - p.1) / (q.1 - p.1)); if c.0.abs() < 9. { a = a.min(c.2); b = b.max(c.2); }
        } }
        (a < b).then_some((a, b))
    }
    /// `p` drawn towards `heart` until `flesh` millimetres lie between it and the skin on that line.
    pub fn within(&self, p: V, heart: V, flesh: f32) -> V {
        let d = p - heart; let far = d.len(); if far < 1. { return p } let d = d * (1. / far); let mut skin = f32::MAX;
        for [a, b, c] in &self.skin {
            let (e, f) = (*b - *a, *c - *a); let h = d.cross(f); let k = e.dot(h); if k.abs() < 1e-9 { continue }
            let s = heart - *a; let u = s.dot(h) / k; let q = s.cross(e); let v = d.dot(q) / k; let t = f.dot(q) / k;
            if u >= 0. && v >= 0. && u + v <= 1. && t > 0. { skin = skin.min(t) }
        }
        heart + d * far.min((skin - flesh).max(0.))
    }
    /// From a point to the skin on its outer and on its inner side.
    pub fn sides(&self, p: V) -> Option<(f32, f32)> { self.walls(p, V(1., 0., 0.), 400.) }
    /// Height of the underside of the chin: going down from the mouth, the front of the face falls away there.
    pub fn chin(&self, mouth: f32) -> Option<f32> {
        let at = self.front(mouth)?; (4..90).map(|i| mouth - i as f32).find(|y| self.front(*y).is_some_and(|z| z < at - 16.))
    }
    /// How far back the heel goes from the ankle.
    pub fn heel(&self, ankle: V) -> Option<f32> { self.skin.iter().flatten().filter(|q| (q.0 - ankle.0).abs() < 25. && q.1 < ankle.1 - 25. && q.1 > ankle.1 - 75.).map(|q| ankle.2 - q.2).reduce(f32::max) }
    /// How far below `p` the sole is.
    pub fn floor(&self, p: V) -> Option<f32> { self.skin.iter().flatten().filter(|q| (q.0 - p.0).hypot(q.2 - p.2) < 60.).map(|q| p.1 - q.1).reduce(f32::max) }
    /// A joint of a finger or a toe moved to the middle of the flesh along `d`: the rig keeps some of them under the nail side.
    pub fn inside(&self, name: &str, d: V) -> Result<V, String> {
        let p = self.at(name)?; let d = d.unit();
        Ok(self.walls(p, d, 60.).map_or(p, |(on, back)| p + d * ((on - back) / 2.)))
    }
}
