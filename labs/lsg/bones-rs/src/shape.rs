//! Solids as signed distance: below zero inside, millimetres outside.
use std::ops::{Add, Mul, Neg, Sub};

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct V(pub f32, pub f32, pub f32);
impl Add for V { type Output = V; fn add(self, o: V) -> V { V(self.0 + o.0, self.1 + o.1, self.2 + o.2) } }
impl Sub for V { type Output = V; fn sub(self, o: V) -> V { V(self.0 - o.0, self.1 - o.1, self.2 - o.2) } }
impl Mul<f32> for V { type Output = V; fn mul(self, k: f32) -> V { V(self.0 * k, self.1 * k, self.2 * k) } }
impl Neg for V { type Output = V; fn neg(self) -> V { self * -1. } }
impl V {
    pub fn dot(self, o: V) -> f32 { self.0 * o.0 + self.1 * o.1 + self.2 * o.2 }
    pub fn cross(self, o: V) -> V { V(self.1 * o.2 - self.2 * o.1, self.2 * o.0 - self.0 * o.2, self.0 * o.1 - self.1 * o.0) }
    pub fn len(self) -> f32 { self.dot(self).sqrt() }
    pub fn unit(self) -> V { self * (1. / self.len().max(1e-9)) }
    pub fn mix(self, o: V, t: f32) -> V { self + (o - self) * t }
    pub fn part(self, axis: usize) -> f32 { [self.0, self.1, self.2][axis] }
}

/// A place and three directions: to the side away from the middle of the body, along the bone, and to the front.
#[derive(Clone, Copy, Debug)]
pub struct Frame { pub at: V, pub side: V, pub up: V, pub front: V, pub unit: f32, pub turn: f32, pub near: f32, pub far: f32, pub low: f32 }
impl Frame {
    /// Along a bone from its upper joint to its lower one. One unit is the length between them.
    pub fn along(top: V, end: V, front: V) -> Frame {
        let up = (top - end).unit();
        let front = (front - up * front.dot(up)).unit();
        Frame { at: top, side: up.cross(front), up, front, unit: (top - end).len(), turn: 0., near: 1., far: 1., low: 1. }
    }
    /// `turn`: degrees by which the lower end is turned about the bone; the shaft between shares it.
    fn turned(&self, height: f32) -> (V, V) {
        let t = ((-height - 0.12) / 0.76).clamp(0., 1.);
        let (s, c) = (self.turn * t * t * (3. - 2. * t)).to_radians().sin_cos();
        (self.side * c + self.front * s, self.front * c - self.side * s)
    }
    /// `low`: how long everything under the middle of the frame is, `far`: how wide the lower end is.
    /// `near`: how much of its usual reach the upper end keeps on the outer side, where a body is slim.
    pub fn point(&self, p: V) -> V {
        let t = (-p.1 / 0.55).clamp(0., 1.); let p = if p.0 > 0. { V(p.0 * (self.near + (1. - self.near) * t * t * (3. - 2. * t)), p.1, p.2) } else { p };
        let t = ((-p.1 - 0.7) / 0.25).clamp(0., 1.); let p = V(p.0 * (1. + (self.far - 1.) * t * t * (3. - 2. * t)), if p.1 < 0. { p.1 * self.low } else { p.1 }, p.2);
        let (side, front) = self.turned(p.1); self.at + (side * p.0 + self.up * p.1 + front * p.2) * self.unit
    }
    /// Back from the body to the frame, for frames without a turn.
    pub fn local(&self, p: V) -> V { let d = p - self.at; V(d.dot(self.side), d.dot(self.up), d.dot(self.front)) * (1. / self.unit) }
}

#[derive(Clone, Debug)]
enum Part { Ball { at: V, half: V, axes: [V; 3] }, Rod { path: Vec<(V, f32)>, flat: V, thin: f32 },
    /// A rod whose flat side faces away from `heart` everywhere; a drum; a bent plate of triangles.
    Block { at: V, half: V, axes: [V; 3], edge: f32 }, Blade { path: Vec<(V, f32)>, heart: V, thin: f32 }, Drum { at: V, half: V, axes: [V; 3], edge: f32, waist: f32 }, Plate { faces: Vec<[V; 3]>, thick: f32 } }

/// Every piece keeps this far from the middle of a seam, mm: the grid rounds sharp corners by about as much.
const SEAM: f32 = 0.2;
/// Parts melted into each other, then hollows taken out. Built in the units of a frame.
#[derive(Clone, Debug)]
pub struct Solid { frame: Frame, steps: Vec<Step>, home: Option<Home> }
/// One step of the build: melt a part in or carve it out. `heart` and `reach` hold it whole, so far steps are passed by.
#[derive(Clone, Debug)]
struct Step { part: Part, melt: f32, carve: bool, heart: V, reach: f32 }
/// The points a piece grows from, and those of its neighbours.
#[derive(Clone, Debug)]
struct Home { own: Vec<V>, others: Vec<V> }

impl Part {
    fn distance(&self, p: V) -> f32 {
        match self {
            Part::Ball { at, half, axes } => {
                let d = p - *at;
                let q = V(d.dot(axes[0]), d.dot(axes[1]), d.dot(axes[2]));
                let n = V(q.0 / half.0, q.1 / half.1, q.2 / half.2);
                let g = V(n.0 / half.0, n.1 / half.1, n.2 / half.2).len();
                let k = n.len();
                if g < 1e-9 { -half.0.min(half.1).min(half.2) } else { k * (k - 1.) / g }
            }
            Part::Block { at, half, axes, edge } => {
                let d = p - *at; let q = V(d.dot(axes[0]).abs() - half.0 + edge, d.dot(axes[1]).abs() - half.1 + edge, d.dot(axes[2]).abs() - half.2 + edge);
                V(q.0.max(0.), q.1.max(0.), q.2.max(0.)).len() + q.0.max(q.1).max(q.2).min(0.) - edge
            }
            Part::Drum { at, half, axes, edge, waist } => {
                let d = p - *at; let (x, y, z) = (d.dot(axes[0]), d.dot(axes[1]), d.dot(axes[2]));
                let slim = 1. - waist * (1. - (y / half.1).powi(2)).max(0.); let (a, b) = (half.0 * slim - edge, half.2 * slim - edge); let n = V(x / a, 0., z / b); let g = V(n.0 / a, 0., n.2 / b).len(); let k = n.len();
                let ring = if g < 1e-9 { -a.min(b) } else { k * (k - 1.) / g }; let cap = y.abs() - (half.1 - edge);
                ring.max(cap).min(0.) + ring.max(0.).hypot(cap.max(0.)) - edge
            }
            Part::Plate { faces, thick } => faces.iter().map(|f| to_face(p, f)).fold(f32::MAX, f32::min) - thick,
            Part::Blade { path, heart, thin } => {
                let mut best = f32::MAX;
                for w in path.windows(2) {
                    let ((a, ra), (b, rb)) = (w[0], w[1]); let e = b - a; let way = e.unit();
                    let t = ((p - a).dot(e) / e.dot(e).max(1e-9)).clamp(0., 1.); let off = p - a - e * t;
                    // out: away from the heart, square to the rod
                    let out = a - *heart; let out = V(out.0, 0., out.2); let out = (out - way * out.dot(way)).unit();
                    let x = off.dot(out); let wide = off - out * x; let r = ra + (rb - ra) * t;
                    let q = V(x / *thin, wide.len(), 0.); let far = q.len();
                    let k = if far > 1e-6 { off.len() / far } else { 1. }; best = best.min((far - r) * k.max(*thin));
                }
                best
            }
            Part::Rod { path, flat, thin } => {
                // A flat rod is a round one seen through a space stretched along `flat`.
                let wide = |v: V| v + *flat * (v.dot(*flat) * (1. / thin - 1.));
                let mut best = f32::MAX;
                for w in path.windows(2) {
                    let ((a, ra), (b, rb)) = (w[0], w[1]);
                    let (d, e) = (wide(p - a), wide(b - a));
                    let t = (d.dot(e) / e.dot(e).max(1e-9)).clamp(0., 1.);
                    let off = d - e * t;
                    let far = off.len();
                    // Back from the stretched space: one step along `flat` is shorter there.
                    let real = (off - *flat * (off.dot(*flat) * (1. - thin))).len();
                    let k = if far > 1e-6 { real / far } else { 1. };
                    best = best.min((far - (ra + (rb - ra) * t)) * k);
                }
                best
            }
        }
    }
}
/// Distance to a triangle.
pub(crate) fn to_face(p: V, [a, b, c]: &[V; 3]) -> f32 {
    let n = (*b - *a).cross(*c - *a).unit(); let mut best = f32::MAX; let mut inside = true;
    for (u, v) in [(a, b), (b, c), (c, a)] {
        let (e, w) = (*v - *u, p - *u); best = best.min((w - e * (w.dot(e) / e.dot(e).max(1e-9)).clamp(0., 1.)).len());
        inside &= e.cross(w).dot(n) >= 0.;
    }
    if inside { (p - *a).dot(n).abs() } else { best }
}
fn melt(a: f32, b: f32, k: f32) -> f32 {
    if k <= 0. { return a.min(b); }
    let h = (k - (a - b).abs()).max(0.) / k;
    a.min(b) - h * h * h * k / 6.
}

impl Solid {
    pub fn new(frame: Frame) -> Solid { Solid { frame, steps: vec![], home: None } }
    fn step(&mut self, part: Part, melt: f32, carve: bool) {
        let around = |p: &mut dyn Iterator<Item = (V, f32)>| { let q: Vec<_> = p.collect(); let c = q.iter().fold(V(0., 0., 0.), |s, x| s + x.0) * (1. / q.len() as f32);
            (c, q.iter().map(|x| (x.0 - c).len() + x.1).fold(0., f32::max)) };
        let (heart, reach) = match &part {
            Part::Ball { at, half, .. } => (*at, half.0.max(half.1).max(half.2)), Part::Drum { at, half, .. } | Part::Block { at, half, .. } => (*at, half.len()),
            Part::Plate { faces, thick } => around(&mut faces.iter().flatten().map(|p| (*p, *thick))),
            Part::Rod { path, .. } | Part::Blade { path, .. } => around(&mut path.iter().copied()),
        };
        self.steps.push(Step { part, melt, carve, heart, reach });
    }
    fn ball_part(&self, at: V, half: V, lean: V) -> Part {
        let f = &self.frame; let (side, front) = f.turned(at.1);
        // lean: degrees about the side, the bone and the front
        let turn = |v: V| {
            let (sa, ca) = lean.0.to_radians().sin_cos(); let v = V(v.0, v.1 * ca - v.2 * sa, v.1 * sa + v.2 * ca);
            let (sb, cb) = lean.1.to_radians().sin_cos(); let v = V(v.0 * cb + v.2 * sb, v.1, -v.0 * sb + v.2 * cb);
            let (sc, cc) = lean.2.to_radians().sin_cos(); let v = V(v.0 * cc - v.1 * sc, v.0 * sc + v.1 * cc, v.2);
            side * v.0 + f.up * v.1 + front * v.2
        };
        Part::Ball { at: f.point(at), half: half * f.unit, axes: [turn(V(1., 0., 0.)), turn(V(0., 1., 0.)), turn(V(0., 0., 1.))] }
    }
    /// An egg: centre, half sizes, lean in degrees; `k` is how far it melts into the rest.
    pub fn ball(mut self, at: V, half: V, lean: V, k: f32) -> Solid {
        let p = self.ball_part(at, half, lean); self.step(p, k * self.frame.unit, false); self
    }
    /// Two eggs, left and right of the middle.
    pub fn pair(self, at: V, half: V, lean: f32, k: f32) -> Solid {
        self.ball(at, half, V(lean, 0., 0.), k).ball(V(-at.0, at.1, at.2), half, V(lean, 0., 0.), k)
    }
    /// A round block standing along the bone, with a soft edge; `waist`: how much slimmer it is half-way up.
    pub fn drum(mut self, at: V, half: V, edge: f32, waist: f32) -> Solid {
        let f = self.frame; let p = Part::Drum { at: f.point(at), half: half * f.unit, axes: [f.side, f.up, f.front], edge: edge * f.unit, waist };
        self.step(p, 0.03 * f.unit, false); self
    }
    /// A bent plate through rows of points.
    pub fn plate<const N: usize>(mut self, rows: &[[V; N]], thick: f32, k: f32) -> Solid {
        const FINE: usize = 6;
        let f = self.frame; let pick = |r: isize, c: isize| rows[r.clamp(0, rows.len() as isize - 1) as usize][c.clamp(0, N as isize - 1) as usize];
        let curve = |p: [V; 4], t: f32| { let [a, b, c, d] = p; b + ((c - a) + ((a * 2. - b * 5. + c * 4. - d) + ((b - c) * 3. + d - a) * t) * t) * (0.5 * t) };
        let at = |i: usize, j: usize| { let (r, c) = (i / FINE, j / FINE); let (u, v) = (i % FINE, j % FINE);
            let row = |r: isize| curve([-1, 0, 1, 2].map(|o| pick(r, c as isize + o)), v as f32 / FINE as f32);
            f.point(curve([-1, 0, 1, 2].map(|o| row(r as isize + o)), u as f32 / FINE as f32)) };
        let mut faces = vec![];
        for i in 0..(rows.len() - 1) * FINE { for j in 0..(N - 1) * FINE {
            let q = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)]; faces.push([q[0], q[1], q[2]]); faces.push([q[0], q[2], q[3]]);
        } }
        self.step(Part::Plate { faces, thick: thick * f.unit }, k * f.unit, false); self
    }
    /// A rod standing on edge around the middle of the body; with `flat` given it lies that way.
    pub fn blade(mut self, points: &[(V, f32)], flat: V, thin: f32, k: f32) -> Solid {
        if flat.len() > 0. { return self.rod(points, flat, thin, k) }
        self = self.rod(points, V(1., 0., 0.), 1., k);
        if let Some(Step { part, .. }) = self.steps.last_mut() && let Part::Rod { path, .. } = part {
            let n = path.len() as f32; let deep = path.iter().fold(0., |s, q| s + q.0.2) / n;
            *part = Part::Blade { path: std::mem::take(path), heart: V(0., 0., deep), thin };
        }
        self
    }
    /// A block with soft edges; `edge` is a share of its smallest half size.
    pub fn block(mut self, at: V, half: V, lean: V, edge: f32, k: f32) -> Solid {
        let Part::Ball { at, half, axes } = self.ball_part(at, half, lean) else { unreachable!() };
        self.step(Part::Block { at, half, axes, edge: edge * half.0.min(half.1).min(half.2) }, k * self.frame.unit, false); self
    }
    pub fn hollow(mut self, at: V, half: V, lean: V, k: f32) -> Solid {
        let p = self.ball_part(at, half, lean); self.step(p, k * self.frame.unit, true); self
    }
    /// A rod through points with a radius at each, on a smooth curve; `thin` flattens it along `flat`.
    pub fn rod(mut self, points: &[(V, f32)], flat: V, thin: f32, k: f32) -> Solid {
        let f = self.frame;
        let n = points.len();
        let get = |i: isize| points[i.clamp(0, n as isize - 1) as usize];
        let mut path = vec![];
        for i in 0..n - 1 {
            for s in 0..6 {
                let t = s as f32 / 6.;
                let c = |a: f32, b: f32, c: f32, d: f32| b + 0.5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a)));
                let q: Vec<_> = (-1..3).map(|j| get(i as isize + j)).collect();
                let at = |h: usize| c(q[0].0.part(h), q[1].0.part(h), q[2].0.part(h), q[3].0.part(h));
                path.push((f.point(V(at(0), at(1), at(2))), c(q[0].1, q[1].1, q[2].1, q[3].1).max(0.2 * q[1].1) * f.unit));
            }
        }
        let last = points[n - 1]; path.push((f.point(last.0), last.1 * f.unit));
        let flat = (f.side * flat.0 + f.up * flat.1 + f.front * flat.2).unit();
        self.step(Part::Rod { path, flat, thin }, k * f.unit, false); self
    }
    /// A crest on the surface: a thin rod that fades out at both ends instead of stopping.
    pub fn crest(self, points: &[(V, f32)], k: f32) -> Solid {
        let n = points.len(); let mut p = vec![(points[0].0.mix(points[1].0, -0.12), 0.12 * points[0].1)];
        p.extend_from_slice(points); p.push((points[n - 1].0.mix(points[n - 2].0, -0.12), 0.12 * points[n - 1].1));
        self.round(&p, k)
    }
    pub fn round(self, points: &[(V, f32)], k: f32) -> Solid { self.rod(points, V(1., 0., 0.), 1., k) }

    pub fn raw(&self, p: V) -> f32 {
        let mut d = 1e6;
        for Step { part, melt: k, carve, heart, reach } in &self.steps {
            let least = (p - *heart).len() - reach;                 // the part is no nearer than this
            if *carve { if -d < least - k { continue } d = -melt(-d, part.distance(p), *k); }
            else { if d < least - k { continue } d = melt(d, part.distance(p), *k); }
        }
        if let Some(h) = &self.home {
            // Seams wind like the teeth of two saws that grew into each other.
            let w = |k| 2. * crate::matter::noise(p * 0.15, k).0 + 1.1 * crate::matter::noise(p * 0.33, k + 3).0 - 1.55; let p = p + V(w(71), w(72), w(73)) * 1.9;
            let near = |q: &[V]| q.iter().map(|s| (*s, (p - *s).dot(p - *s))).min_by(|a, b| a.1.total_cmp(&b.1)).unwrap();
            let (a, b) = (near(&h.own), near(&h.others));
            d = -melt(-d, -(a.1 - b.1) / (2. * (a.0 - b.0).len().max(1.)) - SEAM, 0.8);
        }
        d
    }
    /// Millimetres to the surface; melting bends the scale a little, the slope puts it right.
    pub fn distance(&self, p: V) -> f32 {
        const H: f32 = 0.05; let raw = self.raw(p); let trust = (-(raw / 3.).powi(2)).exp();
        if trust < 0.02 { return raw }
        let s = |a: V| self.raw(p + a * H) - self.raw(p - a * H);
        let g = V(s(V(1., 0., 0.)), s(V(0., 1., 0.)), s(V(0., 0., 1.))).len() / (2. * H);
        raw * (1. + trust * (1. / g.clamp(0.6, 1.7) - 1.))
    }
    /// A box that surely holds the solid, along the directions of its frame.
    pub fn bounds(&self) -> (V, V) {
        let (mut low, mut high) = ([f32::MAX; 3], [f32::MIN; 3]);
        let f = &self.frame;
        for Step { part, melt: k, .. } in self.steps.iter().filter(|s| !s.carve) {
            let mut grow = |c: V, r: [f32; 3]| for (a, d) in [f.side, f.up, f.front].into_iter().enumerate() {
                let x = (c - f.at).dot(d); low[a] = low[a].min(x - r[a] - k / 6.); high[a] = high[a].max(x + r[a] + k / 6.);
            };
            match part {
                Part::Ball { at, half, axes } => grow(*at, [f.side, f.up, f.front].map(|d|
                    ((d.dot(axes[0]) * half.0).powi(2) + (d.dot(axes[1]) * half.1).powi(2) + (d.dot(axes[2]) * half.2).powi(2)).sqrt())),
                Part::Drum { at, half, axes, .. } | Part::Block { at, half, axes, .. } => grow(*at, [f.side, f.up, f.front].map(|d| (0..3).map(|i| (d.dot(axes[i]) * half.part(i)).abs()).sum())),
                Part::Plate { faces, thick } => for q in faces.iter().flatten() { grow(*q, [*thick; 3]) },
                Part::Rod { path, .. } | Part::Blade { path, .. } => for (c, r) in path { grow(*c, [*r; 3]) },
            }
        }
        (V(low[0], low[1], low[2]), V(high[0], high[1], high[2]))
    }
    /// The solid is no nearer than this; quick to tell.
    pub fn apart(&self, p: V) -> f32 { self.steps.iter().filter(|s| !s.carve).map(|s| (p - s.heart).len() - s.reach - s.melt / 6.).fold(f32::MAX, f32::min) }
    /// The piece nearer to its own seeds than to those of any other: seams run half-way between.
    pub fn piece(&self, seeds: &[&[V]], own: usize) -> Solid {
        let put = |q: &[V]| q.iter().map(|p| self.frame.point(*p)).collect::<Vec<_>>();
        let others = seeds.iter().enumerate().filter(|(i, _)| *i != own).flat_map(|(_, q)| put(q)).collect();
        Solid { home: Some(Home { own: put(seeds[own]), others }), ..self.clone() }
    }
    /// Draws the box of a piece in to where the piece really is.
    pub fn tight(&self) -> (V, V) {
        let (low, high) = self.bounds(); if self.home.is_none() { return (low, high) }
        let f = &self.frame; const N: usize = 34; let step = (high - low) * (1. / N as f32); let reach = 0.87 * step.len();
        let (mut a, mut b) = ([f32::MAX; 3], [f32::MIN; 3]);
        for i in 0..=N { for j in 0..=N { for k in 0..=N {
            let q = V(low.0 + step.0 * i as f32, low.1 + step.1 * j as f32, low.2 + step.2 * k as f32);
            if self.raw(f.at + f.side * q.0 + f.up * q.1 + f.front * q.2) < 0.6 * reach { for h in 0..3 { a[h] = a[h].min(q.part(h)); b[h] = b[h].max(q.part(h)); } }
        } } }
        let c = |v: [f32; 3], s: f32| V(v[0] + s * step.0 * 0.5, v[1] + s * step.1 * 0.5, v[2] + s * step.2 * 0.5);
        let (a, b) = (c(a, -1.), c(b, 1.)); (V(a.0.max(low.0), a.1.max(low.1), a.2.max(low.2)), V(b.0.min(high.0), b.1.min(high.1), b.2.min(high.2)))
    }
    pub fn pieced(&self) -> bool { self.home.is_some() }
    pub fn thin(&self) -> bool { self.home.is_some() || self.steps.iter().any(|s| matches!(s.part, Part::Plate { .. })) }
    pub fn frame(&self) -> Frame { self.frame }
}
