//! lsg-bones <body.json> <out.bones> [<folder for pictures>]
//! lsg-bones check <file.bones> <body.json>
//! lsg-bones draw <file.bones> <body.json> <folder for pictures>
use lsg_bones::{body::Joints, check, field, grow, picture::{View, draw}, shape::V};

/// Views of the whole and of its parts.
fn pictures(bones: &[field::Field], j: &Joints, folder: &str) -> Result<(), String> {
    let y = V(0., 1., 0.); let (x, z) = (V(1., 0., 0.), V(0., 0., 1.));
    let show = |name: &str, only: &[&str], middle: V, right: V, height: f32, w: usize, h: usize| {
        let some: Vec<_> = bones.iter().filter(|b| only.contains(&b.part)).map(|b| field::Field { name: b.name.clone(), numbers: b.numbers.clone(), ..*b }).collect();
        std::fs::write(format!("{folder}/{name}.ppm"), draw(&some, &View { middle, right, up: y, height }, w, h)).map_err(|e| format!("{folder}: {e}"))
    };
    // The whole of it: bones of the left side are seen in the mirror as those of the right.
    let same = |b: &field::Field, s: f32| { let m = |v: V| V(v.0 * s, v.1, v.2); field::Field { name: b.name.clone(), numbers: b.numbers.clone(), middle: m(b.middle), axes: b.axes.map(m), ..*b } };
    let both: Vec<_> = bones.iter().flat_map(|b| if b.name.ends_with('L') { vec![same(b, 1.), same(b, -1.)] } else { vec![same(b, 1.)] }).collect();
    let mid = j.at("head")?.mix(j.at("l-ankle")?, 0.47);
    for (k, right) in [("front", x), ("back", -x), ("side", -z)] {
        std::fs::write(format!("{folder}/whole-{k}.ppm"), draw(&both, &View { middle: V(0., mid.1, mid.2), right, up: y, height: 1800. }, 1040, 1700)).map_err(|e| format!("{folder}: {e}"))?;
    }
    let (hip, ankle, sh, hand) = (j.at("l-upper-leg")?, j.at("l-ankle")?, j.at("l-shoulder")?, j.at("l-finger-3-4")?);
    for (k, right) in [("front", x), ("back", -x), ("side", -z), ("inner", z)] {
        show(&format!("leg-{k}"), &["thigh", "shank"], hip.mix(ankle, 0.5), right, 960., 380, 1100)?;
        show(&format!("arm-{k}"), &["upper", "fore", "hand", "girdle"], sh.mix(hand, 0.47), right, 560., 620, 760)?;
        show(&format!("trunk-{k}"), &["trunk", "girdle"], hip.mix(sh, 0.55) * 1. + V(-hip.0.mul_add(0.45, 0.55 * sh.0), 20., 0.), right, 760., 560, 940)?;
        show(&format!("skull-{k}"), &["skull"], j.at("head")? + V(0., 22., 18.), right, 270., 560, 640)?;
        show(&format!("hand-{k}"), &["hand", "fore"], sh.mix(hand, 0.83), right, 260., 520, 640)?;
        show(&format!("foot-{k}"), &["foot", "shank"], ankle + V(5., -40., 60.), right, 260., 560, 520)?;
    }
    Ok(())
}
fn run() -> Result<(), String> {
    let a: Vec<String> = std::env::args().skip(1).collect();
    if a.len() == 3 && a[0] == "check" {
        let data = std::fs::read(&a[1]).map_err(|e| format!("{}: {e}", a[1]))?; let text = std::fs::read_to_string(&a[2]).map_err(|e| format!("{}: {e}", a[2]))?;
        println!("{}", check::check(&field::read(&data)?, data.len(), &Joints::read(&text)?, 300).text()); return Ok(())
    }
    if a.len() == 4 && a[0] == "draw" {
        let data = std::fs::read(&a[1]).map_err(|e| format!("{}: {e}", a[1]))?; let text = std::fs::read_to_string(&a[2]).map_err(|e| format!("{}: {e}", a[2]))?;
        return pictures(&field::read(&data)?, &Joints::read(&text)?, &a[3])
    }
    if a.len() < 2 { return Err("usage: lsg-bones <body.json> <out.bones> [<folder for pictures>] | lsg-bones check <file.bones> <body.json>".into()) }
    let text = std::fs::read_to_string(&a[0]).map_err(|e| format!("{}: {e}", a[0]))?;
    let t = std::time::Instant::now(); let bones = grow(&Joints::read(&text)?)?;
    let bytes = field::write(&bones); std::fs::write(&a[1], &bytes).map_err(|e| format!("{}: {e}", a[1]))?;
    println!("{} bones, {} bytes, {:.2} s", bones.len(), bytes.len(), t.elapsed().as_secs_f32());
    if let Some(folder) = a.get(2) { pictures(&bones, &Joints::read(&text)?, folder)?; }
    Ok(())
}
fn main() -> std::process::ExitCode { match run() { Ok(()) => std::process::ExitCode::SUCCESS, Err(e) => { eprintln!("lsg-bones: {e}"); std::process::ExitCode::FAILURE } } }
