//! Numbers of a bone, summed over its formula: length, bend, volume, weight, middle of the weight, how hard it is to turn.
use crate::{field::Field, matter::{self, Bone}, shape::V};

pub struct Measure { pub length: f32, pub bend: f32, pub volume: f32, pub solid: f32, pub weight: f32, pub middle: V, pub turn: f32 }
/// Weight of living crust and of marrow, grams in a cubic centimetre.
const CRUST: f32 = 1.9; const MARROW: f32 = 0.98;
pub fn measure(b: &Field) -> Measure {
    let bone = Bone::of(b); let soft = b.name.starts_with("cost") || b.name.starts_with("disc");
    let step = (b.volume.max(1.) / 60000.).cbrt().clamp(0.2, 1.); let span = [0, 1, 2].map(|i| ((b.size[i] as f32 - 3.) * b.cell / step) as i32 / 2 + 1);
    let (mut all, mut solid, mut sum, mut mass, mut square) = (0u32, 0u32, V(0., 0., 0.), 0f64, 0f64);
    let mut slices: std::collections::BTreeMap<i32, (V, f32)> = Default::default(); let (mut low, mut high) = (f32::MAX, f32::MIN);
    for i in -span[0]..=span[0] { for k in -span[1]..=span[1] { for m in -span[2]..=span[2] {
        let p = b.middle + (b.axes[0] * i as f32 + b.axes[1] * k as f32 + b.axes[2] * m as f32) * step; let d = b.distance(p); if d >= 0. { continue }
        all += 1; let hard = soft || matter::inside(p, -d, bone.ends(p), bone.seed) < 0.; if hard { solid += 1; }
        let w = if soft { 1.1 } else if hard { CRUST } else { MARROW }; let v = p - b.middle; let along = v.dot(bone.axis);
        low = low.min(along); high = high.max(along); sum = sum + v * w; mass += w as f64; square += (w * v.dot(v)) as f64;
        let s = slices.entry((along / (bone.half * 0.1)).round() as i32).or_insert((V(0., 0., 0.), 0.)); s.0 = s.0 + v; s.1 += 1.;
    } } }
    let cube = step.powi(3) / 1000.; let c = sum * (1. / (mass as f32).max(1e-6));
    // The bend: how far the middle line leaves the straight way between its ends.
    let line: Vec<V> = slices.values().map(|s| s.0 * (1. / s.1)).collect(); let (a, z) = (line[0], line[line.len() - 1]); let way = (z - a).unit();
    let bend = line.iter().map(|p| { let v = *p - a; (v - way * v.dot(way)).len() }).fold(0., f32::max);
    Measure { length: high - low + step, bend, volume: all as f32 * cube, solid: solid as f32 * cube, weight: mass as f32 * cube, middle: b.middle + c, turn: (square as f32 - mass as f32 * c.dot(c)) * cube }
}
pub fn table(bones: &[Field]) -> String {
    let mut out = String::from("name      length mm  bend mm  volume cm3  hard cm3  weight g  middle of the weight, mm        turning g cm2\n"); let mut all = 0.;
    for b in bones { let m = measure(b); let two = if b.name.ends_with('L') { 2. } else { 1. }; all += two * m.weight;
        out += &format!("{:8} {:10.1} {:8.1} {:11.2} {:9.2} {:9.2}  {:8.1} {:8.1} {:8.1} {:14.1}\n", b.name, m.length, m.bend, m.volume, m.solid, m.weight, m.middle.0, m.middle.1, m.middle.2, m.turn / 100.); }
    out + &format!("Both sides together: {:.2} kg\n", all / 1000.)
}
