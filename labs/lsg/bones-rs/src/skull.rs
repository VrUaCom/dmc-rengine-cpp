//! The skull: one form, parted by its seams into bones; the jaw, the teeth and the bone under the tongue.
//! The head is measured on the body itself: eyes, the crown and the back of the skin. One unit is the height from chin to crown.
use crate::{body::Joints, limbs::Named, shape::{Frame, Solid, V}};
const O: V = V(0., 0., 0.);
const UP: V = V(0., 1., 0.);
const FRONT: V = V(0., 0., 1.);
const ACROSS: V = V(1., 0., 0.);

/// What the vault and the face have in common. The middle of the frame lies between the eyes; `front` looks ahead.
fn whole(f: Frame, wide: f32, back: f32, nose: f32) -> Solid {
    let mut s = Solid::new(f)
        // the vault: forehead, crown, back of the head
        .ball(V(0., 0.215, back * 0.5), V(wide, 0.258, 0.49 * -back + 0.015), V(-1., 0., 0.), 0.05)
        .ball(V(0., 0.205, -0.085), V(wide * 0.88, 0.216, 0.178), O, 0.17)
        .ball(V(0., 0.13, back * 0.78), V(wide * 0.92, 0.19, 0.17), O, 0.14)
        .ball(V(0., -0.03, back * 0.68), V(wide * 0.87, 0.13, 0.22), V(8., 0., 0.), 0.1)
        // brows and the bridge of the nose
        .rod(&[(V(-0.2, 0.05, 0.015), 0.027), (V(-0.1, 0.092, 0.07), 0.027), (V(0., 0.075, 0.09), 0.033), (V(0.1, 0.092, 0.07), 0.027), (V(0.2, 0.05, 0.015), 0.027)], FRONT, 0.85, 0.08)
        // upper jaw
        .ball(V(0., -0.18, 0.015), V(0.116, 0.13, 0.1), O, 0.05)
        .ball(V(0., -0.247, 0.0), V(0.126, 0.042, 0.115), O, 0.04);
    for q in [1., -1.] {
        s = s
            // the floor of the skull behind the eyes
            .ball(V(q * 0.13, -0.03, -0.17), V(0.075, 0.095, 0.11), O, 0.06)
            // rim of the eye and the cheek
            .rod(&[(V(q * 0.21, 0.055, 0.0), 0.024), (V(q * 0.218, -0.03, -0.01), 0.021), (V(q * 0.185, -0.108, 0.02), 0.026), (V(q * 0.095, -0.115, 0.066), 0.021), (V(q * 0.046, -0.02, 0.078), 0.02), (V(q * 0.055, 0.055, 0.085), 0.022)], FRONT, 0.95, 0.03)
            .ball(V(q * 0.185, -0.13, 0.005), V(0.038, 0.044, 0.027), V(0., q * -20., 0.), 0.05)
            // the cheek slopes into the upper jaw
            .plate(&[[V(q * 0.195, -0.14, 0.0), V(q * 0.14, -0.14, 0.05), V(q * 0.08, -0.12, 0.075)], [V(q * 0.145, -0.2, -0.005), V(q * 0.12, -0.205, 0.045), V(q * 0.075, -0.2, 0.08)]], 0.017, 0.04)
            // the lump behind the ear
            .ball(V(q * 0.205, -0.115, -0.325), V(0.032, 0.066, 0.045), V(-14., 0., q * -8.), 0.05)
            // wings behind the upper jaw
            .rod(&[(V(q * 0.06, -0.09, -0.12), 0.024), (V(q * 0.068, -0.2, -0.1), 0.02), (V(q * 0.07, -0.265, -0.085), 0.014)], FRONT, 0.7, 0.03)
            .ball(V(q * 0.045, -0.128, -0.39), V(0.028, 0.026, 0.05), V(0., q * 22., 0.), 0.02)
            .rod(&[(V(q * 0.013, 0.06, 0.1 + nose), 0.02), (V(q * 0.014, 0.005, 0.12 + nose), 0.018), (V(q * 0.018, -0.044, 0.143 + nose), 0.015)], FRONT, 0.8, 0.02)
            .rod(&[(V(q * 0.032, 0.04, 0.095 + nose), 0.02), (V(q * 0.039, -0.045, 0.118 + nose), 0.019), (V(q * 0.068, -0.15, 0.09), 0.018)], FRONT, 0.9, 0.03);
    }
    s = s.ball(V(0., -0.215, 0.118), V(0.012, 0.018, 0.016), O, 0.02)
        // inside: the room of the brain, floor falling in steps to the back
        .hollow(V(0., 0.219, back * 0.5), V(wide - 0.025, 0.235, 0.49 * -back - 0.01), V(-1., 0., 0.), 0.03)
        .hollow(V(0., 0.205, -0.085), V(wide * 0.88 - 0.025, 0.191, 0.152), O, 0.05)
        .hollow(V(0., 0.025, back * 0.68), V(wide * 0.72, 0.14, 0.2), V(8., 0., 0.), 0.05)
        .hollow(V(0., -0.08, back * 0.62), V(0.066, 0.1, 0.078), O, 0.012)
        // the pear-shaped opening of the nose and the way back
        .hollow(V(0., -0.128, 0.12), V(0.053, 0.072, 0.09), V(12., 0., 0.), 0.012).hollow(V(0., -0.14, -0.02), V(0.05, 0.078, 0.15), O, 0.02);
    for q in [1., -1.] {
        s = s.hollow(V(q * 0.13, -0.022, 0.04), V(0.079, 0.074, 0.1), V(0., q * 18., q * -8.), 0.016)
            .hollow(V(q * 0.095, -0.012, -0.05), V(0.04, 0.04, 0.08), V(0., q * 22., 0.), 0.02)
            // behind the arch and the hollow of the temple
            .hollow(V(q * 0.205, -0.09, -0.12), V(0.032, 0.12, 0.09), O, 0.02)
            .hollow(V(q * (wide + 0.012), 0.03, -0.08), V(0.04, 0.12, 0.11), V(0., q * 12., 0.), 0.06)
            .hollow(V(q * 0.21, -0.115, -0.275), V(0.032, 0.022, 0.03), O, 0.012)
            .hollow(V(q * 0.255, -0.07, -0.315), V(0.05, 0.02, 0.018), O, 0.008)
            // the room inside the upper jaw
            .hollow(V(q * 0.095, -0.175, 0.0), V(0.034, 0.055, 0.05), O, 0.01)
            // the thin wall between the eye, the brain and the temple
            .plate(&[[V(q * 0.205, 0.09, -0.04), V(q * 0.236, 0.1, -0.11), V(q * 0.262, 0.09, -0.2)], [V(q * 0.175, -0.01, -0.045), V(q * 0.185, -0.01, -0.11), V(q * 0.21, -0.02, -0.2)], [V(q * 0.15, -0.085, -0.06), V(q * 0.165, -0.085, -0.11), V(q * 0.19, -0.08, -0.2)]], 0.011, 0.05)
            // the wall between the eye and the nose, thin as paper
            .plate(&[[V(q * 0.045, 0.06, 0.06), V(q * 0.05, 0.06, 0.0), V(q * 0.045, 0.055, -0.08)], [V(q * 0.052, -0.02, 0.07), V(q * 0.056, -0.02, 0.0), V(q * 0.05, -0.02, -0.08)], [V(q * 0.06, -0.1, 0.05), V(q * 0.064, -0.1, 0.0), V(q * 0.058, -0.09, -0.08)]], 0.008, 0.015)
            // the arch from the cheek to the ear
            .rod(&[(V(q * 0.19, -0.115, 0.0), 0.028), (V(q * 0.248, -0.1, -0.1), 0.017), (V(q * 0.25, -0.085, -0.19), 0.017), (V(q * 0.222, -0.075, -0.27), 0.024)], ACROSS, 0.55, 0.03);
    }
    s
}

/// The jaw: one bent plate from hinge to hinge, thicker at its lower edge.
fn jaw(f: Frame) -> Solid {
    let low = [V(0., -0.485, 0.088), V(0.055, -0.482, 0.074), V(0.105, -0.465, 0.0), V(0.146, -0.428, -0.1), V(0.176, -0.37, -0.215)];
    let high = [V(0., -0.418, 0.09), V(0.05, -0.416, 0.075), V(0.1, -0.402, 0.0), V(0.13, -0.372, -0.08), V(0.17, -0.31, -0.2)];
    let row = |p: &[V; 5]| -> [V; 9] { std::array::from_fn(|i| if i < 4 { let q = p[4 - i]; V(-q.0, q.1, q.2) } else { p[i - 4] }) };
    let round = |p: &[V; 5], r: f32| row(p).map(|q| (q, r));
    let mut s = Solid::new(f).plate(&[row(&low), row(&high)], 0.019, 0.02).rod(&round(&low, 0.0225), UP, 1., 0.03).rod(&round(&high, 0.024)[1..8], UP, 1., 0.02)
        .ball(V(0., -0.475, 0.1), V(0.045, 0.03, 0.022), O, 0.04);
    for q in [1., -1.] {
        s = s.plate(&[[V(q * 0.18, -0.36, -0.23), V(q * 0.165, -0.385, -0.15), V(q * 0.148, -0.4, -0.08)], [V(q * 0.194, -0.28, -0.25), V(q * 0.178, -0.28, -0.17), V(q * 0.162, -0.3, -0.1)], [V(q * 0.21, -0.18, -0.255), V(q * 0.2, -0.215, -0.19), V(q * 0.178, -0.185, -0.13)]], 0.014, 0.03)
            .ball(V(q * 0.21, -0.145, -0.265), V(0.036, 0.02, 0.021), V(0., q * 14., 0.), 0.03)
            .rod(&[(V(q * 0.17, -0.23, -0.12), 0.016), (V(q * 0.182, -0.135, -0.13), 0.011)], ACROSS, 0.7, 0.02);
    }
    s
}

/// Half an arch of seven teeth: how far along the arch, half-width, half-depth, height of the crown, roots.
const TEETH: [(f32, f32, f32, f32, i32); 7] = [(0.09, 0.019, 0.016, 0.044, 1), (0.255, 0.0155, 0.0155, 0.04, 1), (0.4, 0.0175, 0.019, 0.046, 1), (0.525, 0.0155, 0.021, 0.036, 1), (0.64, 0.0155, 0.021, 0.034, 2), (0.79, 0.023, 0.0245, 0.032, 2), (0.96, 0.0225, 0.0235, 0.03, 2)];
fn tooth(f: Frame, i: usize, upper: bool, q: f32) -> Solid {
    let (t, w, d, high, roots) = TEETH[i]; let high = if upper { 1.6 } else { 1.35 } * high; let w = if upper || i > 1 { w } else { w * 0.72 };
    // The arch is half an ellipse; the lower one is a little smaller.
    let a = t * 1.42; let (rx, rz) = if upper { (0.118, 0.17) } else { (0.111, 0.16) };
    let at = V(q * rx * a.sin(), 0., -0.075 + rz * a.cos()); let out = V(q * a.sin() / rx, 0., a.cos() / rz).unit();
    // The bite curves up towards the back teeth.
    let bite = -0.33 + 0.034 * t * t; let way = if upper { 1. } else { -1. };
    let to = |x: f32, y: f32, z: f32| { let side = V(out.2, 0., -out.0); at + side * x + out * z + UP * (bite + way * y) };
    let turn = out.0.atan2(out.2).to_degrees(); let front = i < 3;
    let mut s = Solid::new(f).ball(to(0., high * 0.55, 0.), V(w * 0.94, high * 0.52, d * 0.94), V(0., turn, 0.), 0.012);
    if front { s = s.ball(to(0., high * 0.22, -d * 0.1), V(w, high * 0.3, d * 0.42), V(0., turn, 0.), 0.014); }
    else { for (x, z) in [(1., 1.), (-1., 1.), (1., -1.), (-1., -1.)] { s = s.ball(to(x * w * 0.46, high * 0.16, z * d * 0.46), V(w * 0.52, high * 0.24, d * 0.5), V(0., turn, 0.), 0.01); } }
    for k in 0..roots { let x = if roots == 1 { 0. } else { (k as f32 - 0.5) * w }; let long = if i == 2 { 0.085 } else { 0.065 };
        s = s.round(&[(to(x, high * 0.8, 0.), d * 0.62), (to(x * 0.9, high + long * 0.5, -d * 0.2), d * 0.45), (to(x * 0.7, high + long, -d * 0.45), d * 0.16)], 0.008); }
    s
}

pub fn skull(j: &Joints) -> Result<Vec<Named>, String> {
    let (eye, head) = (j.at("l-eye")?, j.at("head")?);
    let near: Vec<V> = j.skin().iter().flatten().copied().filter(|p| p.1 > head.1 - 60. && p.0.abs() < 110.).collect();
    let crown = near.iter().map(|p| p.1).fold(f32::MIN, f32::max);
    let hind = near.iter().filter(|p| p.1 > eye.1 - 10.).map(|p| p.2).fold(f32::MAX, f32::min);
    let side = near.iter().filter(|p| p.1 > eye.1 + 42. && p.2 < eye.2 - 40.).map(|p| p.0).fold(0., f32::max);
    // Eyes stand half-way between chin and crown; six millimetres of scalp lie over the vault.
    let unit = 2. * (crown - eye.1); let mut f = Frame { at: V(0., eye.1, eye.2 - 0.02 * unit), side: ACROSS, up: UP, front: FRONT, unit, turn: 0., near: 1., far: 1., low: 1. };
    let (wide, back) = ((side - 4.) / unit, (hind + 11. - f.at.2) / unit);
    // The lower face ends eleven millimetres above the skin of the chin; the root of the nose lies five under it.
    if let Some(y) = j.chin(eye.1 - 0.345 * unit) { f.low = ((eye.1 - y - 11.) / (0.508 * unit)).clamp(0.8, 1.15); }
    let nose = j.front(eye.1 + 0.01 * unit).map_or(0., |z| ((z - 5. - f.at.2) / unit - 0.134).clamp(-0.05, 0.));
    let s = whole(f, wide, back, nose); let mut out = vec![];
    let mut add = |name: &str, solid: Solid| out.push(Named { name: name.into(), part: "skull", solid });
    // Seams: every bone keeps what is nearest to its seed.
    let two = |v: &[V]| -> [Vec<V>; 2] { [v.to_vec(), v.iter().map(|p| V(-p.0, p.1, p.2)).collect()] };
    let mut seeds: Vec<(String, Vec<V>)> = vec![
        ("front".into(), vec![V(0., 0.32, 0.06), V(0.13, 0.26, 0.04), V(-0.13, 0.26, 0.04), V(0., 0.12, 0.08), V(0.12, 0.11, 0.06), V(-0.12, 0.11, 0.06), V(0.2, 0.09, 0.02), V(-0.2, 0.09, 0.02), V(0.22, 0.22, -0.06), V(-0.22, 0.22, -0.06)]),
        ("occ".into(), vec![V(0., 0.1, back * 1.02), V(0.13, 0.04, back * 0.95), V(-0.13, 0.04, back * 0.95), V(0.24, -0.13, back * 0.81), V(-0.24, -0.13, back * 0.81), V(0., -0.08, back * 0.8), V(0.04, -0.09, back * 0.55), V(-0.04, -0.09, back * 0.55)]),
        ("sphen".into(), vec![V(0., -0.05, -0.17), V(0.2, 0.03, -0.11), V(-0.2, 0.03, -0.11), V(0.07, -0.19, -0.12), V(-0.07, -0.19, -0.12)]),
        ("ethm".into(), vec![V(0., -0.02, 0.0), V(0., -0.06, 0.03)]),
    ];
    for (name, at) in [("par", vec![V(0.14, 0.42, back * 0.5), V(0.27, 0.23, back * 0.42), V(0.31, 0.08, back * 0.69), V(0.22, 0.15, back * 0.9), V(0.14, 0.3, back * 0.88)]), ("temp", vec![V(0.27, -0.01, back * 0.42), V(0.28, -0.12, back * 0.6), V(0.21, -0.1, back * 0.6), V(0.25, -0.085, -0.2)]),
        ("zyg", vec![V(0.2, -0.1, 0.02), V(0.21, 0.0, 0.01), V(0.245, -0.1, -0.1)]), ("max", vec![V(0.08, -0.2, 0.06), V(0.07, -0.09, 0.09), V(0.05, -0.02, 0.09), V(0.09, -0.29, 0.02)]),
        ("nas", vec![V(0.016, 0.0, 0.135)]), ("lac", vec![V(0.06, -0.03, 0.045)]), ("pal", vec![V(0.05, -0.16, -0.12), V(0.04, -0.235, -0.09)])] {
        for (mark, q) in ["A", "B"].into_iter().zip(two(&at)) { seeds.push((format!("{name}{mark}"), q)); }
    }
    let points: Vec<&[V]> = seeds.iter().map(|s| s.1.as_slice()).collect();
    for (i, (name, _)) in seeds.iter().enumerate() { add(name, s.piece(&points, i)); }
    for (name, q) in [("conA", 1.), ("conB", -1.)] {
        add(name, Solid::new(f).rod(&[(V(q * 0.042, -0.165, 0.055), 0.012), (V(q * 0.034, -0.18, 0.0), 0.016), (V(q * 0.036, -0.17, -0.065), 0.011)], ACROSS, 0.5, 0.01));
    }
    add("vomer", Solid::new(f).plate(&[[V(0., -0.06, -0.1), V(0., -0.09, 0.02)], [V(0., -0.23, -0.07), V(0., -0.23, 0.08)]], 0.0075, 0.01));
    add("jaw", jaw(f));
    let y = -0.53; let back_h = j.front(f.point(V(0., y, 0.)).1).map_or(-0.032, |z| ((z - f.at.2) / unit - 0.15).min(-0.1)); add("hyoid", Solid::new(f).rod(&[(V(-0.075, y + 0.035, back_h - 0.138), 0.011), (V(-0.06, y + 0.01, back_h - 0.058), 0.012), (V(-0.028, y, back_h - 0.008), 0.018), (V(0., y, back_h), 0.022), (V(0.028, y, back_h - 0.008), 0.018), (V(0.06, y + 0.01, back_h - 0.058), 0.012), (V(0.075, y + 0.035, back_h - 0.138), 0.011)], FRONT, 0.6, 0.01));
    for (row, upper) in [("u", true), ("l", false)] { for (first, q) in [(0, 1.), (7, -1.)] { for i in 0..7 { add(&format!("t{row}{}", first + i), tooth(f, i, upper, q)); } } }
    Ok(out)
}
