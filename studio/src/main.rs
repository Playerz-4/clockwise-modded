//! Clockwise's settings window and character creator.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod art;
mod creator;
mod net;
mod pages;
#[cfg(debug_assertions)]
mod shots;
mod theme;

use eframe::egui::{self, pos2, vec2, Align2, Color32, FontId, RichText, Sense, Stroke, TextureHandle, TextureOptions};
use serde_json::Value;
use std::collections::HashMap;
use std::time::{Duration, Instant};

#[derive(Clone, Copy, PartialEq)]
pub enum Tab {
    Friends,
    General,
    Play,
    Physics,
    Gallery,
    Creator,
    Update,
}

const TABS: [(Tab, &str); 7] = [
    (Tab::Friends, "Friends"),
    (Tab::General, "General"),
    (Tab::Play, "Gun and rope"),
    (Tab::Physics, "Physics"),
    (Tab::Gallery, "My characters"),
    (Tab::Creator, "Character creator"),
    (Tab::Update, "Updates"),
];

pub struct App {
    pub link: net::Link,
    /// the engine's last answer to "state"
    pub state: Value,
    /// how often we have been called to the front (the menu bar or tray icon); None until the first answer
    front: Option<i64>,
    pub tab: Tab,
    pub faces: HashMap<i64, TextureHandle>,
    faces_for: String,
    pub stamp: u64,
    toast: Option<(String, Instant)>,
    pub creator: creator::Creator,
    /// the slot just saved, lit up in the gallery
    pub fresh_slot: Option<usize>,
    pub delete_armed: Option<(usize, Instant)>,
    #[cfg(debug_assertions)]
    shots: Option<shots::Shots>,
}

impl App {
    pub fn id(&self, name: &str) -> i64 {
        self.state["ids"][name].as_i64().unwrap_or(-1)
    }

    pub fn cmd(&self, id: i64, who: i64) {
        self.link.send(format!("cmd {id} {who}"));
    }

    pub fn toast(&mut self, text: impl Into<String>) {
        self.toast = Some((text.into(), Instant::now()));
    }

    pub fn friends(&self) -> Vec<Value> {
        self.state["friends"].as_array().cloned().unwrap_or_default()
    }

    pub fn show(&mut self, tab: Tab) {
        self.tab = tab;
        self.link.send("state");
    }

    fn answers(&mut self, ctx: &egui::Context) {
        while let Some((req, answer)) = self.link.next() {
            let v = match answer {
                Ok(v) => v,
                Err(_) => {
                    self.toast("Clockwise is not answering. Is it still running?");
                    continue;
                }
            };
            if let Some(e) = v["error"].as_str() {
                let e = e.to_owned();
                self.creator.saving = None;
                self.toast(e);
            } else if req == "faces" {
                self.take_faces(ctx, &v);
            } else if req.starts_with("get ") {
                let data = art::unb64(v["data"].as_str().unwrap_or(""));
                match art::Creature::open(&data) {
                    Some(mut c) => {
                        c.slot = req[4..].parse().ok();
                        self.creator.load(c);
                        self.tab = Tab::Creator;
                    }
                    None => self.toast("Could not open that character for editing."),
                }
            } else if req == "update_check" {
                // request a one-shot update check from the engine;
                // the engine will download the latest release and report back
                self.toast("Checking for updates…");
            } else {
                let front = v["front"].as_i64();
                if self.front.is_some() && front > self.front {
                    ctx.send_viewport_cmd(egui::ViewportCommand::Minimized(false));
                    ctx.send_viewport_cmd(egui::ViewportCommand::Focus);
                }
                self.front = front;
                self.state = v;
                if req.starts_with("save ") {
                    self.saved();
                } else if req.starts_with("delete ") {
                    self.stamp += 1;
                }
                self.want_faces();
            }
        }
    }

    fn saved(&mut self) {
        let Some(slot) = self.creator.saving.take() else { return };
        self.stamp += 1;
        let me = self.friends().into_iter().find(|f| f["slot"] == slot);
        if let Some(f) = me {
            if f["out"] != 1 {
                self.cmd(self.id("bring") + f["who"].as_i64().unwrap_or(0), -1);
            }
        }
        let name = self.creator.c.name.clone();
        self.toast(format!("{name} is saved and on screen."));
        self.creator = Default::default();
        self.fresh_slot = Some(slot);
        self.tab = Tab::Gallery;
    }

    /// everyone's picture, asked for again only when someone new turns up
    fn want_faces(&mut self) {
        let mut key = self.stamp.to_string();
        for f in self.friends() {
            key += &format!("|{}{}", f["who"], f["name"]);
        }
        if key != self.faces_for {
            self.faces_for = key;
            self.link.send("faces");
        }
    }

    fn take_faces(&mut self, ctx: &egui::Context, v: &Value) {
        let (w, h) = (v["w"].as_u64().unwrap_or(0) as usize, v["h"].as_u64().unwrap_or(0) as usize);
        self.faces.clear();
        for (who, data) in v["faces"].as_object().into_iter().flatten() {
            let px = art::unb64(data.as_str().unwrap_or(""));
            if let (Ok(who), true) = (who.parse(), px.len() == w * h * 4 && w > 0) {
                let img = egui::ColorImage::from_rgba_unmultiplied([w, h], &px);
                self.faces.insert(who, ctx.load_texture("face", img, TextureOptions::LINEAR));
            }
        }
    }

    pub fn face(&self, ui: &mut egui::Ui, who: i64, size: egui::Vec2) {
        let (rect, _) = ui.allocate_exact_size(size, Sense::hover());
        self.paint_face(ui.painter(), who, rect);
    }

    pub fn paint_face(&self, painter: &egui::Painter, who: i64, rect: egui::Rect) {
        if let Some(t) = self.faces.get(&who) {
            painter.image(t.id(), rect, egui::Rect::from_min_max(pos2(0., 0.), pos2(1., 1.)), Color32::WHITE);
        }
    }

    fn nav(&mut self, ui: &mut egui::Ui) {
        ui.add_space(4.0);
        ui.horizontal(|ui| {
            ui.add_space(10.0);
            ui.label(RichText::new("Clockwise").size(15.0).strong().color(theme::INK));
        });
        ui.add_space(12.0);
        ui.spacing_mut().item_spacing.y = 2.0;
        for (tab, name) in TABS {
            let (rect, resp) = ui.allocate_exact_size(vec2(ui.available_width(), 34.0), Sense::click());
            let on = self.tab == tab;
            if on || resp.hovered() {
                ui.painter().rect_filled(rect, 8.0, if on { theme::RAISED } else { theme::CARD });
            }
            let color = if on || resp.hovered() { theme::INK } else { theme::DIM };
            icon(ui.painter(), tab, egui::Rect::from_center_size(pos2(rect.left() + 19.0, rect.center().y), vec2(16.0, 16.0)), color);
            ui.painter().text(pos2(rect.left() + 38.0, rect.center().y), Align2::LEFT_CENTER, name, FontId::proportional(13.5), color);
            if resp.clicked() {
                self.fresh_slot = None;
                self.show(tab);
            }
        }
    }

    fn draw_toast(&mut self, ctx: &egui::Context) {
        let Some((text, at)) = &self.toast else { return };
        let left = Duration::from_millis(3500).saturating_sub(at.elapsed());
        if left.is_zero() {
            self.toast = None;
            return;
        }
        egui::Area::new(egui::Id::unique("toast"))
            .anchor(Align2::CENTER_BOTTOM, vec2(100.0, -18.0))
            .order(egui::Order::Foreground)
            .show(ctx, |ui| {
                egui::Frame::new().fill(theme::STRONG).corner_radius(9).inner_margin(egui::Margin::symmetric(16, 9)).show(ui, |ui| {
                    ui.set_max_width(520.0);
                    ui.label(RichText::new(text).color(theme::ON_STRONG));
                });
            });
        ctx.request_repaint_after(left);
    }
}

/// the sidebar's little line drawings
fn icon(p: &egui::Painter, tab: Tab, r: egui::Rect, color: Color32) {
    let s = Stroke::new(1.5, color);
    let at = |x: f32, y: f32| pos2(r.left() + x * r.width() / 24.0, r.top() + y * r.height() / 24.0);
    let line = |a: (f32, f32), b: (f32, f32)| {
        p.line_segment([at(a.0, a.1), at(b.0, b.1)], s);
    };
    let ring = |x: f32, y: f32, rad: f32| {
        p.circle_stroke(at(x, y), rad * r.width() / 24.0, s);
    };
    match tab {
        Tab::Friends => {
            ring(9., 8., 4.);
            line((3., 20.), (6., 15.));
            line((6., 15.), (12., 15.));
            line((12., 15.), (15., 20.));
            ring(18., 9., 2.5);
            line((17., 15.), (21., 19.));
        }
        Tab::General => {
            line((3., 7.), (13., 7.));
            ring(16., 7., 2.5);
            line((11., 17.), (21., 17.));
            ring(8., 17., 2.5);
        }
        Tab::Play => {
            ring(12., 12., 7.);
            line((12., 2.), (12., 8.));
            line((12., 16.), (12., 22.));
            line((2., 12.), (8., 12.));
            line((16., 12.), (22., 12.));
        }
        Tab::Physics => {
            line((12., 3.), (12., 15.));
            line((7., 10.), (12., 15.));
            line((17., 10.), (12., 15.));
            line((5., 21.), (19., 21.));
        }
        Tab::Gallery => {
            for (x, y) in [(3., 3.), (14., 3.), (3., 14.), (14., 14.)] {
                p.rect_stroke(egui::Rect::from_min_max(at(x, y), at(x + 7., y + 7.)), 1.0, s, egui::StrokeKind::Middle);
            }
        }
        Tab::Creator => {
            line((4., 20.), (5., 15.));
            line((5., 15.), (16., 4.));
            line((16., 4.), (20., 8.));
            line((20., 8.), (9., 19.));
            line((9., 19.), (4., 20.));
        }
        Tab::Update => {},
    }
}

impl eframe::App for App {
    fn ui(&mut self, ui: &mut egui::Ui, _frame: &mut eframe::Frame) {
        let ctx = ui.ctx().clone();
        self.answers(&ctx);
        #[cfg(debug_assertions)]
        if let Some(mut s) = self.shots.take() {
            s.step(self, &ctx);
            self.shots = Some(s);
        }
        egui::Panel::left("nav")
            .exact_size(208.0)
            .resizable(false)
            .frame(egui::Frame::new().fill(theme::SIDE).inner_margin(egui::Margin::symmetric(12, 14)))
            .show(ui, |ui| self.nav(ui));
        egui::CentralPanel::default()
            .frame(egui::Frame::new().fill(theme::BG).inner_margin(egui::Margin { left: 26, right: 26, top: 22, bottom: 18 }))
            .show(ui, |ui| {
                if self.state.is_null() {
                    ui.label(theme::dim("Connecting..."));
                } else if self.tab == Tab::Creator {
                    creator::page(self, ui);
                } else {
                    egui::ScrollArea::vertical()
                        .id_salt(self.tab as u8)
                        .auto_shrink([false, false])
                        .scroll_bar_visibility(egui::scroll_area::ScrollBarVisibility::AlwaysHidden)
                        .show(ui, |ui| pages::page(self, ui));
                }
            });
        self.draw_toast(&ctx);
    }
}

fn main() -> eframe::Result {
    let url = std::env::var("CLOCKWISE_URL").unwrap_or_default();
    let viewport = egui::ViewportBuilder::default()
        .with_title("Clockwise Settings")
        .with_app_id("clockwise-studio")
        .with_inner_size([940.0, 700.0])
        .with_min_inner_size([860.0, 620.0]);
    let viewport = match eframe::icon_data::from_png_bytes(include_bytes!("../../res/clockwise.png")) {
        Ok(icon) => viewport.with_icon(icon),
        Err(_) => viewport,
    };
    #[allow(unused_mut)]
    let mut options = eframe::NativeOptions { viewport, centered: true, ..Default::default() };
    // The bundle is a menu bar app, and this window would inherit that: ask to be an ordinary app, so it is in Cmd+Tab and the Dock.
    #[cfg(target_os = "macos")]
    {
        use winit::platform::macos::{ActivationPolicy, EventLoopBuilderExtMacOS};
        options.event_loop_builder = Some(Box::new(|b| {
            b.with_activation_policy(ActivationPolicy::Regular);
        }));
    }
    eframe::run_native(
        "Clockwise",
        options,
        Box::new(move |cc| {
            theme::apply(&cc.egui_ctx);
            let link = net::Link::start(&url, cc.egui_ctx.clone()).ok_or("open this window from Clockwise's menu")?;
            link.send("state");
            Ok(Box::new(App {
                link,
                state: Value::Null,
                front: None,
                tab: Tab::Friends,
                faces: HashMap::new(),
                faces_for: String::new(),
                stamp: 0,
                toast: None,
                creator: Default::default(),
                fresh_slot: None,
                delete_armed: None,
                #[cfg(debug_assertions)]
                shots: shots::Shots::from_env(),
            }))
        }),
    )
}
