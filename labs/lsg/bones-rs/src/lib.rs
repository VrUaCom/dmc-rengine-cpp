//! The skeleton of the living body, grown from the joints of a body alone.
pub mod body;
pub mod check;
pub mod field;
pub mod limbs;
pub mod matter;
pub mod measure;
pub mod picture;
pub mod shape;
pub mod skull;
pub mod trunk;

/// Every bone that is written so far, as the engine reads it.
pub fn grow(joints: &body::Joints) -> Result<Vec<field::Field>, String> {
    let mut bones = limbs::leg(joints)?; bones.extend(limbs::arm(joints)?); bones.extend(trunk::trunk(joints)?); bones.extend(skull::skull(joints)?);
    let bones = &bones;
    Ok(std::thread::scope(|s| {
        let work: Vec<_> = bones.iter().map(|b| s.spawn(move || {
            let (low, high) = b.solid.bounds(); let long = (high - low).len();
            let c = (low + high) * 0.5; let f = b.solid.frame(); let c = f.at + f.side * c.0 + f.up * c.1 + f.front * c.2; let r = long / 2.;
            // Pieces of one skull are parted by their seams already.
            let near: Vec<_> = bones.iter().filter(|o| o.name != b.name && !(o.solid.pieced() && b.solid.pieced()) && o.solid.apart(c) < r + 2.).map(|o| &o.solid).collect();
            field::Field::of(&b.name, b.part, &b.solid, &near, if ["iliumL", "scL"].contains(&b.name.as_str()) { 115_000 } else if b.solid.thin() { 80_000 } else if long > 200. || b.name == "sac" { 60_000 } else if long > 90. { 20_000 } else { 9_000 }, if b.solid.thin() { 1.6 } else { 0.7 })
        })).collect();
        work.into_iter().map(|t| t.join().unwrap()).collect()
    }))
}
