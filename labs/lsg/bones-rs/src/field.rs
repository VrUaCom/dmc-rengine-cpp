//! A bone as the engine reads it: distance on a small grid, held by cubic B-splines (file "LSB1", src/bone_field.cpp).
use crate::shape::{Solid, V};

pub struct Field { pub name: String, pub part: &'static str, pub middle: V, pub axes: [V; 3], pub corner: V, pub cell: f32, pub band: f32, pub step: f32, pub volume: f32, pub size: [usize; 3], pub numbers: Vec<i8> }

/// Room between two bones in a joint, mm.
const GAP: f32 = 0.8;
/// A bone among its neighbours: where two would meet, the surface half-way between them parts them, with a gap for the cartilage.
fn shared(solid: &Solid, near: &[&Solid], p: V) -> f32 {
    let own = solid.distance(p); if own > 8. { return own }
    near.iter().fold(own, |d, o| { if o.apart(p) > own.max(0.) + GAP { return d } d.max((own - o.raw(p) + GAP) / 2.) })
}
/// Values on a line -> weights of the splines that pass through them; the line is mirrored at its ends.
fn unfold(c: &mut [f64]) {
    let (n, z) = (c.len(), 3f64.sqrt() - 2.);
    let mut sum = c[0]; let mut p = z;
    for v in c[1..].iter() { sum += p * v; p *= z; }
    c[0] = sum;
    for i in 1..n { c[i] += z * c[i - 1]; }
    c[n - 1] = z / (z * z - 1.) * (c[n - 1] + z * c[n - 2]);
    for i in (0..n - 1).rev() { c[i] = z * (c[i + 1] - c[i]); }
    for v in c { *v *= 6.; }
}

impl Field {
    /// `numbers`: about how many values the bone may take. `finest`: no cell is smaller, mm.
    pub fn of(name: &str, part: &'static str, solid: &Solid, near: &[&Solid], numbers: usize, finest: f32) -> Field {
        let f = solid.frame(); let (low, high) = solid.tight(); let span = high - low;
        let mut cell = (span.0 * span.1 * span.2 / numbers as f32).cbrt();
        for _ in 0..12 { cell *= ((span.0 / cell + 6.) * (span.1 / cell + 6.) * (span.2 / cell + 6.) / numbers as f32).cbrt(); }
        let cell = cell.max(finest);
        let size = [span.0, span.1, span.2].map(|s| (s / cell).ceil() as usize + 5);
        let middle = f.at + { let c = (low + high) * 0.5; f.side * c.0 + f.up * c.1 + f.front * c.2 };
        let corner = V(size[0] as f32 - 1., size[1] as f32 - 1., size[2] as f32 - 1.) * (-0.5 * cell);
        let axes = [f.side, f.up, f.front]; let band = 2.5 * cell;
        let mut k = Vec::with_capacity(size.iter().product());
        for i in 0..size[0] { for j in 0..size[1] { for h in 0..size[2] {
            let q = corner + V(i as f32, j as f32, h as f32) * cell;
            let d = shared(solid, near, middle + axes[0] * q.0 + axes[1] * q.1 + axes[2] * q.2) as f64 / band as f64;
            k.push(d / (1. + d * d).sqrt());
        } } }
        for (axis, stride) in [(0, size[1] * size[2]), (1, size[2]), (2, 1)] {
            let mut line = vec![0.; size[axis]];
            for start in (0..k.len()).filter(|i| (i / stride) % size[axis] == 0) {
                for (i, v) in line.iter_mut().enumerate() { *v = k[start + i * stride]; }
                unfold(&mut line);
                for (i, v) in line.iter().enumerate() { k[start + i * stride] = *v; }
            }
        }
        let step = k.iter().fold(0f64, |m, v| m.max(v.abs())) / 127.;
        let numbers = k.iter().map(|v| (v / step).round() as i8).collect();
        // `step` is in shares of the band; the engine divides by the band again, so millimetres go to the file.
        let mut out = Field { name: name.into(), part, middle, axes, corner, cell, band, step: (step * band as f64) as f32, volume: 0., size, numbers };
        out.volume = out.measure(); out
    }
    pub fn distance(&self, p: V) -> f32 {
        let v = p - self.middle; let mut k = [0usize; 3]; let mut w = [[0f32; 4]; 3]; let mut away = 0.;
        for a in 0..3 {
            let raw = (v.dot(self.axes[a]) - self.corner.part(a)) / self.cell; let x = raw.clamp(1., self.size[a] as f32 - 2.001);
            away += ((raw - x) * self.cell).powi(2); k[a] = x as usize; let t = x - k[a] as f32; let u = 1. - t;
            w[a] = [u * u * u / 6., 2. / 3. - t * t + t * t * t / 2., 2. / 3. - u * u + u * u * u / 2., t * t * t / 6.];
        }
        let mut g = 0.;
        for i in 0..4 { for j in 0..4 { for h in 0..4 {
            g += w[0][i] * w[1][j] * w[2][h] * self.numbers[((k[0] - 1 + i) * self.size[1] + k[1] - 1 + j) * self.size[2] + k[2] - 1 + h] as f32;
        } } }
        let g = (g * self.step / self.band).clamp(-0.985, 0.985);
        self.band * g / (1. - g * g).sqrt() + away.sqrt()
    }
    fn measure(&self) -> f32 {
        let h = self.cell / 2.; let mut sum = 0.;
        for i in 2..2 * self.size[0] - 4 { for j in 2..2 * self.size[1] - 4 { for k in 2..2 * self.size[2] - 4 {
            let q = self.corner + V(i as f32, j as f32, k as f32) * h;
            sum += (0.5 - self.distance(self.middle + self.axes[0] * q.0 + self.axes[1] * q.1 + self.axes[2] * q.2) / h).clamp(0., 1.);
        } } }
        sum * h * h * h
    }
}

/// Reads a file of bones, this one or an older one.
pub fn read(data: &[u8]) -> Result<Vec<Field>, String> {
    if data.len() < 12 || &data[..4] != b"LSB1" { return Err("not a bone file".into()) }
    let (data, sum) = data.split_at(data.len() - 4);
    if crc32(data).to_le_bytes() != sum { return Err("the file is damaged".into()) }
    let mut at = 8; let mut take = |n: usize| -> Result<&[u8], String> { let s = data.get(at..at + n).ok_or("the file is cut short")?; at += n; Ok(s) };
    let count = u32::from_le_bytes(data[4..8].try_into().unwrap()); let mut out = vec![];
    for _ in 0..count {
        let name = String::from_utf8_lossy(take(8)?).trim_end_matches('\0').to_string(); let part = String::from_utf8_lossy(take(8)?).trim_end_matches('\0').to_string();
        let part = ["trunk", "skull", "hand", "foot", "girdle", "fore", "thigh", "shank", "upper"].into_iter().find(|p| *p == part).unwrap_or("");
        let n: Vec<f32> = take(76)?.chunks_exact(4).map(|c| f32::from_le_bytes(c.try_into().unwrap())).collect(); let v = |i: usize| V(n[i], n[i + 1], n[i + 2]);
        let s = take(8)?; let size = [0, 1, 2].map(|i| u16::from_le_bytes([s[2 * i], s[2 * i + 1]]) as usize);
        if n.iter().any(|x| !x.is_finite()) || size.iter().any(|s| !(5..=512).contains(s)) { return Err(format!("wrong size of {name}")) }
        let numbers = take(size.iter().product())?.iter().map(|b| *b as i8).collect();
        out.push(Field { name, part, middle: v(0), axes: [v(3), v(6), v(9)], corner: v(12), cell: n[15], band: n[16], step: n[17], volume: n[18], size, numbers });
    }
    Ok(out)
}
impl Field {
    /// Points spread over the surface, at most about `many`.
    pub fn surface(&self, many: usize) -> Vec<V> {
        let mut out = vec![]; let h = self.cell;
        for i in 1..self.size[0] - 2 { for j in 1..self.size[1] - 2 { for k in 1..self.size[2] - 2 {
            let q = self.corner + V(i as f32 + 0.5, j as f32 + 0.5, k as f32 + 0.5) * h; let mut p = self.middle + self.axes[0] * q.0 + self.axes[1] * q.1 + self.axes[2] * q.2;
            if self.distance(p).abs() > 0.6 * h { continue }
            for _ in 0..4 {
                let g = |a: V| self.distance(p + a * 0.2) - self.distance(p - a * 0.2); let g = V(g(V(1., 0., 0.)), g(V(0., 1., 0.)), g(V(0., 0., 1.))) * 2.5;
                p = p - g * (self.distance(p) / g.dot(g).max(0.2));
            }
            if self.distance(p).abs() < 0.1 { out.push(p); }
        } } }
        let step = out.len().div_ceil(many).max(1); out.into_iter().step_by(step).collect()
    }
}

fn crc32(data: &[u8]) -> u32 {
    !data.iter().fold(!0u32, |c, b| (0..8).fold(c ^ *b as u32, |c, _| (c >> 1) ^ (if c & 1 == 1 { 0xEDB88320 } else { 0 })))
}
pub fn write(bones: &[Field]) -> Vec<u8> {
    let mut out = b"LSB1".to_vec(); out.extend((bones.len() as u32).to_le_bytes());
    for b in bones {
        for s in [b.name.as_str(), b.part] { let mut t = [0u8; 8]; t[..s.len()].copy_from_slice(s.as_bytes()); out.extend(t); }
        for v in [b.middle, b.axes[0], b.axes[1], b.axes[2], b.corner] { for x in [v.0, v.1, v.2] { out.extend(x.to_le_bytes()); } }
        for x in [b.cell, b.band, b.step, b.volume] { out.extend(x.to_le_bytes()); }
        for s in b.size { out.extend((s as u16).to_le_bytes()); }
        out.extend([0, 0]); out.extend(b.numbers.iter().map(|n| *n as u8));
    }
    let sum = crc32(&out); out.extend(sum.to_le_bytes()); out
}
