//! Debug builds only: CLOCKWISE_SHOTS=<folder> saves a picture of every page (from egui's own frame, never the
//! desktop) and closes. CLOCKWISE_SHOT_SHEET=<png> gives the creator a picture to show.
use crate::{App, Tab};
use eframe::egui;

pub struct Shots {
    dir: std::path::PathBuf,
    page: usize,
    frames: u32,
    got: std::sync::Arc<std::sync::Mutex<Option<std::sync::Arc<egui::ColorImage>>>>,
}

impl Shots {
    pub fn from_env() -> Option<Shots> {
        Some(Shots { dir: std::env::var_os("CLOCKWISE_SHOTS")?.into(), page: 0, frames: 0, got: Default::default() })
    }

    pub fn step(&mut self, app: &mut App, ctx: &egui::Context) {
        const PAGES: [(&str, Tab, usize); 15] = [("mods", Tab::Mods, 0), ("perms", Tab::Perms, 0), ("tut1", Tab::Ai, 1), ("tut10", Tab::Ai, 10), ("ai", Tab::Ai, 0), ("updates", Tab::Updates, 0), ("credits", Tab::Credits, 0), ("friends", Tab::Friends, 0), ("general", Tab::General, 0), ("play", Tab::Play, 0),
            ("physics", Tab::Physics, 0), ("gallery", Tab::Gallery, 0), ("parts", Tab::Creator, 0), ("pose", Tab::Creator, 1), ("lines", Tab::Creator, 2)];
        ctx.request_repaint();
        if app.state.is_null() || app.faces.is_empty() {
            return;
        }
        let shot = self.got.lock().ok().and_then(|mut g| g.take());
        if let Some(img) = shot {
            let px: Vec<u8> = img.pixels().iter().flat_map(|p| p.to_array()).collect();
            if let Some(out) = image::RgbaImage::from_raw(img.resolution()[0] as u32, img.resolution()[1] as u32, px) {
                let _ = out.save(self.dir.join(format!("{}.png", PAGES[self.page].0)));
            }
            self.page += 1;
            self.frames = 0;
            if self.page == PAGES.len() {
                ctx.send_viewport_cmd(egui::ViewportCommand::Close);
                self.page = 0;
                self.frames = u32::MAX / 2;
            }
            return;
        }
        if self.frames > u32::MAX / 4 {
            return;
        }
        let (_, tab, step) = PAGES[self.page];
        if self.frames == 0 {
            app.tab = tab;
            app.ai.tut = None;
            if tab == Tab::Ai && step > 0 {
                crate::ai::open_slide(app, step as i64);
            }
            if tab == Tab::Creator {
                let sheet = std::env::var_os("CLOCKWISE_SHOT_SHEET").and_then(|p| std::fs::read(p).ok()).and_then(|d| crate::art::decode(&d));
                if step == 0 {
                    app.creator = Default::default();
                } else if let (1, Some(img)) = (step, &sheet) {
                    for i in 0..6 {
                        app.creator.c.load_part(i, img);
                    }
                }
                app.creator.demo(step, if step == 0 { sheet } else { None });
            }
        }
        if app.ai.tut.is_some_and(|n| !app.ai.ready(n)) {
            self.frames = 1;
            return;
        }
        self.frames += 1;
        if self.frames == 20 {
            let got = self.got.clone();
            ctx.send_viewport_cmd(egui::ViewportCommand::Screenshot(egui::ScreenshotCallback::new(move |image| {
                if let Ok(mut g) = got.lock() {
                    *g = Some(image);
                }
            })));
        }
    }
}
