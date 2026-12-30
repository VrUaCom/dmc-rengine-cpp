//! Bones of the left arm and leg. Every size is a share of the length between the joints of the bone, so a body
//! of other proportions gets a skeleton of its own. The forms are written by hand: no scan is read here.
//! A point is (away from the middle of the body, up along the bone, to the front).
use crate::{body::Joints, shape::{Frame, Solid, V}};

pub struct Named { pub name: String, pub part: &'static str, pub solid: Solid }
type Bones = Result<Vec<Named>, String>;
const O: V = V(0., 0., 0.);
const FRONT: V = V(0., 0., 1.);
const ACROSS: V = V(1., 0., 0.);

fn femur(f: Frame) -> Solid {
    Solid::new(f)
        .round(&[(V(0.108, -0.06, -0.012), 0.036), (V(0.104, -0.16, 0.004), 0.036), (V(0.085, -0.32, 0.024), 0.0325), (V(0.062, -0.5, 0.033), 0.0315), (V(0.04, -0.68, 0.026), 0.033), (V(0.022, -0.82, 0.008), 0.036), (V(0.006, -0.92, -0.004), 0.046)], 0.02)
        // the shaft flattens and widens towards the knee
        .rod(&[(V(0.042, -0.66, 0.014), 0.026), (V(0.026, -0.78, 0.0), 0.043), (V(0.01, -0.87, -0.008), 0.06), (V(0.002, -0.94, -0.01), 0.076)], FRONT, 0.5, 0.05)
        // neck and head, turned a little to the front
        .rod(&[(V(0.012, -0.008, 0.002), 0.036), (V(0.05, -0.036, -0.004), 0.031), (V(0.104, -0.085, -0.014), 0.042)], FRONT, 0.86, 0.04)
        .ball(O, V(0.055, 0.055, 0.055), O, 0.012)
        // greater and lesser trochanter, the crest between them
        .ball(V(0.137, -0.052, -0.018), V(0.026, 0.05, 0.044), V(8., 0., 8.), 0.05)
        .ball(V(0.118, -0.018, -0.034), V(0.019, 0.026, 0.024), V(0., 0., 20.), 0.03)
        .ball(V(0.074, -0.142, -0.032), V(0.019, 0.026, 0.019), O, 0.04)
        .crest(&[(V(0.118, -0.03, -0.046), 0.011), (V(0.1, -0.085, -0.046), 0.012), (V(0.078, -0.13, -0.038), 0.012)], 0.03)
        // the rough line behind the shaft, parting below into two edges
        .crest(&[(V(0.11, -0.17, -0.028), 0.01), (V(0.088, -0.32, -0.009), 0.009), (V(0.065, -0.5, -0.001), 0.0095), (V(0.045, -0.66, -0.008), 0.008)], 0.024)
        // the two condyles, their bumps at the sides, the groove of the kneecap
        .ball(V(-0.05, -0.978, -0.024), V(0.033, 0.047, 0.068), V(0., -7., 0.), 0.05)
        .ball(V(0.049, -0.976, -0.02), V(0.034, 0.045, 0.067), V(0., 6., 0.), 0.05)
        .ball(V(0.004, -0.945, 0.012), V(0.065, 0.045, 0.036), O, 0.05)
        .ball(V(0.036, -0.95, 0.036), V(0.026, 0.036, 0.018), O, 0.03)
        .ball(V(-0.03, -0.955, 0.03), V(0.024, 0.032, 0.016), O, 0.03)
        .ball(V(-0.079, -0.95, -0.018), V(0.016, 0.022, 0.024), O, 0.03)
        .ball(V(0.078, -0.955, -0.018), V(0.013, 0.02, 0.022), O, 0.03)
        .hollow(V(0.001, -1.0, -0.062), V(0.02, 0.052, 0.062), V(-12., 0., 0.), 0.018)
        .hollow(V(0.004, -0.96, 0.066), V(0.016, 0.05, 0.018), O, 0.03)
}
fn kneecap(f: Frame) -> Solid {
    Solid::new(f)
        .ball(V(0.014, -0.975, 0.07), V(0.045, 0.043, 0.021), O, 0.02)
        .ball(V(0.014, -1.012, 0.067), V(0.02, 0.026, 0.014), O, 0.03)
        .hollow(V(0.046, -0.97, 0.031), V(0.05, 0.04, 0.024), V(0., 14., 0.), 0.01)
        .hollow(V(-0.026, -0.97, 0.031), V(0.05, 0.04, 0.022), V(0., -16., 0.), 0.01)
}
fn tibia(f: Frame) -> Solid {
    Solid::new(f)
        // the plateau, wider than deep, under the two condyles
        .ball(V(-0.05, -0.074, -0.014), V(0.048, 0.038, 0.062), V(-6., 0., 0.), 0.03)
        .ball(V(0.052, -0.074, -0.016), V(0.05, 0.037, 0.056), V(-6., 0., 0.), 0.05)
        .round(&[(V(0.0, -0.09, -0.008), 0.072), (V(0.0, -0.15, 0.002), 0.052), (V(0.004, -0.22, 0.008), 0.037), (V(0.006, -0.34, 0.008), 0.0275), (V(0.004, -0.52, 0.002), 0.0235), (V(0.0, -0.7, -0.004), 0.0215), (V(-0.004, -0.85, -0.002), 0.025), (V(-0.008, -0.94, 0.), 0.036)], 0.05)
        // a three-sided shaft: the sharp front edge, the inner and the outer one
        .crest(&[(V(0.004, -0.165, 0.052), 0.013), (V(0.008, -0.28, 0.04), 0.0085), (V(0.008, -0.46, 0.027), 0.007), (V(0.0, -0.64, 0.018), 0.0065), (V(-0.014, -0.8, 0.015), 0.007)], 0.03)
        .crest(&[(V(-0.046, -0.13, -0.016), 0.014), (V(-0.022, -0.36, -0.01), 0.009), (V(-0.02, -0.6, -0.01), 0.008), (V(-0.024, -0.84, -0.006), 0.009)], 0.035)
        .crest(&[(V(0.045, -0.13, -0.026), 0.014), (V(0.026, -0.4, -0.01), 0.008), (V(0.018, -0.7, -0.01), 0.007), (V(0.022, -0.9, -0.006), 0.01)], 0.035)
        // where the kneecap ligament holds; the two spines between the condyles
        .ball(V(0.006, -0.148, 0.054), V(0.022, 0.034, 0.014), V(10., 0., 0.), 0.035)
        .ball(V(-0.011, -0.038, -0.016), V(0.008, 0.02, 0.016), O, 0.02)
        .ball(V(0.011, -0.038, -0.018), V(0.008, 0.018, 0.014), O, 0.02)
        // the lower end and the inner ankle
        .ball(V(-0.004, -0.945, 0.), V(0.044, 0.03, 0.04), O, 0.04)
        .ball(V(-0.052, -0.985, 0.004), V(0.017, 0.036, 0.03), V(0., 0., 5.), 0.03)
        .hollow(V(-0.056, -0.018, -0.012), V(0.044, 0.022, 0.05), O, 0.012)
        .hollow(V(0.054, -0.02, -0.014), V(0.04, 0.02, 0.044), O, 0.012)
        .hollow(V(0.008, -0.995, 0.0), V(0.04, 0.02, 0.07), O, 0.02)
        .hollow(V(0.058, -0.95, -0.002), V(0.014, 0.05, 0.026), O, 0.016)
}
fn fibula(f: Frame) -> Solid {
    Solid::new(f)
        .ball(V(0.098, -0.108, -0.05), V(0.023, 0.03, 0.024), O, 0.02)
        .ball(V(0.106, -0.082, -0.058), V(0.011, 0.018, 0.012), O, 0.02)
        .round(&[(V(0.098, -0.13, -0.05), 0.0135), (V(0.094, -0.2, -0.046), 0.0105), (V(0.086, -0.36, -0.038), 0.0115), (V(0.076, -0.54, -0.03), 0.0125), (V(0.068, -0.74, -0.022), 0.0105), (V(0.066, -0.88, -0.014), 0.012), (V(0.066, -0.96, -0.01), 0.016)], 0.03)
        .crest(&[(V(0.098, -0.2, -0.034), 0.006), (V(0.09, -0.45, -0.018), 0.006), (V(0.078, -0.75, -0.008), 0.006)], 0.02)
        .ball(V(0.068, -0.985, -0.012), V(0.017, 0.056, 0.027), V(4., 0., 0.), 0.03)
        .hollow(V(0.05, -1.03, -0.036), V(0.01, 0.018, 0.012), O, 0.01)
}

fn humerus(f: Frame) -> Solid {
    Solid::new(f)
        .round(&[(V(0.012, -0.04, 0.), 0.062), (V(0.03, -0.15, 0.), 0.042), (V(0.03, -0.3, 0.002), 0.0365), (V(0.022, -0.5, 0.002), 0.034), (V(0.012, -0.7, 0.), 0.032), (V(0.004, -0.84, -0.002), 0.031)], 0.03)
        // the ball looks in and back; its anatomic neck is a shallow ring
        .ball(V(-0.012, 0.004, -0.014), V(0.077, 0.077, 0.075), O, 0.012)
        .ball(V(0.064, -0.018, -0.004), V(0.033, 0.06, 0.05), V(0., 0., 8.), 0.04)
        .ball(V(0.03, -0.045, 0.054), V(0.022, 0.04, 0.022), V(0., 0., 6.), 0.035)
        .hollow(V(0.054, -0.07, 0.066), V(0.011, 0.11, 0.013), V(0., 0., 4.), 0.022)
        .crest(&[(V(0.03, -0.08, 0.05), 0.01), (V(0.026, -0.2, 0.034), 0.008)], 0.03)
        .crest(&[(V(0.07, -0.09, 0.044), 0.011), (V(0.056, -0.2, 0.03), 0.009), (V(0.056, -0.38, 0.012), 0.013), (V(0.044, -0.46, 0.008), 0.009)], 0.04)
        // edges above the elbow
        .rod(&[(V(0.03, -0.64, -0.004), 0.018), (V(0.05, -0.8, -0.002), 0.02), (V(0.072, -0.92, -0.002), 0.024)], FRONT, 0.6, 0.04)
        .rod(&[(V(-0.002, -0.68, -0.004), 0.018), (V(-0.032, -0.83, -0.004), 0.02), (V(-0.07, -0.935, -0.012), 0.026)], FRONT, 0.6, 0.04)
        .ball(V(0., -0.93, 0.), V(0.08, 0.05, 0.022), O, 0.05)
        .ball(V(-0.092, -0.948, -0.016), V(0.024, 0.026, 0.022), O, 0.035)
        .ball(V(0.082, -0.945, -0.002), V(0.018, 0.028, 0.02), O, 0.035)
        // the spool for the ulna and the small ball for the radius
        .rod(&[(V(-0.062, -0.99, 0.004), 0.044), (V(-0.034, -0.984, 0.006), 0.036), (V(0.004, -0.982, 0.008), 0.037)], ACROSS, 1., 0.04)
        .ball(V(0.04, -0.976, 0.016), V(0.034, 0.037, 0.038), O, 0.035)
        .hollow(V(-0.032, -0.915, -0.036), V(0.042, 0.042, 0.027), O, 0.016)
        .hollow(V(-0.032, -0.92, 0.034), V(0.028, 0.026, 0.02), O, 0.016)
}
fn ulna(f: Frame) -> Solid {
    Solid::new(f)
        // the hook of the elbow around the spool
        .round(&[(V(-0.05, 0.05, -0.05), 0.034), (V(-0.05, 0.0, -0.062), 0.04), (V(-0.046, -0.06, -0.046), 0.046), (V(-0.04, -0.13, -0.022), 0.038)], 0.04)
        .ball(V(-0.05, 0.064, -0.028), V(0.032, 0.02, 0.03), O, 0.03)
        .ball(V(-0.046, -0.066, 0.034), V(0.04, 0.026, 0.044), V(24., 0., 0.), 0.05)
        .round(&[(V(-0.04, -0.12, -0.018), 0.035), (V(-0.042, -0.26, -0.008), 0.026), (V(-0.05, -0.46, 0.006), 0.0235), (V(-0.062, -0.66, 0.006), 0.021), (V(-0.075, -0.84, -0.002), 0.019), (V(-0.08, -0.93, -0.006), 0.026)], 0.04)
        .crest(&[(V(-0.02, -0.15, -0.012), 0.012), (V(-0.018, -0.34, 0.002), 0.0095), (V(-0.032, -0.6, 0.006), 0.009), (V(-0.055, -0.82, 0.), 0.009)], 0.03)
        .ball(V(-0.08, -0.945, -0.004), V(0.034, 0.026, 0.034), O, 0.02)
        .ball(V(-0.098, -0.968, -0.026), V(0.011, 0.026, 0.011), O, 0.02)
        .hollow(V(-0.05, 0.0, 0.01), V(0.055, 0.044, 0.044), O, 0.012)
}
fn radius(f: Frame) -> Solid {
    Solid::new(f)
        .rod(&[(V(0.062, -0.074, 0.018), 0.046), (V(0.062, -0.1, 0.017), 0.045)], ACROSS, 1., 0.012)
        .round(&[(V(0.062, -0.1, 0.017), 0.026), (V(0.056, -0.15, 0.016), 0.025), (V(0.05, -0.22, 0.018), 0.026), (V(0.07, -0.4, 0.024), 0.0255), (V(0.08, -0.56, 0.022), 0.026), (V(0.07, -0.74, 0.012), 0.028), (V(0.046, -0.88, 0.006), 0.038)], 0.02)
        .ball(V(0.024, -0.2, 0.014), V(0.02, 0.045, 0.024), O, 0.03)
        .crest(&[(V(0.036, -0.27, 0.018), 0.01), (V(0.044, -0.46, 0.02), 0.009), (V(0.044, -0.66, 0.014), 0.009), (V(0.02, -0.86, 0.004), 0.012)], 0.03)
        .ball(V(0.03, -0.935, 0.004), V(0.06, 0.045, 0.04), V(0., 0., -8.), 0.04)
        .ball(V(0.082, -0.968, 0.006), V(0.02, 0.034, 0.028), V(0., 0., 8.), 0.03)
        .ball(V(0.03, -0.93, -0.036), V(0.01, 0.032, 0.013), O, 0.025)
        .hollow(V(0.062, -0.036, 0.018), V(0.034, 0.02, 0.034), O, 0.01)
        .hollow(V(0.03, -1.0, 0.004), V(0.05, 0.034, 0.038), V(0., 0., -10.), 0.012)
        .hollow(V(-0.05, -0.945, 0.), V(0.018, 0.03, 0.03), O, 0.012)
}

/// The collar bone: from the chest end to the shoulder end, an S seen from above.
pub fn collar(chest: V, tip: V) -> Solid {
    // here `up` runs along the bone towards the chest
    let f = Frame::along(chest, tip, FRONT);
    Solid::new(f)
        .rod(&[(V(0., -0.04, 0.), 0.092), (V(0.002, -0.12, 0.02), 0.075), (V(0.004, -0.3, 0.046), 0.055), (V(0.002, -0.5, 0.038), 0.051), (V(0., -0.7, -0.02), 0.056)], FRONT, 0.92, 0.02)
        .rod(&[(V(0., -0.68, -0.012), 0.056), (V(0., -0.84, -0.05), 0.08), (V(0., -0.96, -0.03), 0.08)], ACROSS, 0.52, 0.04)
        .ball(V(-0.028, -0.82, -0.06), V(0.016, 0.05, 0.024), O, 0.03)
}

/// A long bone of the hand or the foot: a cup or a block above, a waist, a rolling head below.
/// `wide`: half-width of the head as a share of the length; `cup`: phalanx (true) or metacarpal (false).
fn finger(f: Frame, wide: f32, cup: bool, last: bool) -> Solid {
    let w = wide; let top = -0.12 * w;
    let mut s = Solid::new(f)
        .rod(&[(V(0., top - 0.5 * w, 0.05 * w), 0.8 * w), (V(0., -0.3, 0.2 * w), 0.72 * w), (V(0., -0.52, 0.25 * w), 0.64 * w), (V(0., -0.75, 0.1 * w), 0.66 * w), (V(0., -1. + 0.7 * w, 0.), 0.7 * w)], FRONT, if cup { 0.74 } else { 0.95 }, 0.5 * w)
        .block(V(0., top - 0.4 * w, 0.), V(w, 0.5 * w, if cup { 0.78 * w } else { 0.95 * w }), O, 0.8, 0.7 * w);
    if last {
        // the last one ends in a flat spade under the nail
        s = s.ball(V(0., -1. + 0.5 * w, 0.), V(0.68 * w, 0.6 * w, 0.4 * w), O, 0.6 * w);
    } else if cup {
        s = s.ball(V(-0.4 * w, -1. + 0.55 * w, 0.), V(0.44 * w, 0.55 * w, 0.6 * w), O, 0.5 * w).ball(V(0.4 * w, -1. + 0.55 * w, 0.), V(0.44 * w, 0.55 * w, 0.6 * w), O, 0.5 * w);
    } else {
        s = s.ball(V(0., -1. + 0.72 * w, -0.05 * w), V(0.8 * w, 0.8 * w, 0.95 * w), O, 0.6 * w);
    }
    if cup { s = s.hollow(V(0., 0.5 * w, 0.), V(1.1 * w, 0.66 * w, 0.9 * w), O, 0.25 * w); }
    s
}


/// The small bones of the wrist, as eggs in the frame of the hand; one unit is from the wrist to the middle knuckle.
/// Name, centre, half sizes, lean about the palm's normal.
const WRIST: [(&str, V, V, f32); 8] = [
    ("scaphL", V(0.105, -0.075, 0.012), V(0.062, 0.088, 0.06), -38.), ("lunatL", V(-0.005, -0.055, 0.0), V(0.058, 0.066, 0.068), 0.),
    ("triqL", V(-0.115, -0.09, 0.0), V(0.052, 0.064, 0.056), 28.), ("pisiL", V(-0.125, -0.1, 0.085), V(0.038, 0.044, 0.036), 0.),
    ("trapmL", V(0.185, -0.185, 0.035), V(0.055, 0.056, 0.056), -30.), ("trapdL", V(0.105, -0.205, 0.0), V(0.044, 0.05, 0.06), 0.),
    ("capitL", V(0.018, -0.195, 0.0), V(0.054, 0.098, 0.066), 0.), ("hamatL", V(-0.085, -0.195, 0.0), V(0.056, 0.074, 0.06), 14.),
];
/// The bones between heel and toes. The frame lies level: `up` to the heel, `front` to the top of the foot, one unit from
/// the ankle to the middle ball. `h`: height of the ankle over the sole; heights are shares of it.
fn hindfoot(f: Frame, h: f32, heel: f32) -> Vec<(&'static str, Solid)> {
    let s = || Solid::new(f); let p = |x: f32, y: f32, z: f32| V(x, y, z * h); let b = |x: f32, y: f32, z: f32| V(x, y * heel, z * h);
    vec![
        ("talusL", s().ball(p(0.0, 0.06, -0.02), V(0.115, 0.15, 0.12), O, 0.05).block(p(0.0, 0.05, -0.08), V(0.1, 0.115, 0.09), O, 0.9, 0.06).rod(&[(p(-0.03, 0.0, -0.1), 0.085), (p(-0.075, -0.06, -0.15), 0.088)], ACROSS, 1., 0.06)
            .ball(p(0.015, 0.16, -0.18), V(0.07, 0.08, 0.05), O, 0.08).ball(p(0.1, 0.05, -0.17), V(0.055, 0.06, 0.055), O, 0.07).hollow(p(0.0, 0.08, 0.29), V(0.03, 0.17, 0.05), O, 0.06)),
        ("calcL", s().rod(&[(b(0.075, 0.27, -0.48), 0.11), (b(0.065, 0.15, -0.39), 0.1), (p(0.07, 0.06, -0.33), 0.105), (p(0.1, -0.03, -0.35), 0.085)], ACROSS, 0.82, 0.05)
            .block(b(0.075, 0.31, -0.49), V(0.095, 0.075, 0.15), V(-10., 0., 0.), 1., 0.1).ball(p(-0.045, 0.03, -0.27), V(0.065, 0.08, 0.032), O, 0.06)
            .block(p(0.105, -0.04, -0.36), V(0.075, 0.045, 0.075), O, 0.9, 0.06).ball(b(0.035, 0.26, -0.74), V(0.055, 0.075, 0.035), O, 0.06).hollow(p(-0.085, 0.13, -0.52), V(0.06, 0.18, 0.09), O, 0.06)),
        ("navicL", s().block(p(-0.055, -0.165, -0.18), V(0.112, 0.062, 0.095), V(0., 0., -8.), 1., 0.04).ball(p(-0.145, -0.13, -0.27), V(0.035, 0.055, 0.045), O, 0.06)
            .hollow(p(-0.06, -0.06, -0.14), V(0.1, 0.075, 0.085), O, 0.03)),
        ("cuboiL", s().block(p(0.115, -0.175, -0.42), V(0.088, 0.118, 0.09), V(0., 0., 12.), 0.7, 0.04).hollow(p(0.11, -0.2, -0.63), V(0.1, 0.025, 0.03), O, 0.03)),
        ("cune1L", s().block(p(-0.125, -0.3, -0.33), V(0.062, 0.088, 0.115), V(0., 0., 4.), 0.7, 0.04)),
        ("cune2L", s().block(p(-0.035, -0.29, -0.26), V(0.05, 0.072, 0.09), O, 0.6, 0.04)),
        ("cune3L", s().block(p(0.045, -0.285, -0.31), V(0.054, 0.09, 0.09), V(0., 0., 6.), 0.6, 0.04)),
    ]
}

pub fn leg(j: &Joints) -> Bones {
    let (hip, knee, ankle) = (j.at("l-upper-leg")?, j.at("l-knee")?, j.at("l-ankle")?);
    let toe = |k: usize, i: usize| j.inside(&format!("l-toe-{k}-{i}"), V(0., 1., 0.));
    let ball = toe(3, 1)?;
    let ahead = V(ball.0 - ankle.0, 0., ball.2 - ankle.2).unit();
    let (mut thigh, mut shank) = (Frame::along(hip, knee, FRONT), Frame::along(knee, ankle, FRONT.mix(ahead, 0.5)));
    if let Some((room, _)) = j.sides(hip - V(0., 0.05 * thigh.unit, 0.02 * thigh.unit)) { thigh.near = ((room - 8.) / (0.163 * thigh.unit)).clamp(0.6, 1.); }
    if let Some((a, b)) = j.sides(ankle + shank.up * (0.01 * shank.unit)) { shank.far = ((a - 4.) / (0.087 * shank.unit)).min((b - 4.) / (0.069 * shank.unit)).clamp(0.65, 1.); }
    let mut out = vec![];
    let mut add = |name: &str, part, solid| out.push(Named { name: name.into(), part, solid });
    add("femL", "thigh", femur(thigh)); add("patL", "thigh", kneecap(thigh));
    add("tibL", "shank", tibia(shank)); add("fibL", "shank", fibula(shank));
    let foot = Frame::along(ankle, V(ball.0, ankle.1, ball.2), V(0., 1., 0.));
    // 0.4 of a unit is the usual way to the back of the bone; seven millimetres of heel pad and skin stay behind it.
    let heel = j.heel(ankle).map_or(1., |d| (((d - 7.) / foot.unit - 0.105) / 0.295).clamp(0.45, 1.25));
    let high = j.floor(ankle).map_or(0.55, |d| d / foot.unit);
    for (name, solid) in hindfoot(foot, high, heel) { add(name, "foot", solid); }
    for k in 1..=5 {
        let side = [-0.125, -0.045, 0.03, 0.09, 0.155][k - 1]; let from = [-0.395, -0.37, -0.38, -0.31, -0.26][k - 1]; let level = [-0.36, -0.25, -0.3, -0.4, -0.48][k - 1] * high;
        let count = if k == 1 { 2 } else { 3 };
        // The big toe has two bones, the others three; the body bends each at joints of its own.
        let p: Vec<V> = (1..=4).map(|i| toe(k, i.min(if k == 1 { 3 } else { 4 }))).collect::<Result<_, _>>()?;
        // The knuckle lies behind the web of the toes.
        let base = foot.point(V(side, from, level)); let p = { let mut p = p; let back = if k == 1 { [0.18, 0.11, 0.1, 0.1] } else { [0.135, 0.03, 0., 0.] }; for (q, d) in p.iter_mut().zip(back) { *q = *q - ahead * (d * foot.unit); } p }; let w = [0.135, 0.08, 0.08, 0.08, 0.085][k - 1];
        let mut mt = finger(Frame::along(base, p[0], V(0., 1., 0.)), w, false, false);
        if k == 5 { mt = mt.rod(&[(V(0.06, -0.06, -0.03), 0.065), (V(0.12, 0.05, -0.05), 0.045)], ACROSS, 1., 0.06); }   // the spur at the outer edge
        add(&format!("mt{k}L"), "foot", mt);
        for i in 0..count {
            // Flesh and nail go on beyond the last bone.
            let f = Frame::along(p[i], p[i].mix(p[i + 1], if i + 1 == count { 0.8 } else { 1. }), V(0., 1., 0.));
            let w = [[0.27, 0.27, 0.], [0.24, 0.3, 0.34], [0.24, 0.3, 0.34], [0.25, 0.32, 0.34], [0.26, 0.33, 0.34]][k - 1][i];
            add(&format!("toe{k}{}L", i + 1), "foot", finger(f, w, true, i + 1 == count));
        }
    }
    Ok(out)
}
pub fn arm(j: &Joints) -> Bones {
    let (shoulder, elbow, wrist) = (j.at("l-shoulder")?, j.at("l-elbow")?, j.at("l-hand")?);
    // The joint of a body lies in the middle of its flesh; the bones lie nearer to the back of the elbow, the side without muscles.
    let elbow = { let arm = elbow - shoulder; let way = arm.unit(); let up = V(0., 1., 0.); elbow + (up - way * up.dot(way)).unit() * (0.026 * arm.len()) };
    let (little, fore) = (j.at("l-finger-5-1")?, j.at("l-finger-2-1")?);
    let along = (elbow - wrist).unit();
    // The elbow bends to the front in the plane of both halves of the arm.
    let bent = wrist - elbow; let up = (shoulder - elbow).unit(); let bend = bent - up * bent.dot(up);
    let upper = Frame::along(shoulder, elbow, if bend.len() > 0.05 * bent.len() { bend } else { FRONT });
    let mut lower = Frame::along(elbow, wrist, upper.side.cross(along));
    // Side of the hand: from the little finger to the forefinger. The palm is in front when the arm hangs with it forward;
    // here it looks elsewhere, and the two bones of the forearm share that turn.
    let thumb = fore - little; let thumb = (thumb - along * thumb.dot(along)).unit();
    lower.turn = thumb.dot(lower.front).atan2(thumb.dot(lower.side)).to_degrees();
    let palm = thumb.cross(along).unit();
    let mut out = vec![];
    let mut add = |name: &str, part, solid| out.push(Named { name: name.into(), part, solid });
    add("hL", "upper", humerus(upper)); add("ulL", "fore", ulna(lower)); add("radL", "fore", radius(lower));
    let joint = |k: usize, i: usize| j.inside(&format!("l-finger-{k}-{i}"), palm);
    let hand = Frame::along(wrist, joint(3, 1)?, palm);
    for (name, at, half, lean) in WRIST {
        let mut s = Solid::new(hand).block(at, half * 1.08, V(0., 0., lean), 0.75, 0.03);
        if name == "hamatL" { s = s.ball(V(-0.075, -0.225, 0.075), V(0.02, 0.032, 0.05), O, 0.04); }
        if name == "scaphL" { s = s.hollow(V(0.03, -0.14, 0.), V(0.05, 0.075, 0.06), O, 0.02); }
        if name == "lunatL" { s = s.hollow(V(0.01, -0.135, 0.), V(0.05, 0.05, 0.07), O, 0.02); }
        add(name, "hand", s);
    }
    for k in 1..=5 {
        let p = [joint(k, 1)?, joint(k, 2)?, joint(k, 3)?, joint(k, 4)?];
        if k == 1 {
            // The thumb looks across the palm.
            let nail = palm.mix(-thumb, 0.6);
            add("mc0L", "hand", finger(Frame::along(p[0].mix(hand.point(V(0.215, -0.24, 0.05)), 0.85), p[1], nail), 0.17, false, false));
            for i in 1..3 { add(&format!("f0{i}L"), "hand", finger(Frame::along(p[i], p[i].mix(p[i + 1], if i == 2 { 0.84 } else { 1. }), nail), [0.215, 0.23][i - 1], true, i == 2)); }
            continue;
        }
        let base = hand.point(V([0.115, 0.015, -0.065, -0.125][k - 2], [-0.27, -0.3, -0.28, -0.27][k - 2], 0.));
        add(&format!("mc{}L", k - 1), "hand", finger(Frame::along(base, p[0], palm), [0.112, 0.112, 0.105, 0.105][k - 2], false, false));
        for i in 0..3 { add(&format!("f{}{}L", k - 1, i + 1), "hand", finger(Frame::along(p[i], p[i].mix(p[i + 1], if i == 2 { 0.84 } else { 1. }), palm), [0.22, 0.225, 0.22][i], true, i == 2)); }
    }
    Ok(out)
}
