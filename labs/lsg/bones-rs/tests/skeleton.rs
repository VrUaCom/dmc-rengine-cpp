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
