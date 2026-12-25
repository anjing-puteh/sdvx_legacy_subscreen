// UI styles ("skins"): shapes, textures, fonts and default colours of each SOUND VOLTEX
// version. Included by ui.cpp after the drawing helpers; the layout (and every touch
// area) is the same in all styles, only the drawing changes. Colours come from the theme:
// LIME = accent, GOLD = second colour (accent 2).

enum Skin { SK_NABLA, SK_BOOTH, SK_II, SK_GW, SK_HH, SK_VW, SK_EG, SK_COUNT };

enum Shape { SH_RECT, SH_ROUND, SH_PILL, SH_SLANT, SH_CUT, SH_CUT_TL, SH_CUT_TR_BL, SH_HEX };

struct SkinSpec {
    const wchar_t* label;  // shown in the MISC list
    const wchar_t* key;    // saved in the ini
    const wchar_t* note;   // short description in the list
    uint32_t acc, acc2;    // the style's own colours ("スタイル既定")
    uint32_t ink, ink_bg, ink_dim;  // text on panels / on the background / dimmed
    // panels
    Shape panel; float panel_k; uint32_t panel_fill; int panel_a; uint32_t panel_line; float panel_w;
    // buttons
    Shape btn; float btn_k; uint32_t btn_fill; uint32_t btn_ink;
    // keys
    Shape keysh; float key_k; uint32_t key_fill; uint32_t key_ink;
    // tabs
    Shape tab; float tab_k;
    // a dimmer behind the keyboard, list rows
    uint32_t dim; int dim_a; uint32_t row; int row_a;
    // fonts for ASCII text (first one installed wins), italic look
    const wchar_t* latin[3]; bool italic;
};

static const SkinSpec kSkins[SK_COUNT] = {
    {L"NABLA", L"nabla", L"現在のデザイン", 0xB2EC40, 0xF2C440, 0xFFFFFF, 0xFFFFFF, 0x969E96,
     SH_RECT, 0, 0x0A0E0A, 200, 0xC8CDC8, 2,
     SH_RECT, 0, 0x000000, 0xFFFFFF,
     SH_RECT, 0, 0x4E5052, 0xFFFFFF,
     SH_PILL, 0,
     0x000000, 170, 0x000000, 200,
     {L"Bahnschrift", L"Segoe UI Semibold", L"Segoe UI"}, false},
    {L"BOOTH", L"booth", L"クローム枠・青い光線", 0x19C8FF, 0xFF2FA8, 0xEAF6FF, 0xEAF6FF, 0x9FC8EE,
     SH_RECT, 0, 0x040E28, 225, 0xE8F4FF, 2,
     SH_SLANT, 12, 0x06122E, 0xFFFFFF,
     SH_RECT, 0, 0x9FB0C4, 0x06122E,
     SH_SLANT, 14,
     0x010616, 150, 0x06122E, 215,
     {L"Segoe UI Black", L"Arial Black", L"Segoe UI"}, true},
    {L"II infinite infection", L"ii", L"シルバー・ハニカム・ピンク", 0xFF1F8E, 0x6B2FB3, 0x24142F, 0x24142F, 0x6A5878,
     SH_CUT_TL, 26, 0xFFFFFF, 245, 0x6B2FB3, 4,
     SH_SLANT, 12, 0xFFFFFF, 0x24142F,
     SH_RECT, 0, 0xFFFFFF, 0x24142F,
     SH_SLANT, 16,
     0xFFFFFF, 150, 0xFFFFFF, 235,
     {L"Bahnschrift", L"Segoe UI Semibold", L"Segoe UI"}, false},
    {L"III GRAVITY WARS", L"gw", L"金と橙の回路線・面取りパネル", 0xE8C53A, 0xE07A24, 0xEEF0F3, 0xEEF0F3, 0xB9BEC7,
     SH_CUT, 16, 0x141E19, 235, 0x8B7A3A, 1.5f,
     SH_CUT, 9, 0x16181C, 0xEEF0F3,
     SH_CUT, 9, 0x16181C, 0xEEF0F3,
     SH_CUT, 12,
     0x000000, 160, 0x141E19, 220,
     {L"Bahnschrift SemiCondensed", L"Bahnschrift", L"Segoe UI"}, false},
    {L"IV HEAVENLY HAVEN", L"hh", L"空色の輪・ホログラム", 0x1FB6E8, 0xE8A91F, 0x0E2438, 0x0E2438, 0x4A6178,
     SH_ROUND, 16, 0xFFFFFF, 225, 0xB9CBDB, 1.5f,
     SH_PILL, 0, 0x0E2438, 0xFFFFFF,
     SH_ROUND, 12, 0xFFFFFF, 0x0E2438,
     SH_SLANT, 16,
     0xFFFFFF, 110, 0xFFFFFF, 215,
     {L"Segoe UI", L"Bahnschrift", L"Arial"}, true},
    {L"V VIVID WAVE", L"vw", L"ピンク×黒のステッカー", 0xFF2D8A, 0x23D5E8, 0xFFFFFF, 0x1D1B20, 0xCFCBD4,
     SH_ROUND, 18, 0x232127, 245, 0xFF2D8A, 4,
     SH_PILL, 0, 0xFFFFFF, 0x1D1B20,
     SH_ROUND, 14, 0xFFFFFF, 0x1D1B20,
     SH_PILL, 0,
     0xFFFFFF, 160, 0x232127, 240,
     {L"Arial Black", L"Segoe UI Black", L"Segoe UI"}, false},
    {L"EXCEED GEAR", L"eg", L"ガンメタル・シアンのネオン管", 0x2FE0EF, 0xD9A441, 0xF2F4F5, 0xF2F4F5, 0x9AA4AD,
     SH_CUT_TR_BL, 22, 0x14181C, 238, 0x3A444D, 1.5f,
     SH_RECT, 0, 0x11161A, 0xF2F4F5,
     SH_RECT, 0, 0x11161A, 0xF2F4F5,
     SH_RECT, 0,
     0x000000, 150, 0x14181C, 230,
     {L"Bahnschrift Condensed", L"Bahnschrift", L"Segoe UI"}, false},
};

static const SkinSpec& SP() { return kSkins[SK]; }
static const wchar_t* const* skin_latin() { return SP().latin; }
static bool skin_italic() { return SP().italic; }

// Style for "auto": the version this DLL is built for.
static int auto_skin() {
    std::string k = game::build_key();
    if (k == "booth") return SK_BOOTH;
    if (k == "infinite_infection") return SK_II;
    if (k == "gravity_wars") return SK_GW;
    if (k == "heavenly_haven") return SK_HH;
    if (k == "vivid_wave") return SK_VW;
    return SK_NABLA;
}

static void set_skin_colors() {
    INK = from_rgb(SP().ink);
    INK_BG = from_rgb(SP().ink_bg);
    INK_DIM = from_rgb(SP().ink_dim);
}

static bool light_panels() { return SK == SK_II || SK == SK_HH; }

// ---------------------------------------------------------------------------
// Shapes
// ---------------------------------------------------------------------------
static void shape_path(GraphicsPath& p, const RectF& r, Shape sh, float k) {
    float x = r.X, y = r.Y, w = r.Width, h = r.Height;
    switch (sh) {
        case SH_ROUND: round_rect_path(p, r, k); return;
        case SH_PILL: round_rect_path(p, r, h / 2); return;
        case SH_SLANT: {
            k = std::min(k, w / 4);
            PointF pts[4] = {PointF(x + k, y), PointF(x + w, y), PointF(x + w - k, y + h), PointF(x, y + h)};
            p.AddPolygon(pts, 4);
            return;
        }
        case SH_CUT: {
            k = std::min(k, std::min(w, h) / 3);
            PointF pts[6] = {PointF(x + k, y), PointF(x + w, y), PointF(x + w, y + h - k), PointF(x + w - k, y + h),
                             PointF(x, y + h), PointF(x, y + k)};
            p.AddPolygon(pts, 6);
            return;
        }
        case SH_CUT_TL: {
            k = std::min(k, std::min(w, h) / 3);
            PointF pts[5] = {PointF(x + k, y), PointF(x + w, y), PointF(x + w, y + h), PointF(x, y + h), PointF(x, y + k)};
            p.AddPolygon(pts, 5);
            return;
        }
        case SH_CUT_TR_BL: {
            k = std::min(k, std::min(w, h) / 3);
            PointF pts[6] = {PointF(x, y), PointF(x + w - k, y), PointF(x + w, y + k), PointF(x + w, y + h),
                             PointF(x + k, y + h), PointF(x, y + h - k)};
            p.AddPolygon(pts, 6);
            return;
        }
        case SH_HEX: {
            float c = std::min(h / 2, w / 4);
            PointF pts[6] = {PointF(x + c, y), PointF(x + w - c, y), PointF(x + w, y + h / 2), PointF(x + w - c, y + h),
                             PointF(x + c, y + h), PointF(x, y + h / 2)};
            p.AddPolygon(pts, 6);
            return;
        }
        default: p.AddRectangle(r); return;
    }
}

static void fill_shape(Graphics& g, const RectF& r, Shape sh, float k, const Brush& b) {
    GraphicsPath p;
    shape_path(p, r, sh, k);
    g.FillPath(&b, &p);
}

static void stroke_shape(Graphics& g, const RectF& r, Shape sh, float k, const Color& c, float w) {
    if (w <= 0 || c.GetA() == 0) return;
    GraphicsPath p;
    shape_path(p, r, sh, k);
    Pen pen(c, w);
    pen.SetLineJoin(LineJoinMiter);
    g.DrawPath(&pen, &p);
}

static RectF inset(const RectF& r, float d) { return RectF(r.X + d, r.Y + d, r.Width - 2 * d, r.Height - 2 * d); }

// ---------------------------------------------------------------------------
// Panels, buttons, keys
// ---------------------------------------------------------------------------
// A panel: track card, option tiles, slider columns, list rows' backdrop.
static void skin_panel(Graphics& g, const RectF& r) {
    const SkinSpec& s = SP();
    Color fill = from_rgb(s.panel_fill, s.panel_a), line = from_rgb(s.panel_line);
    switch (SK) {
        case SK_BOOTH: {
            Pen glow(alpha(LIME, 110), 6);
            g.DrawRectangle(&glow, RectF(r.X - 5, r.Y - 5, r.Width + 10, r.Height + 10));
            SolidBrush b(fill);
            g.FillRectangle(&b, r);
            Pen w(line, 2);
            g.DrawRectangle(&w, r);
            Pen o(alpha(LIME, 170), 2);
            g.DrawRectangle(&o, RectF(r.X - 5, r.Y - 5, r.Width + 10, r.Height + 10));
            return;
        }
        case SK_II: {
            SolidBrush b(fill);
            fill_shape(g, r, s.panel, s.panel_k, b);
            stroke_shape(g, inset(r, 2), s.panel, s.panel_k, alpha(GOLD, 255), 4);
            stroke_shape(g, inset(r, 7), s.panel, s.panel_k * 0.8f, LIME, 2);
            return;
        }
        case SK_HH: {
            LinearGradientBrush b(PointF(0, r.Y), PointF(0, r.Y + r.Height), rgba(255, 255, 255, 235), rgba(238, 244, 249, 225));
            fill_shape(g, r, s.panel, s.panel_k, b);
            stroke_shape(g, r, s.panel, s.panel_k, line, s.panel_w);
            stroke_shape(g, inset(r, 2), s.panel, s.panel_k - 2, rgba(255, 255, 255, 200), 1.5f);
            return;
        }
        case SK_VW: {
            SolidBrush b(fill);
            fill_shape(g, r, s.panel, s.panel_k, b);
            // dotted texture
            GraphicsState st = g.Save();
            GraphicsPath clip;
            shape_path(clip, r, s.panel, s.panel_k);
            g.SetClip(&clip);
            SolidBrush dot(rgba(255, 255, 255, 14));
            for (float yy = r.Y + 9; yy < r.Y + r.Height; yy += 18)
                for (float xx = r.X + 9; xx < r.X + r.Width; xx += 18) g.FillEllipse(&dot, RectF(xx - 2, yy - 2, 4, 4));
            g.Restore(st);
            stroke_shape(g, inset(r, 2), s.panel, s.panel_k, LIME, 4);
            return;
        }
        case SK_EG: {
            SolidBrush b(fill);
            fill_shape(g, r, s.panel, s.panel_k, b);
            GraphicsState st = g.Save();
            GraphicsPath clip;
            shape_path(clip, r, s.panel, s.panel_k);
            g.SetClip(&clip);
            SolidBrush dot(rgba(255, 255, 255, 12));
            for (float yy = r.Y + 6, row = 0; yy < r.Y + r.Height; yy += 12, row++)
                for (float xx = r.X + ((int)row % 2 ? 7 : 0); xx < r.X + r.Width; xx += 14) g.FillEllipse(&dot, RectF(xx - 3, yy - 3, 6, 6));
            g.Restore(st);
            stroke_shape(g, r, s.panel, s.panel_k, line, s.panel_w);
            return;
        }
        default: {
            SolidBrush b(fill);
            fill_shape(g, r, s.panel, s.panel_k, b);
            stroke_shape(g, r, s.panel, s.panel_k, alpha(line, SK == SK_NABLA ? 120 : 255), s.panel_w);
        }
    }
}

// A light panel used for small tiles (option tiles, theme tiles): same look, fainter frame
// on the dark styles so a page of them isn't too busy.
static void skin_tile(Graphics& g, const RectF& r) {
    if (SK == SK_NABLA) {
        SolidBrush b(rgba(0, 0, 0, 190));
        g.FillRectangle(&b, r);
        return;
    }
    skin_panel(g, r);
}

// Default button colours of the style.
static Color btn_fill() { return from_rgb(SP().btn_fill, SK == SK_NABLA ? 0 : 235); }
static Color btn_ink() { return from_rgb(SP().btn_ink); }
static Color btn_line() {
    switch (SK) {
        case SK_BOOTH: return rgba(255, 255, 255);
        case SK_II: return rgba(36, 20, 47);
        case SK_GW: return LIME;
        case SK_HH: return LIME;
        case SK_VW: return rgba(29, 27, 32);
        case SK_EG: return rgba(75, 85, 94);
        default: return GOLD;
    }
}

// A button in the style's shape with the given fill / frame.
static void skin_box(Graphics& g, const RectF& r, const Color& fill, const Color& line, float lw = 3) {
    const SkinSpec& s = SP();
    float k = s.btn_k;
    SolidBrush b(fill);
    fill_shape(g, r, s.btn, k, b);
    if (SK == SK_EG) {
        stroke_shape(g, r, s.btn, k, line, 1.5f);
        SolidBrush bar(LIME);
        g.FillRectangle(&bar, RectF(r.X, r.Y, 4, r.Height));
        return;
    }
    if (SK == SK_BOOTH && line.GetA()) {
        GraphicsPath p;
        shape_path(p, inset(r, -3), s.btn, k);
        Pen glow(alpha(LIME, 70), 4);
        g.DrawPath(&glow, &p);
    }
    stroke_shape(g, r, s.btn, k, line, SK == SK_VW ? 3.0f : lw);
}

// Keyboard / 10-key key. Returns the label colour.
static Color skin_key(Graphics& g, const RectF& r, bool down, bool lit = false) {
    const SkinSpec& s = SP();
    switch (SK) {
        case SK_NABLA: metal_key(g, r, down, lit); return INK;
        case SK_BOOTH: {
            LinearGradientBrush b(PointF(0, r.Y), PointF(0, r.Y + r.Height), down ? alpha(LIME, 255) : rgba(244, 248, 252),
                                  down ? darker(LIME, 0.4f) : rgba(140, 156, 176));
            g.FillRectangle(&b, r);
            SolidBrush mid(rgba(93, 110, 132, down ? 0 : 90));
            g.FillRectangle(&mid, RectF(r.X, r.Y + r.Height * 0.5f, r.Width, 2));
            Pen p(rgba(11, 26, 51), 1.5f);
            g.DrawRectangle(&p, r);
            return from_rgb(s.key_ink);
        }
        case SK_EG: {
            SolidBrush b(down ? darker(LIME, 0.55f) : from_rgb(s.key_fill));
            g.FillRectangle(&b, r);
            Pen p(rgba(58, 68, 77), 1.5f);
            g.DrawRectangle(&p, r);
            SolidBrush bar(LIME);
            g.FillRectangle(&bar, RectF(r.X, r.Y, 4, r.Height));
            return from_rgb(s.key_ink);
        }
        default: {
            SolidBrush b(down ? (light_panels() || SK == SK_VW ? alpha(LIME, 255) : darker(LIME, 0.5f)) : from_rgb(s.key_fill));
            fill_shape(g, r, s.keysh, s.key_k, b);
            Color line = SK == SK_GW ? rgba(139, 122, 58) : SK == SK_HH ? rgba(185, 203, 219) : rgba(29, 27, 32);
            if (SK == SK_II) line = rgba(36, 20, 47);
            stroke_shape(g, r, s.keysh, s.key_k, line, SK == SK_VW ? 3.0f : 2.0f);
            return down && (light_panels() || SK == SK_VW) ? on_color(LIME) : from_rgb(s.key_ink);
        }
    }
}

// ---------------------------------------------------------------------------
// Difficulty badges
// ---------------------------------------------------------------------------
static void skin_badge(Graphics& g, float x, float y, float w, float h, int slot, int inf_ver, int level, bool selected) {
    if (level <= 0) return;
    Color c = diff_color(slot, inf_ver);
    RectF r(x, y, w, h);
    Shape sh = SH_SLANT;
    float k = h * 0.35f;
    Color fill = selected ? c : rgba(10, 10, 14, 220), line = c, label = selected ? on_color(c) : c,
          num = selected ? on_color(c) : rgba(255, 255, 255);
    float lw = 2.5f;
    switch (SK) {
        case SK_BOOTH:
            sh = SH_ROUND; k = h * 0.18f;
            fill = selected ? c : darker(c, 0.45f);
            line = rgba(255, 255, 255); lw = selected ? 3.5f : 2.0f;
            label = num = on_color(fill);
            break;
        case SK_II:
            sh = SH_SLANT; k = h * 0.3f;
            fill = selected ? c : mix(c, rgba(255, 255, 255), 0.55f);
            line = selected ? rgba(36, 20, 47) : c; lw = 2;
            label = num = selected ? on_color(c) : rgba(36, 20, 47);
            break;
        case SK_GW:
            sh = SH_CUT; k = h * 0.22f;
            fill = selected ? c : rgba(22, 24, 28, 235);
            line = c; lw = 2;
            label = selected ? on_color(c) : c; num = selected ? on_color(c) : rgba(255, 255, 255);
            break;
        case SK_HH:
            sh = SH_PILL;
            fill = selected ? c : rgba(255, 255, 255, 240);
            line = c; lw = 2;
            label = selected ? on_color(c) : c; num = selected ? on_color(c) : rgba(14, 36, 56);
            break;
        case SK_VW:
            sh = SH_HEX;
            fill = selected ? c : mix(c, rgba(35, 33, 39), 0.35f);
            line = rgba(29, 27, 32); lw = 2.5f;
            label = num = on_color(fill);
            break;
        case SK_EG:
            sh = SH_RECT;
            fill = selected ? c : rgba(15, 19, 22, 240);
            line = rgba(58, 68, 77); lw = 1.5f;
            label = selected ? on_color(c) : c; num = selected ? on_color(c) : rgba(255, 255, 255);
            break;
        default: break;
    }
    SolidBrush fb(fill);
    fill_shape(g, r, sh, k, fb);
    stroke_shape(g, r, sh, k, line, lw);
    if (SK == SK_EG && !selected) {
        SolidBrush bar(c);
        g.FillRectangle(&bar, RectF(x, y, 5, h));
    }
    wchar_t lv[8];
    swprintf(lv, 8, L"%02d", level);
    float pad = (sh == SH_SLANT || sh == SH_HEX) ? k * 0.7f : h * 0.3f;
    draw_text(g, game::diff_label(slot, inf_ver), RectF(x + pad, y, w * 0.5f - pad * 0.4f, h),
              font(true, std::min(h * 0.55f, w * 0.14f), true), label);
    draw_text(g, lv, RectF(x + w * 0.5f, y, w * 0.5f - pad * 0.8f, h), font(true, h * 0.68f, true), num);
}

// ---------------------------------------------------------------------------
// Sliders (オプション)
// ---------------------------------------------------------------------------
static void skin_slider(Graphics& g, const RectF& t, float f, bool shown) {
    float cx = t.X + t.Width / 2;
    float ky = t.Y + t.Height - f * t.Height;
    switch (SK) {
        case SK_NABLA: {
            SolidBrush tr(rgba(20, 20, 22));
            g.FillRectangle(&tr, t);
            Pen trp(rgba(200, 200, 200), 2);
            g.DrawRectangle(&trp, t);
            if (!shown) return;
            RectF knob(cx - 52, ky - 14, 104, 28);
            LinearGradientBrush kb(PointF(0, knob.Y), PointF(0, knob.Y + knob.Height), rgba(250, 250, 250), rgba(170, 170, 175));
            g.FillRectangle(&kb, knob);
            SolidBrush stripe(GOLD);
            g.FillRectangle(&stripe, RectF(knob.X + 4, knob.Y + 9, knob.Width - 8, 4));
            g.FillRectangle(&stripe, RectF(knob.X + 4, knob.Y + 16, knob.Width - 8, 4));
            return;
        }
        case SK_BOOTH: {
            RectF tr(cx - 9, t.Y, 18, t.Height);
            SolidBrush b(rgba(0, 0, 0));
            g.FillRectangle(&b, tr);
            Pen p(rgba(159, 176, 196), 2);
            g.DrawRectangle(&p, tr);
            if (!shown) return;
            SolidBrush glow(alpha(LIME, 70));
            g.FillRectangle(&glow, RectF(tr.X - 6, ky, tr.Width + 12, t.Y + t.Height - ky));
            SolidBrush fill(LIME);
            g.FillRectangle(&fill, RectF(tr.X + 2, ky, tr.Width - 4, t.Y + t.Height - ky));
            RectF knob(cx - 46, ky - 14, 92, 28);
            LinearGradientBrush kb(PointF(0, knob.Y), PointF(0, knob.Y + knob.Height), rgba(244, 248, 252), rgba(110, 126, 146));
            g.FillRectangle(&kb, knob);
            Pen kp(rgba(11, 26, 51), 1.5f);
            g.DrawRectangle(&kp, knob);
            return;
        }
        case SK_II: {
            RectF tr(cx - 12, t.Y, 24, t.Height);
            SolidBrush b(rgba(233, 227, 238));
            g.FillRectangle(&b, tr);
            if (shown) {
                SolidBrush a(LIME), s2(mix(LIME, rgba(255, 255, 255), 0.45f));
                for (float yy = t.Y + t.Height - 8; yy >= ky; yy -= 8) {
                    g.FillRectangle(&a, RectF(tr.X + 2, yy + 2, tr.Width - 4, 6));
                    g.FillRectangle(&s2, RectF(tr.X + 2, yy, tr.Width - 4, 2));
                }
            }
            Pen p(rgba(36, 20, 47), 2.5f);
            g.DrawRectangle(&p, tr);
            if (!shown) return;
            RectF knob(cx - 44, ky - 13, 88, 26);
            SolidBrush kb(rgba(36, 20, 47));
            fill_shape(g, knob, SH_SLANT, 12, kb);
            stroke_shape(g, knob, SH_SLANT, 12, rgba(255, 255, 255), 2.5f);
            return;
        }
        case SK_GW: {
            const int n = 16;
            float seg = t.Height / n;
            int lit = shown ? (int)std::lround(f * n) : 0;
            for (int i = 0; i < n; i++) {
                RectF sr(cx - 30, t.Y + t.Height - (i + 1) * seg + 2, 60, seg - 4);
                SolidBrush b(i < lit ? LIME : rgba(22, 24, 28));
                fill_shape(g, sr, SH_SLANT, 8, b);
            }
            return;
        }
        case SK_HH: {
            RectF tr(cx - 5, t.Y, 10, t.Height);
            SolidBrush b(rgba(201, 215, 228));
            fill_shape(g, tr, SH_PILL, 0, b);
            if (!shown) return;
            LinearGradientBrush fb(PointF(0, ky), PointF(0, t.Y + t.Height + 1), rgba(127, 224, 255), LIME);
            fill_shape(g, RectF(tr.X, ky, tr.Width, t.Y + t.Height - ky), SH_PILL, 0, fb);
            SolidBrush ring(LIME), white(rgba(255, 255, 255)), navy(rgba(14, 36, 56));
            g.FillEllipse(&ring, RectF(cx - 29, ky - 29, 58, 58));
            g.FillEllipse(&white, RectF(cx - 26, ky - 26, 52, 52));
            g.FillEllipse(&navy, RectF(cx - 22, ky - 22, 44, 44));
            return;
        }
        case SK_VW: {
            RectF tr(cx - 17, t.Y, 34, t.Height);
            SolidBrush b(rgba(255, 255, 255));
            fill_shape(g, tr, SH_PILL, 0, b);
            if (shown) {
                GraphicsState st = g.Save();
                GraphicsPath clip;
                shape_path(clip, RectF(tr.X + 4, ky, tr.Width - 8, t.Y + t.Height - ky - 4), SH_PILL, 0);
                g.SetClip(&clip);
                SolidBrush a(LIME), a2(mix(LIME, rgba(255, 255, 255), 0.45f));
                g.FillRectangle(&a, RectF(tr.X, ky, tr.Width, t.Height));
                for (float yy = ky - 40; yy < t.Y + t.Height; yy += 22) {
                    PointF band[4] = {PointF(tr.X, yy + 10), PointF(tr.X + tr.Width, yy), PointF(tr.X + tr.Width, yy + 7),
                                      PointF(tr.X, yy + 17)};
                    g.FillPolygon(&a2, band, 4);
                }
                g.Restore(st);
            }
            stroke_shape(g, tr, SH_PILL, 0, rgba(29, 27, 32), 3);
            if (!shown) return;
            RectF knob(cx - 34, ky - 18, 68, 36);
            SolidBrush kb(GOLD);
            fill_shape(g, knob, SH_HEX, 0, kb);
            stroke_shape(g, knob, SH_HEX, 0, rgba(29, 27, 32), 3);
            return;
        }
        case SK_EG: {
            RectF tr(cx - 7, t.Y, 14, t.Height);
            SolidBrush b(rgba(11, 14, 16));
            fill_shape(g, tr, SH_PILL, 0, b);
            stroke_shape(g, tr, SH_PILL, 0, rgba(58, 68, 77), 1.5f);
            if (!shown) return;
            SolidBrush glow(alpha(LIME, 70));
            fill_shape(g, RectF(tr.X - 5, ky, tr.Width + 10, t.Y + t.Height - ky), SH_PILL, 0, glow);
            SolidBrush fill(LIME);
            fill_shape(g, RectF(tr.X + 2, ky, tr.Width - 4, t.Y + t.Height - ky), SH_PILL, 0, fill);
            RectF knob(cx - 38, ky - 19, 76, 38);
            LinearGradientBrush kb(PointF(knob.X, knob.Y), PointF(knob.X + knob.Width, knob.Y + knob.Height), rgba(230, 233, 236),
                                   rgba(138, 145, 153));
            fill_shape(g, knob, SH_HEX, 0, kb);
            return;
        }
    }
}

// ▲ / ▼ step buttons under a slider.
static void skin_step(Graphics& g, const RectF& r, bool up, bool off, bool down) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
    // BOOTH: smaller and a little lower, clear of the slider frame above
    bool compact = SK == SK_BOOTH;
    if (compact) cy += 8;
    Color tri = off ? rgba(110, 110, 110) : down ? INK : GOLD;
    if (SK != SK_NABLA) {
        RectF b = compact ? RectF(cx - 18, cy - 16, 36, 32) : RectF(cx - 22, cy - 20, 44, 40);
        Color fill = rgba(0, 0, 0, 0);
        Shape sh = SH_RECT;
        float k = 0;
        switch (SK) {
            case SK_BOOTH: sh = SH_PILL; fill = up ? LIME : GOLD; tri = rgba(2, 16, 42); break;
            case SK_II: sh = SH_ROUND; k = 10; fill = LIME; tri = rgba(255, 255, 255); break;
            case SK_GW: sh = SH_CUT; k = 8; fill = rgba(22, 24, 28); tri = LIME; break;
            case SK_HH: sh = SH_PILL; fill = rgba(14, 36, 56); tri = LIME; break;
            case SK_VW: sh = SH_PILL; fill = up ? LIME : rgba(255, 255, 255); tri = up ? rgba(255, 255, 255) : LIME; break;
            case SK_EG: sh = SH_HEX; fill = rgba(15, 58, 64); tri = LIME; break;
            default: break;
        }
        if (off) { fill = alpha(fill, 90); tri = rgba(140, 140, 140); }
        if (down) fill = mix(fill, rgba(255, 255, 255), 0.35f);
        SolidBrush fb(fill);
        fill_shape(g, b, sh, k, fb);
        if (SK == SK_VW) stroke_shape(g, b, sh, k, rgba(29, 27, 32), 2.5f);
        if (SK == SK_EG) stroke_shape(g, b, sh, k, rgba(110, 143, 148), 2);
        if (SK == SK_BOOTH) stroke_shape(g, b, sh, k, rgba(255, 255, 255), 2);
    }
    SolidBrush fb(tri);
    float s = SK == SK_NABLA ? 16.0f : compact ? 9.0f : 11.0f;
    PointF pts[3];
    if (up) { pts[0] = PointF(cx - s, cy + s * 0.6f); pts[1] = PointF(cx + s, cy + s * 0.6f); pts[2] = PointF(cx, cy - s * 0.75f); }
    else { pts[0] = PointF(cx - s, cy - s * 0.6f); pts[1] = PointF(cx + s, cy - s * 0.6f); pts[2] = PointF(cx, cy + s * 0.75f); }
    g.FillPolygon(&fb, pts, 3);
}

// ---------------------------------------------------------------------------
// Top bar: tabs and the status heading
// ---------------------------------------------------------------------------
static void skin_bar(Graphics& g) {
    switch (SK) {
        case SK_BOOTH: {
            LinearGradientBrush bar(PointF(0, 0), PointF(0, 120), rgba(2, 10, 30, 235), rgba(4, 16, 44, 210));
            g.FillRectangle(&bar, RectF(0, 0, STAGE_W, 120));
            Pen glow(alpha(LIME, 90), 10);
            g.DrawLine(&glow, PointF(0, 118), PointF(STAGE_W, 118));
            Pen w(rgba(232, 244, 255), 3);
            g.DrawLine(&w, PointF(0, 118), PointF(STAGE_W, 118));
            return;
        }
        case SK_II: {
            SolidBrush bar(rgba(255, 255, 255, 235));
            g.FillRectangle(&bar, RectF(0, 0, STAGE_W, 120));
            Pen line(rgba(36, 20, 47), 4);
            g.DrawLine(&line, PointF(0, 118), PointF(STAGE_W, 118));
            SolidBrush blk(rgba(36, 20, 47));
            PointF pts[4] = {PointF(1250, 0), PointF(STAGE_W, 0), PointF(STAGE_W, 120), PointF(1200, 120)};
            g.FillPolygon(&blk, pts, 4);
            return;
        }
        case SK_GW: {
            SolidBrush bar(rgba(22, 24, 28, 235));
            g.FillRectangle(&bar, RectF(0, 0, STAGE_W, 120));
            Pen line(LIME, 3);
            g.DrawLine(&line, PointF(0, 118), PointF(760, 118));
            Pen line2(alpha(GOLD, 200), 2);
            g.DrawLine(&line2, PointF(780, 118), PointF(STAGE_W, 118));
            return;
        }
        case SK_HH: {
            SolidBrush bar(rgba(255, 255, 255, 120));
            g.FillRectangle(&bar, RectF(0, 0, STAGE_W, 120));
            LinearGradientBrush line(PointF(0, 0), PointF(STAGE_W, 0), rgba(14, 36, 56), alpha(LIME, 0));
            g.FillRectangle(&line, RectF(0, 116, STAGE_W, 3));
            return;
        }
        case SK_VW: {
            Pen line(rgba(29, 27, 32), 4);
            g.DrawLine(&line, PointF(0, 118), PointF(STAGE_W, 118));
            return;
        }
        case SK_EG: {
            SolidBrush bar(rgba(17, 22, 26, 235));
            g.FillRectangle(&bar, RectF(0, 0, STAGE_W, 120));
            Pen glow(alpha(LIME, 80), 8);
            g.DrawLine(&glow, PointF(0, 118), PointF(STAGE_W, 118));
            Pen line(LIME, 2.5f);
            g.DrawLine(&line, PointF(0, 118), PointF(STAGE_W, 118));
            SolidBrush stripe(rgba(201, 206, 211, 150));
            for (float x = 140; x < 560; x += 22) {
                PointF pts[4] = {PointF(x + 6, 122), PointF(x + 16, 122), PointF(x + 10, 132), PointF(x, 132)};
                g.FillPolygon(&stripe, pts, 4);
            }
            return;
        }
        default: {
            LinearGradientBrush bar(PointF(0, 0), PointF(0, 120), rgba(0, 0, 0, 240), alpha(mix(BG_TOP, rgba(0, 0, 0), 0.2f), 230));
            g.FillRectangle(&bar, RectF(0, 0, STAGE_W, 120));
            Pen glow(alpha(LIME, 70), 10);
            g.DrawLine(&glow, PointF(0, 118), PointF(STAGE_W, 118));
            Pen line(LIME, 3);
            g.DrawLine(&line, PointF(0, 118), PointF(STAGE_W, 118));
        }
    }
}

// Draws a tab (not NABLA, which keeps its own look). Returns the colour for the icon / label.
static Color skin_tab(Graphics& g, const RectF& r, bool active, bool down) {
    const SkinSpec& s = SP();
    Color fill, line(0, 0, 0, 0), ink;
    float k = s.tab_k;
    switch (SK) {
        case SK_BOOTH:
            if (active) { fill = rgba(6, 18, 46); line = rgba(255, 255, 255); ink = rgba(255, 255, 255); }
            else { fill = rgba(220, 230, 242); line = rgba(11, 26, 51); ink = rgba(11, 26, 51); }
            break;
        case SK_II:
            fill = active ? GOLD : rgba(75, 70, 82); ink = rgba(255, 255, 255);
            if (active) line = rgba(255, 255, 255);
            break;
        case SK_GW:
            fill = active ? rgba(238, 240, 243) : rgba(22, 24, 28); ink = active ? rgba(22, 24, 28) : rgba(169, 173, 181);
            line = active ? LIME : rgba(139, 122, 58);
            break;
        case SK_HH:
            fill = active ? rgba(255, 255, 255) : rgba(14, 36, 56); ink = active ? rgba(14, 36, 56) : rgba(159, 183, 204);
            break;
        case SK_VW:
            fill = active ? LIME : rgba(29, 27, 32); ink = rgba(255, 255, 255);
            if (active) line = rgba(255, 255, 255);
            break;
        case SK_EG:
            fill = active ? rgba(13, 42, 48) : rgba(17, 22, 26); ink = active ? rgba(255, 255, 255) : rgba(170, 179, 187);
            line = active ? LIME : rgba(75, 85, 94);
            break;
        default: fill = rgba(16, 18, 16); ink = INK; break;
    }
    if (down) fill = mix(fill, LIME, 0.45f);
    if (SK == SK_BOOTH && !active) {
        LinearGradientBrush b(PointF(0, r.Y), PointF(0, r.Y + r.Height), rgba(244, 248, 252), rgba(150, 166, 186));
        fill_shape(g, r, s.tab, k, b);
    } else {
        SolidBrush b(fill);
        fill_shape(g, r, s.tab, k, b);
    }
    if ((SK == SK_BOOTH || SK == SK_EG) && active) {
        GraphicsPath p;
        shape_path(p, inset(r, -4), s.tab, k);
        Pen glow(alpha(LIME, 110), 6);
        g.DrawPath(&glow, &p);
    }
    if (line.GetA()) stroke_shape(g, (SK == SK_II || SK == SK_VW) ? inset(r, 4) : r, s.tab, k, line, SK == SK_GW ? 2.0f : 3.0f);
    if (SK == SK_HH && active) {
        SolidBrush u(LIME);
        g.FillRectangle(&u, RectF(r.X + k, r.Y + r.Height - 5, r.Width - 2 * k, 5));
    }
    return ink;
}

// Status heading on the right of the top bar.
static void skin_status(Graphics& g, const wchar_t* st, bool lit) {
    RectF rr(1150, 40, 740, 76);
    Color c = lit ? LIME : INK_DIM;
    switch (SK) {
        case SK_BOOTH: glow_text(g, st, rr, font(true, 54, true), lit ? rgba(255, 255, 255) : INK_DIM, StringAlignmentFar); break;
        case SK_II: draw_text(g, st, rr, font(true, 54, true), rgba(255, 255, 255), StringAlignmentFar); break;
        case SK_GW: draw_text(g, st, rr, font(true, 56, true), lit ? rgba(238, 240, 243) : INK_DIM, StringAlignmentFar); break;
        case SK_HH: draw_text(g, st, rr, font(true, 54, true), rgba(14, 36, 56), StringAlignmentFar); break;
        case SK_VW: {
            Color sh = lit ? LIME : rgba(180, 180, 180);
            draw_text(g, st, RectF(rr.X + 5, rr.Y + 5, rr.Width, rr.Height), font(true, 54, true), sh, StringAlignmentFar);
            for (int dx = -3; dx <= 3; dx += 3)
                for (int dy = -3; dy <= 3; dy += 3)
                    if (dx || dy) draw_text(g, st, RectF(rr.X + dx, rr.Y + dy, rr.Width, rr.Height), font(true, 54, true), rgba(29, 27, 32), StringAlignmentFar);
            draw_text(g, st, rr, font(true, 54, true), rgba(255, 255, 255), StringAlignmentFar);
            break;
        }
        case SK_EG: {
            for (int dx = -2; dx <= 2; dx += 2)
                for (int dy = -2; dy <= 2; dy += 2)
                    if (dx || dy) draw_text(g, st, RectF(rr.X + dx, rr.Y + dy, rr.Width, rr.Height), font(true, 60, true), rgba(58, 52, 40), StringAlignmentFar);
            draw_text(g, st, rr, font(true, 60, true), lit ? rgba(243, 234, 210) : INK_DIM, StringAlignmentFar);
            break;
        }
        default: glow_text(g, st, rr, font(true, 56, true), c, StringAlignmentFar); break;
    }
}

// ---------------------------------------------------------------------------
// HOME: the two big round buttons. icon(g, cx, cy, size, colour) draws the symbol.
// ---------------------------------------------------------------------------
static void skin_orb(Graphics& g, const RectF& br, const std::wstring& label, bool option, bool down) {
    float cx = br.X + br.Width / 2, cy = br.Y + br.Height / 2 - 34, R = 178;
    Color side = option ? GOLD : LIME;  // BOOTH / VW colour the two buttons differently
    Color icol;
    auto circle = [&](float r) { return RectF(cx - r, cy - r, 2 * r, 2 * r); };
    switch (SK) {
        case SK_BOOTH: {
            SolidBrush halo(alpha(side, 60));
            g.FillEllipse(&halo, circle(R + 30));
            SolidBrush ring(side), dark(rgba(6, 18, 46));
            g.FillEllipse(&ring, circle(R + 14));
            g.FillEllipse(&dark, circle(R + 10));
            GraphicsPath face;
            face.AddEllipse(circle(R));
            PathGradientBrush fb(&face);
            fb.SetCenterPoint(PointF(cx, cy - R * 0.2f));
            Color cols[3] = {rgba(4, 16, 48), side, rgba(240, 248, 255)};
            REAL pos[3] = {0.0f, 0.55f, 1.0f};
            fb.SetInterpolationColors(cols, pos, 3);
            g.FillPath(&fb, &face);
            Pen rim(rgba(232, 244, 255), 4);
            g.DrawEllipse(&rim, circle(R));
            icol = rgba(6, 18, 46);
            if (down) { SolidBrush d(rgba(255, 255, 255, 60)); g.FillEllipse(&d, circle(R)); }
            break;
        }
        case SK_II: {
            SolidBrush rim(GOLD), white(rgba(255, 255, 255));
            g.FillEllipse(&rim, circle(R));
            g.FillEllipse(&white, circle(R - 8));
            LinearGradientBrush face(PointF(0, cy - R), PointF(0, cy + R), mix(LIME, rgba(255, 255, 255), 0.45f), darker(LIME, 0.25f));
            g.FillEllipse(&face, circle(R - 14));
            SolidBrush gloss(rgba(255, 255, 255, 70));
            g.FillEllipse(&gloss, RectF(cx - R * 0.7f, cy - R + 20, R * 1.4f, R * 0.7f));
            icol = rgba(255, 255, 255);
            if (down) { SolidBrush d(rgba(0, 0, 0, 50)); g.FillEllipse(&d, circle(R - 14)); }
            break;
        }
        case SK_GW: {
            Pen seg(LIME, 14);
            for (int i = 0; i < 12; i++) g.DrawArc(&seg, circle(R - 7), i * 30.0f + 4, 22);
            SolidBrush dark(rgba(22, 24, 28)), face(rgba(42, 45, 51));
            g.FillEllipse(&dark, circle(R - 16));
            g.FillEllipse(&face, circle(R - 30));
            Pen rim(rgba(139, 122, 58), 2);
            g.DrawEllipse(&rim, circle(R - 30));
            icol = LIME;
            if (down) { SolidBrush d(alpha(LIME, 50)); g.FillEllipse(&d, circle(R - 30)); }
            break;
        }
        case SK_HH: {
            Pen dash(LIME, 1.5f);
            REAL pat[2] = {4, 6};
            dash.SetDashPattern(pat, 2);
            g.DrawEllipse(&dash, circle(R + 34));
            SolidBrush acc(LIME), white(rgba(255, 255, 255)), navy(rgba(14, 36, 56));
            g.FillEllipse(&acc, circle(R + 12));
            g.FillEllipse(&white, circle(R + 10));
            g.FillEllipse(&navy, circle(R + 6));
            LinearGradientBrush face(PointF(0, cy - R), PointF(0, cy + R), rgba(255, 255, 255), rgba(230, 239, 247));
            g.FillEllipse(&face, circle(R));
            icol = rgba(14, 36, 56);
            if (down) { SolidBrush d(alpha(LIME, 60)); g.FillEllipse(&d, circle(R)); }
            break;
        }
        case SK_VW: {
            SolidBrush shadow(side), white(down ? mix(side, rgba(255, 255, 255), 0.7f) : rgba(255, 255, 255));
            g.FillEllipse(&shadow, RectF(cx - R + 14, cy - R + 14, 2 * R, 2 * R));
            g.FillEllipse(&white, circle(R));
            Pen rim(rgba(29, 27, 32), 7);
            g.DrawEllipse(&rim, circle(R));
            icol = rgba(29, 27, 32);
            break;
        }
        case SK_EG: {
            RectF hx(cx - R - 14, cy - R + 18, 2 * R + 28, 2 * R - 36);
            GraphicsPath gp;
            shape_path(gp, inset(hx, -10), SH_HEX, 0);
            SolidBrush glow(alpha(LIME, 50));
            g.FillPath(&glow, &gp);
            SolidBrush acc(LIME), rim(rgba(110, 143, 148)), face(down ? rgba(20, 80, 88) : rgba(15, 58, 64));
            fill_shape(g, hx, SH_HEX, 0, acc);
            fill_shape(g, inset(hx, 6), SH_HEX, 0, rim);
            fill_shape(g, inset(hx, 13), SH_HEX, 0, face);
            icol = LIME;
            break;
        }
        default: return;
    }
    if (option) icon_gear(g, cx, cy, 78, icol);
    else icon_search(g, cx - 6, cy - 4, 92, icol);
    // label under the button
    RectF lr(cx - 230, cy + R + 22, 460, 60);
    switch (SK) {
        case SK_II: {
            RectF tag(cx - 130, lr.Y + 4, 260, 52);
            SolidBrush b(rgba(36, 20, 47));
            fill_shape(g, tag, SH_SLANT, 16, b);
            draw_text(g, label, tag, font(false, 30, true), rgba(255, 255, 255));
            break;
        }
        case SK_GW: {
            RectF tag(cx - 140, lr.Y + 4, 280, 52);
            SolidBrush b(rgba(22, 24, 28));
            fill_shape(g, tag, SH_CUT, 12, b);
            draw_text(g, std::wstring(L"◆ ") + label, tag, font(false, 28, true), rgba(238, 240, 243));
            break;
        }
        case SK_VW: {
            for (int dx = -3; dx <= 3; dx += 3)
                for (int dy = -3; dy <= 3; dy += 3)
                    if (dx || dy) draw_text(g, label, RectF(lr.X + dx, lr.Y + dy, lr.Width, lr.Height), font(false, 38, true), rgba(29, 27, 32));
            draw_text(g, label, lr, font(false, 38, true), rgba(255, 255, 255));
            break;
        }
        case SK_BOOTH: glow_text(g, label, lr, font(false, 36, true), rgba(255, 255, 255)); break;
        case SK_EG: draw_text(g, label, lr, font(false, 38, true), rgba(243, 234, 210)); break;
        default: draw_text(g, label, lr, font(false, 36, true), INK_BG); break;
    }
}

// ---------------------------------------------------------------------------
// Backgrounds (stage coordinates; the caller sets the transform)
// ---------------------------------------------------------------------------
static void radial(Graphics& g, float x, float y, float r, const Color& c) {
    GraphicsPath p;
    p.AddEllipse(x - r, y - r, r * 2, r * 2);
    PathGradientBrush pb(&p);
    pb.SetCenterColor(c);
    Color edge(0, c.GetR(), c.GetG(), c.GetB());
    INT n = 1;
    pb.SetSurroundColors(&edge, &n);
    g.FillPath(&pb, &p);
}

static void bg_booth(Graphics& g) {
    SolidBrush base(rgba(1, 6, 22));
    g.FillRectangle(&base, RectF(-200, -200, STAGE_W + 400, STAGE_H + 400));
    radial(g, 960, 500, 700, alpha(LIME, 80));
    const float vx = 960, vy = 500;
    Pen line(alpha(LIME, 56), 1.8f);
    const float ks[] = {1.0f, 0.72f, 0.52f, 0.38f, 0.28f, 0.2f, 0.14f, 0.1f};
    for (float k : ks) {
        float w = STAGE_W * 1.1f * k, h = STAGE_H * 1.15f * k;
        g.DrawRectangle(&line, RectF(vx - w / 2, vy - h / 2, w, h));
    }
    float ends[][2] = {{-120, -90}, {STAGE_W + 120, -90}, {-120, STAGE_H + 90}, {STAGE_W + 120, STAGE_H + 90},
                       {480, -90}, {1440, -90}, {480, STAGE_H + 90}, {1440, STAGE_H + 90},
                       {-120, 500}, {STAGE_W + 120, 500}, {-120, 225}, {STAGE_W + 120, 225}, {-120, 780}, {STAGE_W + 120, 780}};
    for (auto& e : ends) g.DrawLine(&line, PointF(e[0], e[1]), PointF(vx, vy));
    Pen lit(alpha(LIME, 190), 3.5f), litg(alpha(LIME, 60), 9);
    float pairs[][2] = {{1.0f, 0.72f}, {0.72f, 0.52f}, {0.52f, 0.38f}};
    for (auto& pr : pairs)
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sy = -1; sy <= 1; sy += 2) {
                PointF a(vx + sx * STAGE_W * 1.1f * pr[0] / 2 * 0.55f, vy + sy * STAGE_H * 1.15f * pr[0] / 2);
                PointF b(vx + sx * STAGE_W * 1.1f * pr[1] / 2 * 0.55f, vy + sy * STAGE_H * 1.15f * pr[1] / 2);
                g.DrawLine(&litg, a, b);
                g.DrawLine(&lit, a, b);
            }
    // light beams from the top corners (soft edges: a few widening passes)
    for (int side = 0; side < 2; side++) {
        for (int pass = 0; pass < 4; pass++) {
            float spread = 30.0f + pass * 40;
            float x0 = side ? STAGE_W - 60 : 60, x1 = side ? STAGE_W - 255 : 255;
            float bx0 = side ? 870 : 1050, bx1 = side ? 1215 : 705;
            PointF pts[4] = {PointF(x0 - (side ? -spread : spread) * 0.3f, -60), PointF(x1 + (side ? -spread : spread) * 0.3f, -60),
                             PointF(bx1 + (side ? -spread : spread), STAGE_H + 60), PointF(bx0 - (side ? -spread : spread), STAGE_H + 60)};
            LinearGradientBrush lb(PointF(0, -60), PointF(0, STAGE_H + 60), rgba(255, 255, 255, pass == 0 ? 120 : 34), alpha(LIME, 0));
            g.FillPolygon(&lb, pts, 4);
        }
    }
}

static void bg_ii(Graphics& g) {
    SolidBrush base(rgba(228, 227, 234));
    g.FillRectangle(&base, RectF(-200, -200, STAGE_W + 400, STAGE_H + 400));
    const float R = 24, W = R * 3, H = R * 1.7320508f;
    Pen lilac(rgba(185, 169, 200, 140), 1.5f), white(rgba(255, 255, 255, 235), 2.4f);
    for (int pass = 0; pass < 2; pass++) {
        Pen& p = pass ? white : lilac;
        float off = pass ? 0 : 3;
        for (float y = -H; y < STAGE_H + H; y += H)
            for (float x = -W; x < STAGE_W + W; x += W) {
                float ox = x + off, oy = y + off;
                PointF hx[6] = {PointF(ox, oy + H / 2), PointF(ox + R / 2, oy), PointF(ox + R * 1.5f, oy),
                                PointF(ox + R * 2, oy + H / 2), PointF(ox + R * 1.5f, oy + H), PointF(ox + R / 2, oy + H)};
                g.DrawPolygon(&p, hx, 6);
                g.DrawLine(&p, PointF(ox + R * 2, oy + H / 2), PointF(ox + W, oy + H / 2));
            }
    }
    radial(g, 1440, 220, 760, rgba(255, 255, 255, 210));
    SolidBrush acc(alpha(LIME, 40));
    float cells[][2] = {{1524, 62}, {1596, 104}, {1452, 104}, {228, 958}, {300, 1000}};
    for (auto& c : cells) {
        float ox = c[0], oy = c[1];
        PointF hx[6] = {PointF(ox, oy + H / 2), PointF(ox + R / 2, oy), PointF(ox + R * 1.5f, oy),
                        PointF(ox + R * 2, oy + H / 2), PointF(ox + R * 1.5f, oy + H), PointF(ox + R / 2, oy + H)};
        g.FillPolygon(&acc, hx, 6);
    }
}

static void bg_gw(Graphics& g) {
    SolidBrush base(rgba(10, 12, 9));
    g.FillRectangle(&base, RectF(-200, -200, STAGE_W + 400, STAGE_H + 400));
    SolidBrush band(rgba(18, 26, 21)), band2(rgba(24, 36, 28));
    g.FillRectangle(&band, RectF(660, -10, 600, STAGE_H + 20));
    g.FillRectangle(&band2, RectF(840, -10, 240, STAGE_H + 20));
    const float S15 = 1.5f;  // the design was drawn at 1280 x 720
    auto trace = [&](std::initializer_list<PointF> pts, const Color& c, float w, bool dot) {
        std::vector<PointF> v;
        for (auto p : pts) v.push_back(PointF(p.X * S15, p.Y * S15));
        for (int m = 0; m < 2; m++) {
            std::vector<PointF> q = v;
            if (m) for (auto& p : q) p.X = STAGE_W - p.X;
            Pen pen(c, w);
            pen.SetLineJoin(LineJoinMiter);
            g.DrawLines(&pen, q.data(), (INT)q.size());
            if (dot) {
                PointF e = q.back().Y <= 0 || q.back().Y >= STAGE_H || q.back().X <= 0 ? q.front() : q.back();
                if (e.Y > 0 && e.Y < STAGE_H && e.X > 0 && e.X < STAGE_W) {
                    SolidBrush d(c);
                    g.FillEllipse(&d, RectF(e.X - 5, e.Y - 5, 10, 10));
                }
            }
        }
    };
    Color faint = rgba(58, 63, 38), gold = alpha(LIME, 230), orange = alpha(GOLD, 190);
    trace({PointF(220, 0), PointF(220, 80), PointF(120, 180), PointF(120, 720)}, faint, 3, false);
    trace({PointF(160, 0), PointF(160, 60), PointF(60, 160), PointF(60, 720)}, faint, 3, false);
    trace({PointF(500, 0), PointF(500, 60), PointF(380, 180), PointF(380, 500), PointF(300, 580), PointF(300, 720)}, orange, 3, true);
    trace({PointF(470, 330), PointF(400, 330), PointF(340, 270), PointF(0, 270)}, orange, 3, true);
    trace({PointF(470, 410), PointF(400, 410), PointF(350, 460), PointF(0, 460)}, orange, 3, true);
    trace({PointF(260, 0), PointF(260, 120), PointF(200, 180), PointF(0, 180)}, orange, 3, true);
    trace({PointF(260, 720), PointF(260, 620), PointF(200, 560), PointF(0, 560)}, orange, 3, true);
    Pen glow(alpha(LIME, 50), 9);
    trace({PointF(560, 0), PointF(560, 110), PointF(470, 200), PointF(470, 720)}, gold, 3.3f, true);
    trace({PointF(520, 0), PointF(520, 80), PointF(420, 180), PointF(420, 540), PointF(340, 620), PointF(340, 720)}, gold, 3.3f, true);
    trace({PointF(480, 360), PointF(360, 360), PointF(300, 300), PointF(0, 300)}, gold, 3.3f, true);
    trace({PointF(480, 380), PointF(380, 380), PointF(320, 440), PointF(0, 440)}, gold, 3.3f, true);
    trace({PointF(600, 0), PointF(600, 160), PointF(560, 200)}, gold, 3.3f, true);
    trace({PointF(600, 720), PointF(600, 560), PointF(560, 520)}, gold, 3.3f, true);
    Pen chev(alpha(LIME, 140), 3);
    for (float y = 12; y < STAGE_H; y += 33) {
        PointF c[3] = {PointF(949, y), PointF(960, y + 9), PointF(971, y)};
        g.DrawLines(&chev, c, 3);
    }
    PointF dia[4] = {PointF(960, 315), PointF(1215, 540), PointF(960, 765), PointF(705, 540)};
    SolidBrush df(rgba(15, 22, 18, 220));
    g.FillPolygon(&df, dia, 4);
    Pen dg(alpha(LIME, 70), 12), dl(LIME, 4.5f);
    g.DrawPolygon(&dg, dia, 4);
    g.DrawPolygon(&dl, dia, 4);
    PointF dia2[4] = {PointF(960, 360), PointF(1164, 540), PointF(960, 720), PointF(756, 540)};
    Pen d2(GOLD, 2.2f);
    g.DrawPolygon(&d2, dia2, 4);
}

static void bg_hh(Graphics& g) {
    LinearGradientBrush sky(PointF(0, -10), PointF(0, STAGE_H + 10), rgba(227, 245, 255), rgba(86, 180, 238));
    Color cols[3] = {rgba(227, 245, 255), rgba(159, 217, 251), rgba(86, 180, 238)};
    REAL pos[3] = {0.0f, 0.55f, 1.0f};
    sky.SetInterpolationColors(cols, pos, 3);
    g.FillRectangle(&sky, RectF(-200, -10, STAGE_W + 400, STAGE_H + 20));
    Pen big(rgba(255, 255, 255, 64), 3);
    g.DrawEllipse(&big, RectF(960 - 705, 570 - 705, 1410, 1410));
    Pen bigd(rgba(255, 255, 255, 40), 1.5f);
    REAL pat[2] = {4, 10};
    bigd.SetDashPattern(pat, 2);
    g.DrawEllipse(&bigd, RectF(960 - 780, 570 - 780, 1560, 1560));
    auto cluster = [&](float cx, float cy, float s, std::initializer_list<std::pair<int, int>> segs) {
        auto circ = [&](float r) { return RectF(cx - r * s, cy - r * s, 2 * r * s, 2 * r * s); };
        Pen fog(rgba(255, 255, 255, 30), 15 * s);
        g.DrawEllipse(&fog, circ(390));
        Pen thin(rgba(255, 255, 255, 115), 1.5f);
        g.DrawEllipse(&thin, circ(307));
        Pen dash(rgba(255, 255, 255, 150), 1.8f);
        REAL dp[2] = {1.5f, 5};
        dash.SetDashPattern(dp, 2);
        g.DrawEllipse(&dash, circ(225));
        SolidBrush centre(rgba(255, 255, 255, 90));
        g.FillEllipse(&centre, circ(150));
        Pen ring(rgba(255, 255, 255, 230), 4.5f);
        g.DrawEllipse(&ring, circ(180));
        Pen ring2(rgba(255, 255, 255, 180), 1.5f);
        g.DrawEllipse(&ring2, circ(158));
        Pen acc(LIME, 3);
        g.DrawEllipse(&acc, circ(150));
        static const Color holo[5] = {rgba(255, 216, 74), rgba(255, 111, 174), rgba(180, 140, 255), rgba(111, 240, 200),
                                      rgba(255, 255, 255)};
        int i = 0;
        for (auto& sg : segs) {
            Pen hp(holo[i++ % 5], 10.5f * s);
            hp.SetStartCap(LineCapRound);
            hp.SetEndCap(LineCapRound);
            g.DrawArc(&hp, circ(270), (float)sg.first, (float)(sg.second - sg.first));
        }
        Pen outer(LIME, 6 * s);
        g.DrawArc(&outer, circ(348), 200, 90);
    };
    cluster(1665, 225, 1.0f, {{-80, -50}, {-40, -10}, {0, 25}, {35, 60}, {100, 120}});
    cluster(165, 960, 0.8f, {{180, 215}, {225, 255}, {265, 300}, {310, 330}});
    float ys[] = {918, 960, 1002, 1041};
    int as[] = {90, 64, 102, 52};
    for (int i = 0; i < 4; i++) {
        Pen w(rgba(255, 255, 255, as[i]), 2.5f);
        float y = ys[i];
        g.DrawBezier(&w, PointF(0, y), PointF(240, y - 14), PointF(480, y + 14), PointF(960, y));
        g.DrawBezier(&w, PointF(960, y), PointF(1200, y - 14), PointF(1680, y + 14), PointF(1920, y));
    }
    Font* hud = font(true, 16, false);
    Color ht = rgba(255, 255, 255, 180);
    draw_text(g, L"SYNC ··· 100%   LINK 01–04", RectF(1305, 54, 520, 22), hud, ht, StringAlignmentNear);
    draw_text(g, L"HAVEN.SYS   STATUS: CLEAR", RectF(1305, 78, 520, 22), hud, ht, StringAlignmentNear);
    draw_text(g, L"SIGNAL  ▸▸▸  STABLE", RectF(54, 690, 420, 22), hud, ht, StringAlignmentNear);
    draw_text(g, L"ORBIT 04 / 12", RectF(54, 714, 420, 22), hud, ht, StringAlignmentNear);
    LinearGradientBrush holo(PointF(0, 0), PointF(0, STAGE_H), rgba(255, 216, 74), rgba(111, 240, 200));
    Color hc[4] = {rgba(255, 216, 74), rgba(255, 111, 174), rgba(180, 140, 255), rgba(111, 240, 200)};
    REAL hp[4] = {0.0f, 0.35f, 0.7f, 1.0f};
    holo.SetInterpolationColors(hc, hp, 4);
    g.FillRectangle(&holo, RectF(0, 0, 9, STAGE_H));
    g.FillRectangle(&holo, RectF(STAGE_W - 9, 0, 9, STAGE_H));
}

// VIVID WAVE: a white, colourful vector collage (pink / cyan bands, chevrons, checker strips,
// halftone dots, confetti triangles). Pink = accent, cyan = highlight, so themes recolour it.
static void vw_poly(Graphics& g, const Color& c, std::initializer_list<PointF> pts) {
    std::vector<PointF> v(pts);
    SolidBrush b(c);
    g.FillPolygon(&b, v.data(), (INT)v.size());
}
static void vw_tri(Graphics& g, float x, float y, float sz, float rot, const Color& c, bool outline) {
    PointF p[3];
    for (int i = 0; i < 3; i++) {
        float a = (rot + i * 120.0f) * 3.14159265f / 180.0f;
        p[i] = PointF(x + sz * std::cos(a), y + sz * std::sin(a));
    }
    if (outline) {
        Pen pen(c, 4);
        pen.SetLineJoin(LineJoinRound);
        g.DrawPolygon(&pen, p, 3);
    } else {
        SolidBrush b(c);
        g.FillPolygon(&b, p, 3);
    }
}
// halftone: dots growing from one corner of the (rotated) area to the other
static void vw_halftone(Graphics& g, float x, float y, float w, float h, float step, float rot, const Color& c) {
    GraphicsState st = g.Save();
    g.TranslateTransform(x, y);
    g.RotateTransform(rot);
    SolidBrush b(c);
    for (float yy = 0; yy < h; yy += step)
        for (float xx = 0; xx < w; xx += step) {
            float k = (xx / w) * 0.75f + (yy / h) * 0.25f;
            float r = step * 0.46f * (1.0f - k);
            if (r > 0.6f) g.FillEllipse(&b, RectF(xx - r + ((int)(yy / step) % 2 ? step / 2 : 0), yy - r, 2 * r, 2 * r));
        }
    g.Restore(st);
}
static void vw_checker(Graphics& g, float x, float y, float len, float cell, int rows, float rot, const Color& a, const Color& b) {
    GraphicsState st = g.Save();
    g.TranslateTransform(x, y);
    g.RotateTransform(rot);
    SolidBrush ba(a), bb(b);
    for (int r = 0; r < rows; r++)
        for (float xx = 0; xx < len; xx += cell)
            g.FillRectangle(((int)(xx / cell) + r) % 2 ? &ba : &bb, RectF(xx, r * cell, cell, cell));
    g.Restore(st);
}
static void bg_vw(Graphics& g) {
    const Color pink = LIME, cyan = GOLD, yellow = rgba(255, 220, 40), orange = rgba(255, 146, 52),
                violet = rgba(156, 102, 236), ink = rgba(29, 27, 32), pale = rgba(238, 238, 243);
    SolidBrush base(rgba(255, 255, 255));
    g.FillRectangle(&base, RectF(-200, -200, STAGE_W + 400, STAGE_H + 400));
    // big pale shapes behind everything
    vw_poly(g, pale, {PointF(380, -40), PointF(1500, -40), PointF(1180, 1120), PointF(60, 1120)});
    vw_poly(g, rgba(246, 246, 249), {PointF(1560, 160), PointF(2000, 60), PointF(2000, 700), PointF(1380, 860)});
    {
        Pen pl(rgba(228, 228, 236), 26);
        g.DrawLine(&pl, PointF(-60, 760), PointF(820, -60));
        g.DrawLine(&pl, PointF(1180, 1140), PointF(2000, 360));
    }
    // fine diagonal speed lines
    {
        Pen lp(alpha(pink, 60), 2), lc(alpha(cyan, 70), 2);
        for (int i = 0; i < 9; i++) {
            float o = i * 22.0f;
            g.DrawLine(i % 2 ? &lc : &lp, PointF(1000 + o, -20), PointF(260 + o, 1100));
        }
    }
    // halftone fields
    vw_halftone(g, 1300, 300, 520, 300, 18, -22, alpha(pink, 70));
    vw_halftone(g, -40, 520, 420, 360, 18, -22, alpha(cyan, 80));
    vw_halftone(g, 820, 40, 380, 200, 16, -22, alpha(violet, 45));
    // top-left banner: pink band with white chevrons and a cyan edge
    vw_poly(g, pink, {PointF(-100, -100), PointF(1060, -100), PointF(860, 140), PointF(-100, 330)});
    vw_poly(g, cyan, {PointF(-100, 330), PointF(860, 140), PointF(840, 164), PointF(-100, 358)});
    vw_poly(g, ink, {PointF(-100, 358), PointF(840, 164), PointF(832, 174), PointF(-100, 370)});
    {
        GraphicsState st = g.Save();
        g.TranslateTransform(700, 70);
        g.RotateTransform(-11);
        SolidBrush w(rgba(255, 255, 255, 230));
        for (int i = 0; i < 3; i++) {
            float x = i * 44.0f;
            PointF ch[6] = {PointF(x, 0), PointF(x + 18, 0), PointF(x + 42, 26), PointF(x + 18, 52), PointF(x, 52), PointF(x + 24, 26)};
            g.FillPolygon(&w, ch, 6);
        }
        g.Restore(st);
    }
    vw_halftone(g, 40, 150, 520, 170, 14, -11, rgba(255, 255, 255, 90));
    // bottom-right: layered pink / checker / cyan bands
    vw_poly(g, alpha(cyan, 230), {PointF(1040, 1180), PointF(2000, 560), PointF(2000, 660), PointF(1200, 1180)});
    vw_checker(g, 1150, 1080, 1200, 16, 2, -33, ink, rgba(255, 255, 255));
    vw_poly(g, pink, {PointF(1290, 1180), PointF(2000, 720), PointF(2000, 1180)});
    vw_halftone(g, 1500, 1010, 520, 160, 14, -33, rgba(255, 255, 255, 110));
    {  // hazard stripes on the pink
        GraphicsState st = g.Save();
        g.TranslateTransform(1660, 1000);
        g.RotateTransform(-33);
        SolidBrush k(alpha(ink, 210));
        for (int i = 0; i < 8; i++) g.FillRectangle(&k, RectF(i * 26.0f, 0, 12, 46));
        g.Restore(st);
    }
    // left edge strip
    vw_poly(g, yellow, {PointF(-20, 600), PointF(40, 560), PointF(40, 1100), PointF(-20, 1100)});
    vw_checker(g, 40, 560, 600, 14, 1, 90, ink, rgba(255, 255, 255));
    // confetti: triangles, rings, crosses (fixed pseudo-random layout)
    uint32_t seed = 0x5EED1234u;
    auto rnd = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; };
    const Color cols[5] = {pink, cyan, yellow, orange, violet};
    for (int i = 0; i < 34; i++) {
        float x = rnd() * STAGE_W, y = 160 + rnd() * (STAGE_H - 160);
        float sz = 10 + rnd() * 22, rot = rnd() * 360;
        int kind = (int)(rnd() * 3), c = (int)(rnd() * 5);
        if (kind == 0) vw_tri(g, x, y, sz, rot, cols[c], false);
        else if (kind == 1) vw_tri(g, x, y, sz, rot, cols[c], true);
        else {
            Pen rp(cols[c], 4);
            if (rnd() < 0.5f) g.DrawEllipse(&rp, RectF(x - sz / 2, y - sz / 2, sz, sz));
            else {
                g.DrawLine(&rp, PointF(x - sz / 2, y), PointF(x + sz / 2, y));
                g.DrawLine(&rp, PointF(x, y - sz / 2), PointF(x, y + sz / 2));
            }
        }
    }
}

static void bg_eg(Graphics& g) {
    SolidBrush base(rgba(27, 32, 37));
    g.FillRectangle(&base, RectF(-200, -200, STAGE_W + 400, STAGE_H + 400));
    PointF plate[4] = {PointF(-180, STAGE_H + 240), PointF(640, STAGE_H + 240), PointF(1000, STAGE_H - 390), PointF(180, STAGE_H - 390)};
    LinearGradientBrush pb(PointF(0, STAGE_H - 390), PointF(600, STAGE_H + 240), rgba(230, 233, 236, 95), rgba(138, 145, 153, 90));
    g.FillPolygon(&pb, plate, 4);
    PointF tube[4] = {PointF(0, 225), PointF(45, 225), PointF(84, 264), PointF(84, 1050)};
    PointF tube2[4] = {PointF(STAGE_W, 600), PointF(STAGE_W - 45, 600), PointF(STAGE_W - 82, 637), PointF(STAGE_W - 82, STAGE_H)};
    Pen glow(alpha(LIME, 70), 16), core(LIME, 6);
    glow.SetLineJoin(LineJoinRound);
    core.SetLineJoin(LineJoinRound);
    g.DrawLines(&glow, tube, 4);
    g.DrawLines(&core, tube, 4);
    g.DrawLines(&glow, tube2, 4);
    g.DrawLines(&core, tube2, 4);
}

static void bg_nabla(Graphics& g) {
    Pen line(alpha(LATTICE, 60), 2.0f);
    const float tw = 240, th = 208;
    for (int row = -1; row < 7; row++) {
        float y = 120 + row * th;
        g.DrawLine(&line, PointF(-100, y), PointF(STAGE_W + 100, y));
        for (int col = -2; col < 12; col++) {
            float x = col * tw + (row % 2 ? tw / 2 : 0);
            g.DrawLine(&line, PointF(x, y), PointF(x + tw / 2, y + th));
            g.DrawLine(&line, PointF(x + tw, y), PointF(x + tw / 2, y + th));
        }
    }
    radial(g, 260, 860, 380, alpha(GLOW_L, 44));
    radial(g, 1650, 860, 380, alpha(GLOW_R, 44));
    radial(g, 960, 300, 520, alpha(GLOW_C, 32));
    Pen frame(alpha(LIME, 160), 5);
    g.DrawLine(&frame, PointF(22, 140), PointF(60, 320));
    g.DrawLine(&frame, PointF(60, 320), PointF(60, 760));
    g.DrawLine(&frame, PointF(STAGE_W - 22, 140), PointF(STAGE_W - 60, 320));
    g.DrawLine(&frame, PointF(STAGE_W - 60, 320), PointF(STAGE_W - 60, 760));
}

static void skin_background(Graphics& g) {
    switch (SK) {
        case SK_BOOTH: bg_booth(g); break;
        case SK_II: bg_ii(g); break;
        case SK_GW: bg_gw(g); break;
        case SK_HH: bg_hh(g); break;
        case SK_VW: bg_vw(g); break;
        case SK_EG: bg_eg(g); break;
        default: bg_nabla(g); break;
    }
}
