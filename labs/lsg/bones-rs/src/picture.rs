//! A plain picture of the fields, to look at: one ray for each point, parallel, light from the viewer's shoulder.
use crate::{field::Field, shape::V};

pub struct View { pub middle: V, pub right: V, pub up: V, pub height: f32 }
pub fn draw(bones: &[Field], view: &View, w: usize, h: usize) -> Vec<u8> {
    let look = view.right.cross(view.up) * -1.; let px = view.height / h as f32;
    let round: Vec<(V, f32)> = bones.iter().map(|b| (b.middle, b.corner.len())).collect();
    let light = (view.right * -0.5 + view.up * 0.6 - look).unit();
    let rows: Vec<Vec<u8>> = std::thread::scope(|s| {
        let n = std::thread::available_parallelism().map_or(1, |n| n.get());
        let work: Vec<_> = (0..n).map(|t| { let round = &round; s.spawn(move || {
            (t * h / n..(t + 1) * h / n).flat_map(|y| (0..w).flat_map(move |x| {
                let from = view.middle + view.right * ((x as f32 - w as f32 / 2.) * px) + view.up * ((h as f32 / 2. - y as f32) * px);
                let mut best = f32::MAX; let mut tone = [18u8, 27, 40];
                for (b, (c, r)) in bones.iter().zip(round) {
                    let d = from - *c; let along = -d.dot(look); let off2 = d.dot(d) - along * along;
                    if off2 > r * r { continue }
                    let half = (r * r - off2).sqrt(); let mut t = along - half;
                    while t < (along + half).min(best) {
                        let q = b.distance(from + look * t);
                        if q < 0.05 {
                            let p = from + look * t; let g = |a: V| b.distance(p + a * 0.3) - b.distance(p - a * 0.3);
                            let n = V(g(V(1., 0., 0.)), g(V(0., 1., 0.)), g(V(0., 0., 1.))).unit();
                            let l = 0.25 + 0.75 * n.dot(light).max(0.); best = t;
                            tone = [(238. * l) as u8, (226. * l) as u8, (203. * l) as u8]; break
                        }
                        t += (q * 0.8).max(0.05);
                    }
                }
                tone
            }).collect::<Vec<_>>()).collect::<Vec<u8>>()
        }) }).collect();
        work.into_iter().map(|t| t.join().unwrap()).collect()
    });
    let mut out = format!("P6\n{w} {h}\n255\n").into_bytes(); out.extend(rows.concat()); out
}
