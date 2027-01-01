//! Pet AI (with its tutorial), Updates and Credits.
use crate::pages::{heading, list, num, setting, text};
use crate::theme::{self, card, dim, primary, section, switch};
use crate::{art, App, Tab};
use eframe::egui::{self, pos2, vec2, Align, Align2, Color32, FontId, Layout, RichText, Sense, Stroke, TextureHandle, Ui};
use std::collections::HashMap;

/// the switches in groups: the bit in the engine, the name, what it does
type Switch = (i64, &'static str, &'static str);
const GROUPS: [(&str, &[Switch]); 6] = [
    ("Talking", &[
        (1, "You can talk to pets", "Right-click one and pick Talk to. Write in the box above them and press Enter. They answer in their bubble."),
        (512, "Pets talk to each other", "Every few minutes two of them start a conversation the AI writes for them, and others join in when you talk to one."),
        (16384, "Pets react to what you do to them", "When you throw one around or shoot at them, they say something of their own about it once they are up again. Off: only their usual lines."),
        (32, "Pets comment on their own", "Every few minutes somebody has something to say."),
    ]),
    ("What they can see", &[
        (2, "Pets can see window names", "The titles of your open windows are sent along with what you say."),
        (4, "Pets can view window content", "Buttons and text in the window in front are sent too. Never password boxes."),
        (2048, "Pets can look at the screen", "A picture of your whole screen goes along with what you say to them, so they already see what you mean. Everything on it goes to the API address, so close what is private first. These pictures are not saved."),
    ]),
    ("What they can do", &[
        (8, "Pets can do things for you", "Tell them what to do and they press buttons, type, copy and paste, press the right mouse button, and save screenshots. They only hold keys down after you say yes to it, also when you have switched the asking off. Ask them to play a game or react to a video and they keep going (and keep using your AI key) until you pick one of them up. Needs the two above."),
        (16, "No approval mode", "They click and type right away, without showing you the list first. They can get things wrong, so watch them. Stop is in their menu."),
        (1024, "Show off", "Backflips, grapples, wall kicks, cannonballs... a different way to every button. Off: they just jump there."),
        (128, "Stack up for high buttons", "If a button is too high, friends climb on each other."),
        (256, "Tricks when asked", "Wave, hug, parkour around the screen, their special move, in any order you like. With looking at the screen on: ask one to watch a video with you, and up to five of them sit down on a sofa."),
        (8192, "Pets can search the web", "When you ask something they do not know, they look it up first. Their search words go to exa.ai, Wikipedia or wttr.in, without your name or key. Verity does it to be right about everything."),
    ]),
    ("Memory", &[
        (64, "Memory", "Each of them keeps a notebook of their own and sees the last 200 things you two said. Off: nothing is written down or looked at."),
    ]),
    ("On their own", &[
        (4096, "Pets look at your screen on their own", "Now and then a random pet looks at your screen and says or does something about it. They look for their names, and tell a friend whose name they find. If you typed something for them, like \"trey open the calculator\", they do it, but always ask once first, because it could be somebody else's words. What is in the window in front goes to the API address, and a picture of the screen too if \"Pets can look at the screen\" is on. \"Turn everything on\" leaves this one alone."),
    ]),
    ("About you", &[
        (32768, "Pets know your computer username", "So they can call you by it. It is sent to the AI service with what you say to them."),
    ]),
];

pub struct Slide {
    title: String,
    text: String,
    pic: Option<TextureHandle>,
}

#[derive(Default)]
pub struct Ai {
    /// what the engine had last, to notice when it changes
    had: (String, String),
    url: String,
    key: String,
    model: String,
    /// the page of the tutorial that is open, from 1
    pub tut: Option<i64>,
    slides: HashMap<i64, Slide>,
    count: i64,
    /// "Forget all" was pressed once: until when the second press counts
    sure: f64,
    /// the same for "Turn everything on"
    sure_on: f64,
}

impl Ai {
    pub fn take_slide(&mut self, ctx: &egui::Context, n: i64, v: &serde_json::Value) {
        self.count = num(&v["n"]);
        let pic = image::load_from_memory(&art::unb64(text(&v["data"]))).ok().map(|i| {
            let i = i.to_rgba8();
            let img = egui::ColorImage::from_rgba_unmultiplied([i.width() as usize, i.height() as usize], &i);
            ctx.load_texture("slide", img, egui::TextureOptions::LINEAR)
        });
        self.slides.insert(n, Slide { title: text(&v["title"]).into(), text: text(&v["text"]).into(), pic });
    }
    #[cfg(debug_assertions)]
    pub fn ready(&self, n: i64) -> bool {
        self.slides.contains_key(&n)
    }
}

fn field(ui: &mut Ui, label: &str, value: &mut String, hint: &str, secret: bool) -> bool {
    let mut save = false;
    ui.horizontal(|ui| {
        ui.set_min_height(38.0);
        ui.allocate_ui_with_layout(vec2(78.0, 28.0), Layout::left_to_right(Align::Center), |ui| {
            ui.set_min_width(78.0);
            ui.label(label);
        });
        ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
            save = ui.button("Save").clicked();
            let paste = ui.button("Paste").clicked();
            let r = ui.add(egui::TextEdit::singleline(value).hint_text(hint).password(secret).margin(vec2(10.0, 6.0)).desired_width(f32::INFINITY));
            save |= r.lost_focus() && ui.input(|i| i.key_pressed(egui::Key::Enter));
            // the button, or a right-click on the box
            let mut fill = paste;
            r.context_menu(|ui| {
                if ui.button("Paste").clicked() {
                    fill = true;
                    ui.close();
                }
            });
            if fill {
                if let Some(t) = art::clip_text() {
                    *value = t;
                    save = true;
                }
            }
        });
    });
    save
}

/// a switch with a line of explanation under its name
fn explained(ui: &mut Ui, name: &str, about: &str, on: bool) -> bool {
    let mut hit = false;
    ui.horizontal(|ui| {
        ui.set_min_height(40.0);
        ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
            hit = switch(ui, on).clicked();
            ui.with_layout(Layout::top_down(Align::Min), |ui| {
                ui.spacing_mut().item_spacing.y = 1.0;
                ui.label(name);
                ui.label(RichText::new(about).color(theme::DIM).size(12.0));
            });
        });
    });
    hit
}

fn arrow(ui: &Ui, at: egui::Pos2) {
    let s = Stroke::new(2.0, Color32::WHITE);
    ui.painter().line_segment([pos2(at.x - 9.0, at.y), pos2(at.x + 9.0, at.y)], s);
    ui.painter().line_segment([pos2(at.x + 2.0, at.y - 7.0), pos2(at.x + 9.0, at.y)], s);
    ui.painter().line_segment([pos2(at.x + 2.0, at.y + 7.0), pos2(at.x + 9.0, at.y)], s);
}

pub fn page(app: &mut App, ui: &mut Ui) {
    heading(ui, "Pet AI", |_| {});
    let a = app.state["ai"].clone();
    let now = (text(&a["url"]).to_owned(), text(&a["model"]).to_owned());
    if app.ai.had != now {
        (app.ai.url, app.ai.model) = now.clone();
        app.ai.had = now;
    }
    let has_key = !text(&a["key"]).is_empty();
    // how it stands, first of all
    let sw = num(&a["sw"]);
    let on = GROUPS.iter().flat_map(|g| g.1).filter(|s| (sw & s.0 != 0) != (s.0 == 16)).count();
    card().show(ui, |ui| {
        ui.set_width(ui.available_width());
        ui.horizontal(|ui| {
            ui.set_min_height(44.0);
            let (dot, _) = ui.allocate_exact_size(vec2(14.0, 14.0), Sense::hover());
            ui.painter().circle_filled(dot.center(), 5.0, if has_key { theme::LIVE } else { Color32::from_rgb(0xe8, 0xa3, 0x3d) });
            ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                if has_key && ui.button("How to get a key").clicked() {
                    open_slide(app, 1);
                }
                ui.with_layout(Layout::top_down(Align::Min), |ui| {
                    ui.add_space(3.0);
                    ui.spacing_mut().item_spacing.y = 1.0;
                    ui.label(RichText::new(if has_key { "Your pets can think" } else { "One thing is missing: a key" }).size(16.0).strong());
                    let line = if has_key { format!("{} of 13 switches are on. Right-click a pet and pick Talk to.", on) } else { "It is free. The guide below shows where to get one.".into() };
                    ui.label(dim(line));
                });
            });
        });
    });
    if !has_key {
        let (rect, resp) = ui.allocate_exact_size(vec2(ui.available_width(), 62.0), Sense::click());
        let resp = resp.on_hover_cursor(egui::CursorIcon::PointingHand);
        let fill = if resp.hovered() { Color32::from_rgb(0x33, 0x82, 0x68) } else { Color32::from_rgb(0x2a, 0x6d, 0x57) };
        ui.painter().rect_filled(rect, 12.0, fill);
        ui.painter().text(pos2(rect.left() + 18.0, rect.top() + 21.0), Align2::LEFT_CENTER, "Need a free API?", FontId::proportional(16.0), Color32::WHITE);
        ui.painter().text(pos2(rect.left() + 18.0, rect.top() + 43.0), Align2::LEFT_CENTER, "A short guide with pictures. It takes about two minutes.", FontId::proportional(12.0), Color32::from_rgb(0xd6, 0xef, 0xe4));
        arrow(ui, pos2(rect.right() - if resp.hovered() { 24.0 } else { 28.0 }, rect.center().y));
        if resp.clicked() {
            open_slide(app, 1);
        }
    }

    crate::pages::list(ui, |ui| {
        crate::pages::setting(ui, "Talk to everyone: say one thing and everybody on the screen answers", |ui| {
            if ui.button("Talk").clicked() {
                app.cmd(app.id("talkAll"), -1);
            }
        });
    });
    section(ui, "Connection");
    list(ui, |ui| {
        if field(ui, "API URL", &mut app.ai.url, "https://www.freeai.com/api/v1", false) {
            app.link.send(format!("aiurl\n{}", app.ai.url.trim()));
            app.toast("Saved");
        }
        let hint = if has_key { format!("Saved, ends in {}", text(&a["key"])) } else { "Paste your key".into() };
        if field(ui, "API key", &mut app.ai.key, &hint, true) && !app.ai.key.trim().is_empty() {
            app.link.send(format!("aikey\n{}", app.ai.key.trim()));
            app.ai.key.clear();
            app.toast("Saved");
        }
        if field(ui, "Model", &mut app.ai.model, "", false) {
            app.link.send(format!("aimodel\n{}", app.ai.model.trim()));
            app.toast("Saved");
        }
        ui.horizontal(|ui| {
            ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
                if primary(ui, "Test").clicked() {
                    // what is written but not saved yet counts too
                    for (what, value, had) in [("aiurl", &app.ai.url, text(&a["url"])), ("aimodel", &app.ai.model, text(&a["model"])), ("aikey", &app.ai.key, "")] {
                        if !value.trim().is_empty() && value.trim() != had {
                            app.link.send(format!("{what}\n{}", value.trim()));
                        }
                    }
                    app.ai.key.clear();
                    app.link.send("aitest");
                }
                if has_key && ui.button("Forget key").clicked() {
                    app.link.send("aikey\n");
                }
                ui.with_layout(Layout::left_to_right(Align::Center), |ui| {
                    let note = text(&a["note"]);
                    let note = if !note.is_empty() { note } else if has_key { "Key saved." } else { "Put in a key, or get a free one with the button above." };
                    ui.add(egui::Label::new(dim(note)).wrap());
                });
            });
        });
    });

    ui.add_space(6.0);
    ui.horizontal(|ui| {
        ui.label(RichText::new("What they may do").size(17.0).strong());
        ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
            if ui.add_enabled(on > 0, egui::Button::new("Turn everything off")).clicked() {
                app.link.send("aiall 0");
                app.ai.sure_on = 0.0;
                app.toast("Everything is off");
            }
            let now = ui.input(|i| i.time);
            let sure = now < app.ai.sure_on;
            if ui.add_enabled(on - ((sw & 4096 != 0) as usize) - ((sw & 32768 != 0) as usize) < 14, egui::Button::new(if sure { "Yes, everything" } else { "Turn everything on" })).clicked() {
                if sure {
                    app.link.send("aiall 1");
                    app.toast("Everything is on");
                }
                app.ai.sure_on = if sure { 0.0 } else { now + 8.0 };
            }
        });
    });
    if ui.input(|i| i.time) < app.ai.sure_on {
        ui.label(RichText::new("Everything means they can see your screen, and click and type without asking first. Press again if that is fine.").color(Color32::from_rgb(0xf0, 0xb4, 0x5a)).size(12.5));
        ui.ctx().request_repaint_after(std::time::Duration::from_millis(500));
    }
    for (title, switches) in GROUPS {
        section(ui, title);
        list(ui, |ui| {
            for (bit, name, about) in switches {
                if explained(ui, name, about, (sw & bit != 0) != (*bit == 16)) /* the engine's 16 is "ask first" */ {
                    app.link.send(format!("aisw {bit}"));
                }
            }
        });
        if title == "Memory" {
            list(ui, |ui| {
                setting(ui, "Memory files", |ui| {
                    let now = ui.input(|i| i.time);
                    let sure = now < app.ai.sure;
                    if ui.button(if sure { "Really? All of them forget" } else { "Forget all" }).clicked() {
                        if sure {
                            app.link.send("aiforget");
                            app.toast("They forgot everything.");
                        }
                        app.ai.sure = if sure { 0.0 } else { now + 5.0 };
                    }
                    if ui.button("See").clicked() {
                        let who = app.state["friends"][0]["who"].as_i64().unwrap_or(0);
                        app.link.send(format!("aipedit {who}"));
                        app.tab = Tab::Persona;
                    }
                    if ui.button("Open folder").clicked() {
                        app.link.send("aifolder");
                    }
                });
                ui.label(dim("Everyone has two text files that only they see: treymemory.txt is what Trey wrote down, treychat.txt is what you two said."));
            });
        }
    }
    let caps = num(&a["caps"]);
    if caps & 4 == 0 {
        ui.label(dim(if cfg!(target_os = "macos") {
            "To see and press things they need Accessibility: allow it in Permissions."
        } else {
            "On Wayland no program may look at or press things in other windows, so here they can only talk. Log in with an X11 session to use the rest."
        }));
    } else if caps & 2 == 0 {
        ui.label(dim("Pets cannot read window content here: the accessibility service (at-spi) is not installed."));
    }

    ui.label(dim("What you say, and what the switches above allow, goes to the API address you put in and nowhere else. The key stays on this device."));
}

/* ---------- the tutorial: how to get a free key ---------- */
pub fn open_slide(app: &mut App, n: i64) {
    app.ai.tut = Some(n);
    for i in [n, n + 1] {
        if !app.ai.slides.contains_key(&i) && (app.ai.count == 0 || i <= app.ai.count) {
            app.link.send(format!("tut {i}"));
        }
    }
}

pub fn tutorial(app: &mut App, ui: &mut Ui, n: i64) {
    let count = app.ai.count;
    let (mut go, mut quit) = (0, false);
    ui.input(|i| {
        go = i.key_pressed(egui::Key::ArrowRight) as i64 - i.key_pressed(egui::Key::ArrowLeft) as i64;
        quit = i.key_pressed(egui::Key::Escape);
    });
    let full = ui.max_rect();
    if let Some(s) = app.ai.slides.get(&n) {
        let top = egui::Rect::from_min_size(full.min, vec2(full.width(), 74.0));
        ui.painter().circle_filled(top.min + vec2(21.0, 22.0), 21.0, theme::LIVE);
        ui.painter().text(top.min + vec2(21.0, 22.0), Align2::CENTER_CENTER, n.to_string(), FontId::proportional(19.0), theme::ON_STRONG);
        let words = egui::Rect::from_min_max(top.min + vec2(56.0, 0.0), top.max - vec2(80.0, 0.0));
        ui.scope_builder(egui::UiBuilder::new().max_rect(words), |ui| {
            ui.spacing_mut().item_spacing.y = 4.0;
            ui.label(RichText::new(&s.title).size(24.0).strong());
            ui.label(RichText::new(&s.text).size(14.5).color(Color32::from_rgb(0xc9, 0xcf, 0xcc)));
        });
        if let Some(t) = &s.pic {
            let area = egui::Rect::from_min_max(pos2(full.left(), full.top() + 88.0), pos2(full.right(), full.bottom() - 62.0));
            let size = t.resolution_vec2();
            let k = (area.width() / size.x).min(area.height() / size.y);
            let r = egui::Rect::from_center_size(area.center(), size * k);
            egui::Image::new(t).corner_radius(12).paint_at(ui, r);
            ui.painter().rect_stroke(r, 12.0, Stroke::new(1.0, theme::LINE), egui::StrokeKind::Outside);
        }
    } else {
        ui.painter().text(full.center(), Align2::CENTER_CENTER, "Loading...", FontId::proportional(14.0), theme::DIM);
    }
    let big = |t: &str, main: bool| {
        egui::Button::new(RichText::new(t).size(15.0).strong().color(if main { theme::ON_STRONG } else { theme::INK })).fill(if main { theme::LIVE } else { theme::RAISED }).corner_radius(10).min_size(vec2(108.0, 42.0))
    };
    let close = egui::Rect::from_min_size(pos2(full.right() - 66.0, full.top()), vec2(66.0, 30.0));
    quit |= ui.put(close, egui::Button::new("Close")).clicked();
    let foot = egui::Rect::from_min_max(pos2(full.left(), full.bottom() - 44.0), full.max);
    ui.scope_builder(egui::UiBuilder::new().max_rect(foot).layout(Layout::left_to_right(Align::Center)), |ui| {
        if ui.add(big("Back", false)).clicked() {
            go = -1;
        }
        ui.with_layout(Layout::right_to_left(Align::Center), |ui| {
            if ui.add(big(if n == count { "Done" } else { "Next" }, true)).clicked() {
                go = 1;
            }
            if n == 1 && ui.add(big("Open freeai.com", false)).clicked() {
                app.link.send("aisite");
            }
        });
    });
    let mut x = foot.center().x - count as f32 * 7.5 - if n == 1 { 40.0 } else { 0.0 };
    for i in 1..=count {
        let w = if i == n { 22.0 } else { 8.0 };
        ui.painter().rect_filled(egui::Rect::from_min_size(pos2(x, foot.center().y - 4.0), vec2(w, 8.0)), 4.0, if i == n { theme::LIVE } else { theme::HOVER });
        x += w + 7.0;
    }
    if quit || n + go < 1 || (go > 0 && n == count) {
        app.ai.tut = None;
    } else if go != 0 {
        open_slide(app, n + go);
    }
}

/* ---------- updates and credits ---------- */
pub fn updates(app: &mut App, ui: &mut Ui) {
    let u = app.state["up"].clone();
    heading(ui, "Updates", |ui| {
        if ui.button("Check now").clicked() {
            app.link.send("upcheck");
        }
    });
    let (st, ver, latest, ago) = (num(&u["st"]), text(&u["version"]), text(&u["latest"]), num(&u["ago"]));
    let big = match st {
        1 => "Looking for a new version...".into(),
        2 if ver.is_empty() => "This is a test build".into(),
        2 => "You have the newest version".into(),
        3 => format!("Version {latest} is out!"),
        4 => "Could not reach GitHub".into(),
        5 if num(&u["pct"]) >= 100 => format!("Putting {latest} in place..."),
        5 => format!("Downloading {latest}..."),
        6 => "Ready. Restart to finish.".into(),
        7 => "The download did not work".into(),
        _ => "Not checked yet".to_owned(),
    };
    list(ui, |ui| {
        ui.label(RichText::new(big).size(28.0).strong().color(theme::INK));
        let have = if ver.is_empty() { "a test build".to_owned() } else { ver.to_owned() };
        let newest = if latest.is_empty() { String::new() } else { format!(", the newest release is {latest}") };
        let when = if ago < 0 { "not checked yet".into() } else if ago < 90 { "checked just now".into() } else { format!("checked {} minutes ago", (ago + 30) / 60) };
        ui.label(dim(format!("You have {have}{newest}, {when}.")));
        let pct = u["pct"].as_i64().unwrap_or(-1);
        if st == 5 && pct >= 0 {
            ui.add_space(4.0);
            ui.horizontal(|ui| {
                let (r, _) = ui.allocate_exact_size(vec2((ui.available_width() - 60.0).max(60.0), 10.0), Sense::hover());
                ui.painter().rect_filled(r, 5.0, theme::RAISED);
                let done = egui::Rect::from_min_size(r.min, vec2(r.width() * pct.min(100) as f32 / 100.0, r.height()));
                ui.painter().rect_filled(done, 5.0, theme::LIVE);
                ui.label(RichText::new(format!("{pct}%")).strong().color(theme::INK));
            });
        }
        ui.add_space(4.0);
        ui.horizontal(|ui| {
            if (st == 3 || st == 7) && primary(ui, &format!("Update to {latest}")).clicked() {
                app.link.send("upget");
            }
            if st == 6 && primary(ui, "Restart now").clicked() {
                app.link.send("uprestart");
            }
            if ui.button("Open on GitHub").clicked() {
                app.link.send("uppage");
            }
        });
    });
    let news: Vec<&str> = u["news"].as_array().map(|a| a.iter().map(text).collect()).unwrap_or_default();
    if !news.is_empty() {
        section(ui, &format!("{}{latest}", if st == 2 && !ver.is_empty() { "New in the version you have, " } else { "New in " }));
        list(ui, |ui| {
            ui.spacing_mut().item_spacing.y = 7.0;
            for line in news {
                ui.horizontal_top(|ui| {
                    let (dot, _) = ui.allocate_exact_size(vec2(10.0, 17.0), Sense::hover());
                    ui.painter().circle_filled(dot.center(), 2.5, theme::LIVE);
                    ui.add(egui::Label::new(line).wrap());
                });
            }
        });
    }
    list(ui, |ui| {
        setting(ui, "Tell me when a new version is out", |ui| {
            if switch(ui, num(&u["notify"]) == 1).clicked() {
                app.link.send("upnotify");
            }
        });
    });
    ui.label(dim("Clockwise checks every hour and whenever you come back to this window."));
}

pub fn credits(app: &mut App, ui: &mut Ui) {
    heading(ui, "Credits", |_| {});
    let friends = app.friends();
    for (who, line, small) in [("Cici", "Clockwise is by Cici", "The original desktop friends"), ("Trey", "This is a mod by Trey6383", "github.com/gigachadtrey/clockwise-modded"),
        ("Singus", "More by PrinceSingus", "Haiku version, Windows Phone version, Discord status, Windows installer, Singus and Burrito\ngithub.com/PrinceSingus/clockwise-modded"),
        ("Emoticon", "Emoticon is from LapFox Trax", "A character by Em Essex (Halley Labs), drawn here as a fan version"),
        ("", "Basic Cat and Basic Bee", "The cat is from The Battle Cats by PONOS, the bee is drawn after Bee Swarm Simulator by Onett")] {
        card().inner_margin(egui::Margin::symmetric(20, 16)).show(ui, |ui| {
            ui.set_width(ui.available_width());
            ui.horizontal(|ui| {
                if let Some(f) = friends.iter().find(|f| f["name"] == who) {
                    app.face(ui, num(&f["who"]), vec2(74.0, 92.0));
                    ui.add_space(10.0);
                }
                ui.vertical(|ui| {
                    ui.add_space(22.0);
                    ui.label(RichText::new(line).size(19.0).strong().color(theme::INK));
                    ui.label(dim(small));
                });
            });
        });
    }
}

/// the page the engine asks for by name
pub fn tab_named(name: &str) -> Option<Tab> {
    match name {
        "ai" => Some(Tab::Ai),
        "updates" => Some(Tab::Updates),
        "perms" => Some(Tab::Perms),
        "persona" => Some(Tab::Persona),
        _ => None,
    }
}
