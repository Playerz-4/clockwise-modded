//! Dark grey look and the few widgets egui does not have.
use eframe::egui::{self, Color32, CornerRadius, Frame, Response, RichText, Sense, Stroke, Ui, Vec2};

pub const BG: Color32 = Color32::from_rgb(0x1b, 0x1b, 0x1b);
pub const SIDE: Color32 = Color32::from_rgb(0x22, 0x22, 0x22);
pub const CARD: Color32 = Color32::from_rgb(0x27, 0x27, 0x27);
pub const RAISED: Color32 = Color32::from_rgb(0x32, 0x32, 0x32);
pub const HOVER: Color32 = Color32::from_rgb(0x3c, 0x3c, 0x3c);
pub const LINE: Color32 = Color32::from_rgb(0x38, 0x38, 0x38);
pub const INK: Color32 = Color32::from_rgb(0xed, 0xed, 0xed);
pub const DIM: Color32 = Color32::from_rgb(0x9b, 0x9b, 0x9b);
pub const STRONG: Color32 = Color32::from_rgb(0xf2, 0xf2, 0xf2);
pub const ON_STRONG: Color32 = Color32::from_rgb(0x16, 0x16, 0x16);
pub const LIVE: Color32 = Color32::from_rgb(0x7e, 0xd4, 0x91);

pub fn apply(ctx: &egui::Context) {
    system_font(ctx);
    ctx.set_theme(egui::Theme::Dark);
    ctx.all_styles_mut(|s| {
        use egui::{FontFamily::Proportional, FontId, TextStyle};
        s.text_styles.insert(TextStyle::Heading, FontId::new(22.0, Proportional));
        s.text_styles.insert(TextStyle::Body, FontId::new(13.5, Proportional));
        s.text_styles.insert(TextStyle::Button, FontId::new(13.0, Proportional));
        s.text_styles.insert(TextStyle::Small, FontId::new(11.5, Proportional));
        s.spacing.item_spacing = Vec2::new(8.0, 8.0);
        s.spacing.button_padding = Vec2::new(12.0, 6.0);
        s.spacing.interact_size.y = 28.0;
        s.spacing.slider_width = 150.0;
        s.interaction.selectable_labels = false;
        let v = &mut s.visuals;
        v.panel_fill = BG;
        v.window_fill = CARD;
        v.extreme_bg_color = BG;
        v.text_edit_bg_color = Some(BG);
        v.override_text_color = None;
        v.selection.bg_fill = Color32::from_rgb(0x55, 0x55, 0x55);
        v.selection.stroke = Stroke::new(1.0, INK);
        for (w, fill) in [(&mut v.widgets.inactive, RAISED), (&mut v.widgets.hovered, HOVER), (&mut v.widgets.active, HOVER), (&mut v.widgets.open, HOVER)] {
            w.weak_bg_fill = fill;
            w.bg_fill = fill;
            w.bg_stroke = Stroke::NONE;
            w.fg_stroke = Stroke::new(1.0, INK);
            w.corner_radius = CornerRadius::same(7);
            w.expansion = 0.0;
        }
        v.widgets.noninteractive.bg_stroke = Stroke::new(1.0, LINE);
        v.widgets.noninteractive.fg_stroke = Stroke::new(1.0, INK);
    });
}

/// the computer's own interface font, if it is where it usually is
fn system_font(ctx: &egui::Context) {
    let places = [
        "/System/Library/Fonts/SFNS.ttf",
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
    ];
    let Some(data) = places.iter().find_map(|p| std::fs::read(p).ok()) else { return };
    let mut fonts = egui::FontDefinitions::default();
    fonts.font_data.insert("system".into(), std::sync::Arc::new(egui::FontData::from_owned(data)));
    fonts.families.entry(egui::FontFamily::Proportional).or_default().insert(0, "system".into());
    ctx.set_fonts(fonts);
}

pub fn card() -> Frame {
    Frame::new().fill(CARD).corner_radius(12).inner_margin(egui::Margin::symmetric(16, 12))
}

pub fn dim(text: impl Into<String>) -> RichText {
    RichText::new(text.into()).color(DIM).size(12.5)
}

pub fn section(ui: &mut Ui, text: &str) {
    ui.add_space(10.0);
    ui.label(RichText::new(text.to_uppercase()).color(DIM).size(11.0).strong());
}

/// the main button of a page: white with dark text
pub fn primary(ui: &mut Ui, text: &str) -> Response {
    ui.add(egui::Button::new(RichText::new(text).color(ON_STRONG)).fill(STRONG))
}

/// a button that stays lit while chosen
pub fn choice(ui: &mut Ui, on: bool, text: &str) -> Response {
    let b = egui::Button::new(RichText::new(text).color(if on { ON_STRONG } else { INK }));
    ui.add(if on { b.fill(STRONG) } else { b })
}

/// a row of choices in one dark pill; returns the one clicked
pub fn segmented(ui: &mut Ui, names: &[&str], sel: usize) -> Option<usize> {
    let mut hit = None;
    // in a right-aligned row, add them last first so they still read in order
    let backwards = ui.layout().prefer_right_to_left();
    let mut order: Vec<usize> = (0..names.len()).collect();
    if backwards {
        order.reverse();
    }
    Frame::new().fill(BG).corner_radius(9).inner_margin(3).show(ui, |ui| {
        ui.spacing_mut().item_spacing.x = 2.0;
        ui.horizontal(|ui| {
            for i in order {
                let n = &names[i];
                let b = egui::Button::new(RichText::new(*n).color(if i == sel { INK } else { DIM }))
                    .fill(if i == sel { HOVER } else { Color32::TRANSPARENT })
                    .min_size(Vec2::new(0.0, 22.0));
                if ui.add(b).clicked() {
                    hit = Some(i);
                }
            }
        });
    });
    hit
}

pub fn switch(ui: &mut Ui, on: bool) -> Response {
    let (rect, resp) = ui.allocate_exact_size(Vec2::new(38.0, 22.0), Sense::click());
    let t = ui.ctx().animate_bool(resp.id, on);
    let off = if resp.hovered() { Color32::from_gray(0x52) } else { Color32::from_gray(0x47) };
    ui.painter().rect_filled(rect, 11.0, if on { LIVE } else { off });
    let x = egui::lerp(rect.left() + 11.0..=rect.right() - 11.0, t);
    ui.painter().circle_filled(egui::pos2(x, rect.center().y), 8.0, Color32::WHITE);
    resp
}
