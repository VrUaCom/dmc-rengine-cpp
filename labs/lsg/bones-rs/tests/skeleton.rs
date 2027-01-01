//! The skeletons of both bodies: whole, under the skin, and no bone inside another.
use lsg_bones::{body::Joints, check::check, field, grow};

fn body(name: &str) -> (Joints, Vec<field::Field>) {
    let path = format!("{}/../asg/{name}.json", env!("CARGO_MANIFEST_DIR"));
    let j = Joints::read(&std::fs::read_to_string(path).unwrap()).unwrap(); let b = grow(&j).unwrap(); (j, b)
}
fn holds(name: &str) {
    let (j, bones) = body(name); let file = field::write(&bones);
    let again = field::read(&file).unwrap(); assert_eq!(again.len(), 182); assert_eq!(field::write(&again), file);
    for b in &bones { assert!(b.volume > 5., "{} has no volume", b.name); }
    let r = check(&again, file.len(), &j, 150); println!("{}", r.text());
    assert!(r.inside.is_empty(), "bones in each other: {:?}", r.inside);
    assert!((r.outside as f32) < 0.005 * r.points as f32, "bones out of the skin: {:?}", r.out);
    assert!(r.out.iter().all(|o| o.1 < 8.), "a bone far out of the skin: {:?}", r.out);
}
#[test] fn of_the_woman() { holds("ada") }
#[test] fn of_the_man() { holds("male") }
#[test] fn damaged_files_are_refused() {
    assert!(field::read(b"LSB1").is_err()); let mut f = field::write(&[]); assert!(field::read(&f).is_ok()); f[5] ^= 1; assert!(field::read(&f).is_err());
    assert!(Joints::read("{}").is_err()); assert!(Joints::read(r#"{"J":{"a":[1,2]}}"#).is_err());
    assert!(grow(&Joints::read(r#"{"J":{"head":[0,1,2]}}"#).unwrap()).is_err());
}

/// The shader is held to the same table by asg/check-surface.mjs.
#[test]
fn the_surface_keeps_its_formulas() {
    let kept = include_str!("../matter.points"); let now = lsg_bones::matter::table(); let mut open = 0;
    for (a, b) in kept.lines().zip(now.lines()).skip(1) {
        let n = |s: &str| s.split(' ').map(|x| x.parse::<f32>().unwrap()).collect::<Vec<_>>(); let (a, b) = (n(a), n(b)); assert!(a.iter().zip(&b).all(|(x, y)| (x - y).abs() < 0.002), "{a:?} {b:?}"); if a[10] > 0. { open += 1 }
    }
    assert!(kept.lines().count() == now.lines().count() && open >= 12);
}
/// Slope of the noise against its values, and an even spread.
#[test]
fn the_noise_is_smooth_and_even() {
    use lsg_bones::{matter::noise, shape::V}; let (mut sum, mut worst) = (0., 0f32); let e = 0.01;
    for i in 0..4000 { let p = V(i as f32 * 0.37, i as f32 * -0.61, i as f32 * 0.173); let (v, s) = noise(p, 9); sum += v; assert!((0. ..=1.).contains(&v));
        let d = V(noise(p + V(e, 0., 0.), 9).0 - noise(p - V(e, 0., 0.), 9).0, noise(p + V(0., e, 0.), 9).0 - noise(p - V(0., e, 0.), 9).0, noise(p + V(0., 0., e), 9).0 - noise(p - V(0., 0., e), 9).0) * (0.5 / e); worst = worst.max((d - s).len()); }
    assert!((sum / 4000. - 0.5).abs() < 0.02 && worst < 0.12, "{} {worst}", sum / 4000.);
}
/// Weights and lengths a grown person has.
#[test]
fn a_thigh_bone_weighs_as_much_as_it_should() {
    let text = std::fs::read_to_string("../asg/ada.json").unwrap(); let bones = lsg_bones::grow(&lsg_bones::body::Joints::read(&text).unwrap()).unwrap();
    let m = lsg_bones::measure::measure(bones.iter().find(|b| b.name == "femL").unwrap());
    assert!((390. ..480.).contains(&m.length) && (350. ..800.).contains(&m.weight) && m.solid < 0.7 * m.volume, "{} mm, {} g, {} of {} cm3", m.length, m.weight, m.solid, m.volume);
}
