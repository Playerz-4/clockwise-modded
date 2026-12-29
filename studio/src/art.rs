//! The character creator's pictures and the CWC1 file (see src/custom.h).
use image::{Rgba, RgbaImage};
use std::io::{Read, Write};

pub const W: u32 = 240;
pub const H: u32 = 300;
pub const GROUND: f32 = 292.0;
/// the file's order
pub const PART: [&str; 6] = ["Body", "Head", "Back arm", "Front arm", "Back leg", "Front leg"];
/// back to front
pub const DRAW: [usize; 6] = [2, 4, 0, 5, 1, 3];
/// the order people add them in
pub const ORDER: [usize; 6] = [1, 0, 3, 2, 5, 4];

#[derive(Clone)]
pub struct Part {
    pub img: RgbaImage,
    pub x: f32,
    pub y: f32,
    pub scale: f32,
    pub rot: f32,
    pub flip: bool,
}

pub struct Creature {
    pub slot: Option<usize>,
    pub name: String,
    pub action: i64,
    /// percent of the normal size, 50 to 200
    pub size: i64,
    pub parts: [Option<Part>; 6],
    /// neck, back shoulder, front shoulder, back hip, front hip
    pub joints: [[f32; 2]; 5],
    pub lines: std::collections::HashMap<String, String>,
}

impl Default for Creature {
    fn default() -> Self {
        Creature {
            slot: None,
            name: String::new(),
            action: 1,
            size: 100,
            parts: Default::default(),
            joints: [[120., 122.], [104., 140.], [136., 140.], [108., 205.], [132., 205.]],
            lines: Default::default(),
        }
    }
}

pub fn split(t: &str) -> Vec<String> {
    t.split(['\n', ','])
        .map(|s| s.trim().replace('\t', " "))
        .filter(|s| !s.is_empty())
        .collect()
}

pub fn decode(bytes: &[u8]) -> Option<RgbaImage> {
    Some(shrink(image::load_from_memory(bytes).ok()?.to_rgba8()))
}

pub fn shrink(img: RgbaImage) -> RgbaImage {
    let big = img.width().max(img.height());
    if big <= 900 {
        return img;
    }
    let k = 900.0 / big as f32;
    image::imageops::resize(
        &img,
        ((img.width() as f32 * k).round() as u32).max(1),
        ((img.height() as f32 * k).round() as u32).max(1),
        image::imageops::FilterType::Triangle,
    )
}

/// x0, y0, x1, y1 of what is drawn
pub fn bounds(img: &RgbaImage) -> Option<[u32; 4]> {
    let mut b = [u32::MAX, u32::MAX, 0, 0];
    for (x, y, p) in img.enumerate_pixels() {
        if p[3] > 110 {
            b = [b[0].min(x), b[1].min(y), b[2].max(x + 1), b[3].max(y + 1)];
        }
    }
    (b[2] > 0).then_some(b)
}

/// the drawn part of a picture, and where it was
pub fn trim(img: &RgbaImage) -> Option<(RgbaImage, u32, u32)> {
    let [x0, y0, x1, y1] = bounds(img)?;
    Some((image::imageops::crop_imm(img, x0, y0, x1 - x0, y1 - y0).to_image(), x0, y0))
}

/// make the plain colour around the edge see-through; false = it already is
pub fn clear_background(img: &mut RgbaImage) -> bool {
    let (w, h) = img.dimensions();
    let bg = *img.get_pixel(0, 0);
    if bg[3] < 40 {
        return false;
    }
    let mut seen = vec![false; (w * h) as usize];
    let mut todo: Vec<(u32, u32)> = (0..w).flat_map(|x| [(x, 0), (x, h - 1)]).collect();
    todo.extend((0..h).flat_map(|y| [(0, y), (w - 1, y)]));
    while let Some((x, y)) = todo.pop() {
        let i = (y * w + x) as usize;
        if std::mem::replace(&mut seen[i], true) {
            continue;
        }
        let p = *img.get_pixel(x, y);
        let off: i32 = (0..3).map(|c| (p[c] as i32 - bg[c] as i32).abs()).sum();
        if off > 60 {
            continue;
        }
        img.get_pixel_mut(x, y)[3] = 0;
        if x > 0 { todo.push((x - 1, y)) }
        if x + 1 < w { todo.push((x + 1, y)) }
        if y > 0 { todo.push((x, y - 1)) }
        if y + 1 < h { todo.push((x, y + 1)) }
    }
    true
}

/// what is inside a loop drawn over the picture (points in picture pixels)
pub fn cut(img: &RgbaImage, poly: &[[f32; 2]]) -> RgbaImage {
    let mut out = RgbaImage::new(img.width(), img.height());
    for y in 0..img.height() {
        let fy = y as f32 + 0.5;
        let mut xs: Vec<f32> = (0..poly.len())
            .filter_map(|i| {
                let (a, b) = (poly[i], poly[(i + 1) % poly.len()]);
                ((a[1] <= fy) != (b[1] <= fy)).then(|| a[0] + (fy - a[1]) / (b[1] - a[1]) * (b[0] - a[0]))
            })
            .collect();
        xs.sort_by(f32::total_cmp);
        for pair in xs.chunks_exact(2) {
            let from = (pair[0] - 0.5).ceil().max(0.0) as u32;
            let to = ((pair[1] - 0.5).floor() + 1.0).clamp(0.0, img.width() as f32) as u32;
            for x in from..to {
                out.put_pixel(x, y, *img.get_pixel(x, y));
            }
        }
    }
    out
}

/// premultiplied bilinear sample; outside is see-through
fn sample(img: &RgbaImage, x: f32, y: f32) -> [f32; 4] {
    let (x0, y0) = (x.floor(), y.floor());
    let (ax, ay) = (x - x0, y - y0);
    let mut out = [0.0; 4];
    for q in 0..4 {
        let xx = x0 as i64 + (q & 1);
        let yy = y0 as i64 + (q >> 1);
        if xx < 0 || yy < 0 || xx >= img.width() as i64 || yy >= img.height() as i64 {
            continue;
        }
        let k = (if q & 1 == 1 { ax } else { 1.0 - ax }) * (if q >> 1 == 1 { ay } else { 1.0 - ay });
        let p = img.get_pixel(xx as u32, yy as u32);
        let a = p[3] as f32 / 255.0;
        for c in 0..3 {
            out[c] += k * p[c] as f32 * a;
        }
        out[3] += k * p[3] as f32;
    }
    out
}

fn over(dst: &mut Rgba<u8>, src: [f32; 4]) {
    let sa = src[3] / 255.0;
    if sa <= 0.002 {
        return;
    }
    let da = dst[3] as f32 / 255.0 * (1.0 - sa);
    let a = sa + da;
    for c in 0..3 {
        dst[c] = ((src[c] + dst[c] as f32 * da) / a).round().clamp(0.0, 255.0) as u8;
    }
    dst[3] = (a * 255.0).round().clamp(0.0, 255.0) as u8;
}

/// draws one part where it sits on the 240x300 body
pub fn draw_part(dst: &mut RgbaImage, p: &Part) {
    let (s, c) = p.rot.to_radians().sin_cos();
    let sx = p.scale * if p.flip { -1.0 } else { 1.0 };
    let (hw, hh) = (p.img.width() as f32 / 2.0, p.img.height() as f32 / 2.0);
    let reach = (hw * hw + hh * hh).sqrt() * p.scale + 2.0;
    let n = (1.0 / p.scale).ceil().clamp(1.0, 4.0) as u32;
    let range = |mid: f32, size: u32| ((mid - reach).floor().max(0.0) as u32)..((mid + reach).ceil().clamp(0.0, size as f32) as u32);
    for y in range(p.y, H) {
        for x in range(p.x, W) {
            let mut sum = [0.0; 4];
            for j in 0..n {
                for i in 0..n {
                    let dx = x as f32 + (i as f32 + 0.5) / n as f32 - p.x;
                    let dy = y as f32 + (j as f32 + 0.5) / n as f32 - p.y;
                    let u = (c * dx + s * dy) / sx + hw - 0.5;
                    let v = (-s * dx + c * dy) / p.scale + hh - 0.5;
                    let got = sample(&p.img, u, v);
                    for k in 0..4 {
                        sum[k] += got[k];
                    }
                }
            }
            over(dst.get_pixel_mut(x, y), sum.map(|v| v / (n * n) as f32));
        }
    }
}

pub fn blank() -> RgbaImage {
    RgbaImage::new(W, H)
}

impl Creature {
    pub fn part_canvas(&self, i: usize) -> RgbaImage {
        let mut c = blank();
        if let Some(p) = &self.parts[i] {
            draw_part(&mut c, p);
        }
        c
    }

    pub fn auto_joints(&mut self, i: usize) {
        let Some(b) = bounds(&self.part_canvas(i)) else { return };
        let [x0, y0, x1, y1] = b.map(|v| v as f32);
        let cx = (x0 + x1) / 2.0;
        let top = y0 + 12f32.min((y1 - y0) * 0.15);
        if i == 1 {
            self.joints[0] = [cx, y1 - 8.0];
        } else if i > 1 {
            self.joints[i - 1] = [cx, top];
        }
    }

    pub fn next_empty_part(&self) -> Option<usize> {
        ORDER.into_iter().find(|&i| self.parts[i].is_none())
    }

    /// a picture of just this part, put in its usual place
    pub fn load_part(&mut self, i: usize, img: &RgbaImage) -> bool {
        const PLACE: [[f32; 4]; 6] = [[120., 165., 90., 100.], [120., 75., 110., 100.], [100., 170., 36., 80.],
            [140., 170., 36., 80.], [106., 245., 40., 92.], [134., 245., 40., 92.]];
        let Some((img, ..)) = trim(img) else { return false };
        let [x, y, w, h] = PLACE[i];
        let scale = (w / img.width() as f32).min(h / img.height() as f32);
        self.parts[i] = Some(Part { img, x, y, scale, rot: 0.0, flip: false });
        self.auto_joints(i);
        true
    }

    /// a loop around one part of a whole-body picture
    pub fn crop_part(&mut self, i: usize, sheet: &RgbaImage, poly: &[[f32; 2]]) -> bool {
        let Some((img, tx, ty)) = trim(&cut(sheet, poly)) else { return false };
        let k = (200.0 / sheet.width() as f32).min(270.0 / sheet.height() as f32);
        let left = 120.0 - sheet.width() as f32 * k / 2.0;
        let top = GROUND - sheet.height() as f32 * k;
        let x = left + (tx as f32 + img.width() as f32 / 2.0) * k;
        let y = top + (ty as f32 + img.height() as f32 / 2.0) * k;
        self.parts[i] = Some(Part { img, x, y, scale: k, rot: 0.0, flip: false });
        self.auto_joints(i);
        true
    }

    pub fn flip_all(&mut self) {
        for p in self.parts.iter_mut().flatten() {
            p.x = W as f32 - p.x;
            p.rot = -p.rot;
            p.flip = !p.flip;
        }
        for j in &mut self.joints {
            j[0] = W as f32 - j[0];
        }
    }

    /// front limb to back limb, a little darker
    pub fn copy_limb(&mut self, from: usize, to: usize) -> bool {
        let Some(mut p) = self.parts[from].clone() else { return false };
        for px in p.img.pixels_mut() {
            for c in 0..3 {
                px[c] = (px[c] as f32 * 0.82) as u8;
            }
        }
        self.parts[to] = Some(p);
        self.joints[to - 1] = self.joints[from - 1];
        true
    }

    /// one frame of the preview: each part turns about its joint, then the feet go on the ground
    pub fn preview(&self, canvases: &[RgbaImage], tick: u64) -> RgbaImage {
        let s = (tick as f32 / 3.0).sin();
        let pose: [f32; 6] = match tick / 25 % 3 {
            0 => [0., 0., -22. * s, 22. * s, 28. * s, -28. * s],
            1 => [0., 0., 18., 30., 80., 92.],
            _ => [0., if tick % 6 < 3 { 0. } else { -4. }, 0., if tick % 6 < 3 { 138. } else { 165. }, 0., 0.],
        };
        let mut out = blank();
        for i in DRAW {
            if self.parts[i].is_none() {
                continue;
            }
            let j = if i == 0 { [0.0, 0.0] } else { self.joints[i - 1] };
            let (sn, cs) = pose[i].to_radians().sin_cos();
            for y in 0..H {
                for x in 0..W {
                    let (dx, dy) = (x as f32 + 0.5 - j[0], y as f32 + 0.5 - j[1]);
                    let u = cs * dx + sn * dy + j[0] - 0.5;
                    let v = -sn * dx + cs * dy + j[1] - 0.5;
                    over(out.get_pixel_mut(x, y), sample(&canvases[i], u, v));
                }
            }
        }
        let mut down = blank();
        if let Some(b) = bounds(&out) {
            image::imageops::overlay(&mut down, &out, 0, GROUND as i64 - b[3] as i64);
        }
        down
    }

    /// the file, ready to send as base64
    pub fn file(&self, cats: &[String]) -> Vec<u8> {
        let joints: Vec<String> = self.joints.iter().flatten().map(|v| format!("{v:.1}")).collect();
        let name = self.name.trim().replace(['\n', '\t'], " ");
        let mut out = format!("CWC1\nname={name}\naction={}\nsize={}\njoints={}\n", self.action, self.size, joints.join(","));
        for k in cats {
            let text = self.lines.get(k).map(String::as_str).unwrap_or("");
            out += &format!("{k}={}\n", split(text).join("\t"));
        }
        out.push('\n');
        let mut out = out.into_bytes();
        for i in 0..6 {
            let mut z = flate2::write::DeflateEncoder::new(Vec::new(), flate2::Compression::default());
            let _ = z.write_all(self.part_canvas(i).as_raw());
            let z = z.finish().unwrap_or_default();
            out.extend_from_slice(&(z.len() as u32).to_le_bytes());
            out.extend_from_slice(&z);
        }
        out
    }

    /// opens a saved file again
    pub fn open(data: &[u8]) -> Option<Creature> {
        let body = data.strip_prefix(b"CWC1\n")?;
        let end = body.windows(2).position(|w| w == b"\n\n")?;
        let mut c = Creature::default();
        for line in std::str::from_utf8(&body[..end]).ok()?.split('\n') {
            let Some((k, v)) = line.split_once('=') else { continue };
            match k {
                "name" => c.name = v.to_owned(),
                "action" => c.action = v.parse().unwrap_or(1),
                "size" => c.size = v.parse().unwrap_or(100).clamp(50, 200),
                "joints" => {
                    let n: Vec<f32> = v.split(',').filter_map(|v| v.parse().ok()).collect();
                    if n.len() == 10 {
                        for j in 0..5 {
                            c.joints[j] = [n[2 * j], n[2 * j + 1]];
                        }
                    }
                }
                _ => {
                    c.lines.insert(k.to_owned(), v.replace('\t', "\n"));
                }
            }
        }
        let mut at = end + 2;
        for p in 0..6 {
            let len = u32::from_le_bytes(body.get(at..at + 4)?.try_into().ok()?) as usize;
            at += 4;
            let mut px = Vec::new();
            let mut z = flate2::read::DeflateDecoder::new(body.get(at..at.checked_add(len)?)?).take((W * H * 4) as u64);
            z.read_to_end(&mut px).ok()?;
            at += len;
            let full = RgbaImage::from_raw(W, H, px)?;
            if let Some((img, x, y)) = trim(&full) {
                let (cx, cy) = (x as f32 + img.width() as f32 / 2.0, y as f32 + img.height() as f32 / 2.0);
                c.parts[p] = Some(Part { img, x: cx, y: cy, scale: 1.0, rot: 0.0, flip: false });
            }
        }
        Some(c)
    }
}

const B64: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

pub fn b64(d: &[u8]) -> String {
    let mut out = String::with_capacity(d.len() * 4 / 3 + 4);
    for c in d.chunks(3) {
        let v = (c[0] as u32) << 16 | (*c.get(1).unwrap_or(&0) as u32) << 8 | *c.get(2).unwrap_or(&0) as u32;
        for i in 0..4 {
            out.push(if i <= c.len() { B64[(v >> (18 - 6 * i) & 63) as usize] as char } else { '=' });
        }
    }
    out
}

pub fn unb64(s: &str) -> Vec<u8> {
    let (mut acc, mut bits, mut out) = (0u32, 0, Vec::new());
    for ch in s.bytes() {
        let Some(v) = B64.iter().position(|&b| b == ch) else { continue };
        acc = acc << 6 | v as u32;
        bits += 6;
        if bits >= 8 {
            bits -= 8;
            out.push((acc >> bits) as u8);
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn base64_round_trip() {
        for n in 0..10u8 {
            let d: Vec<u8> = (0..n).collect();
            assert_eq!(unb64(&b64(&d)), d);
        }
    }

    /// CW_OUT=<file>: writes a finished character there, to try on the engine
    #[test]
    fn a_whole_character_for_the_engine() {
        let Some(out) = std::env::var_os("CW_OUT") else { return };
        let cats: Vec<String> = ["idle", "click", "drag", "thrown", "land", "getup", "wake", "pet", "wave", "hi", "bye", "zzz", "window", "ride",
            "stare", "hop", "morning", "night", "comfort", "tag", "catch", "tagend", "knock", "hug", "hugback", "shot", "scared", "mourn",
            "revive", "patch", "doing"].map(String::from).to_vec();
        let mut c = Creature { name: "Ruster".into(), ..Default::default() };
        let pic = RgbaImage::from_pixel(20, 40, Rgba([60, 120, 200, 255]));
        for i in 0..6 {
            assert!(c.load_part(i, &pic));
        }
        for k in &cats {
            c.lines.insert(k.clone(), "hello".into());
        }
        std::fs::write(out, b64(&c.file(&cats))).unwrap();
    }

    #[test]
    fn save_then_open() {
        let mut c = Creature { name: "Test".into(), size: 150, ..Default::default() };
        let pic = RgbaImage::from_pixel(20, 40, Rgba([200, 50, 50, 255]));
        for i in 0..6 {
            assert!(c.load_part(i, &pic));
        }
        c.lines.insert("idle".into(), "hi, there\nyou".into());
        let back = Creature::open(&c.file(&["idle".into()])).unwrap();
        assert_eq!(back.name, "Test");
        assert_eq!(back.size, 150);
        assert_eq!(back.lines["idle"], "hi\nthere\nyou");
        assert!(back.parts.iter().all(Option::is_some));
    }

    #[test]
    fn a_loop_keeps_only_the_inside() {
        let pic = RgbaImage::from_pixel(10, 10, Rgba([1, 2, 3, 255]));
        let got = trim(&cut(&pic, &[[2., 2.], [6., 2.], [6., 8.], [2., 8.]])).unwrap();
        assert_eq!((got.0.width(), got.0.height(), got.1, got.2), (4, 6, 2, 2));
    }
}

/// the text on the clipboard, on one line and without blanks around it
pub fn clip_text() -> Option<String> {
    let t = arboard::Clipboard::new().ok()?.get_text().ok()?;
    let t = t.trim().lines().next()?.trim().to_owned();
    (!t.is_empty()).then_some(t)
}
