#include "widget.h"
#include "draw.h"
#include <algorithm>
#include <cmath>

namespace ui {

// MD3 字号快捷
static const DWORD BOLD = DWRITE_FONT_WEIGHT_BOLD;
static const DWORD MED  = DWRITE_FONT_WEIGHT_SEMI_BOLD;
static const DWORD REG  = DWRITE_FONT_WEIGHT_NORMAL;

static uint32_t Blend(uint32_t a, uint32_t b, float t) {
    auto ch = [&](int sh) {
        float x = (float)((a >> sh) & 0xFF), y = (float)((b >> sh) & 0xFF);
        return (uint32_t)std::lround(x + (y - x) * t) & 0xFF;
    };
    return (ch(16) << 16) | (ch(8) << 8) | ch(0);
}

bool Button(UICtx& c, int id, FRect r, const std::wstring& label, BtnStyle st,
            unsigned glyph, bool enabled, bool focus) {
    const auto& p = *c.pal;
    bool hover = enabled && c.Hover(id);
    bool press = enabled && c.Pressed(id);
    c.Add(id, r, HitKind::Button, enabled);

    uint32_t bg = 0, fg = 0, border = 0;
    switch (st) {
    case BtnStyle::Filled:   bg = p.primary; fg = p.onPrimary; break;
    case BtnStyle::Tonal:    bg = p.primaryContainer; fg = p.onPrimaryContainer; break;
    case BtnStyle::Outlined: bg = 0; fg = p.primary; border = p.outline; break;
    case BtnStyle::Text:     bg = 0; fg = p.primary; break;
    case BtnStyle::Danger:   bg = p.errorContainer; fg = p.error; break;
    }
    if (!enabled) { bg = p.surfaceVariant; fg = p.onSurfaceMuted; border = p.outlineVariant; }
    else if (press) {
        if (st == BtnStyle::Filled) bg = Blend(bg, 0x000000, .18f);
        else if (bg) bg = Blend(bg, p.primary, .18f);
    } else if (hover) {
        if (st == BtnStyle::Filled) bg = Blend(bg, 0xFFFFFF, .10f);
        else if (bg) bg = Blend(bg, p.primary, .10f);
    }
    bool hasLabel = !label.empty();
    float rad = H(r) >= 36.f ? H(r) * .5f : md3::R_S;

    if (bg) g_draw.FillRound(D(r), rad, bg);
    if (border) g_draw.StrokeRound(D(r), rad, border, 1.f);
    if (!bg && !border && (hover || press)) {
        g_draw.FillRound(D(r), rad, p.onSurface, hover && !press ? .06f : .10f);
    }

    // 内容居中: 无图标 -> 整个矩形居中; 有图标 -> 图标+文字组合居中
    if (!glyph) {
        if (hasLabel)
            g_draw.Text(label, r, md3::fs::LabelLg, fg, MED, 1, true, 1.f, false, true);
    } else {
        float iconSz = 15.f;
        float gap = hasLabel ? 6.f : 0.f;
        float tw = hasLabel ? g_draw.MeasureText(label, md3::fs::LabelLg, MED) : 0.f;
        float total = iconSz + gap + tw;
        float x = CX(r) - total * .5f;
        g_draw.Icon(glyph, RectXY(x, r.t, iconSz, H(r)), iconSz, fg, 1.f, 0);
        if (hasLabel)
            g_draw.Text(label, RectXY(x + iconSz + gap, r.t, tw + 3.f, H(r)),
                        md3::fs::LabelLg, fg, MED, 0, true, 1.f, false, true);
    }
    if (focus && enabled) g_draw.StrokeRound(D(Inset(r, -2.f)), rad + 2.f, p.primary, 2.f);
    return false;
}

bool IconButton(UICtx& c, int id, FRect r, unsigned glyph, const std::wstring& tip, bool enabled) {
    const auto& p = *c.pal;
    bool hover = enabled && c.Hover(id);
    bool press = enabled && c.Pressed(id);
    c.Add(id, r, HitKind::Button, enabled);
    if (hover || press) {
        float rad = std::min(W(r), H(r)) * .5f;
        g_draw.FillRound(D(r), rad, p.onSurface, press ? .12f : .07f);
    }
    uint32_t fg = enabled ? p.onSurfaceVariant : p.onSurfaceMuted;
    g_draw.Icon(glyph, r, std::min(W(r), H(r)) * .55f, fg);
    return false;
}

void Card(UICtx& c, FRect r, bool elevated, float radius) {
    const auto& p = *c.pal;
    if (elevated) {
        // 柔和阴影(叠两层低透明度圆角)
        g_draw.FillRound(D(RectXY(r.l, r.t + 3.f, W(r), H(r))), radius, 0x000000, .045f);
        g_draw.FillRound(D(RectXY(r.l, r.t + 1.f, W(r), H(r))), radius, 0x000000, .05f);
    }
    g_draw.FillRound(D(r), radius, p.surface);
    g_draw.StrokeRound(D(r), radius, p.outlineVariant, 1.f);
}

void CardHeader(UICtx& c, FRect cardR, const std::wstring& title,
                const std::wstring& trailing, unsigned iconGlyph) {
    const auto& p = *c.pal;
    float x = cardR.l + 20.f;
    float y = cardR.t + 14.f;
    if (iconGlyph) {
        g_draw.Icon(iconGlyph, RectXY(x, y, 18.f, 18.f), 15.f, p.primary, 1.f, 0);
        x += 24.f;
    }
    float tw = g_draw.MeasureText(title, md3::fs::TitleSm, MED);
    g_draw.Text(title, RectXY(x, y, tw + 8.f, 20.f), md3::fs::TitleSm, p.onSurface, MED, 0, true);
    if (!trailing.empty()) {
        g_draw.Text(trailing, RectXY(cardR.l + 20.f, cardR.b - 34.f, W(cardR) - 40.f, 20.f),
                    md3::fs::LabelMd, p.onSurfaceMuted, REG, 0, true);
    }
}

void StatCard(UICtx& c, FRect r, const std::wstring& label, const std::wstring& value,
              const std::wstring& sub, unsigned glyph, uint32_t accent) {
    const auto& p = *c.pal;
    Card(c, r, true, md3::R_L);
    // 左侧 accent 竖条
    g_draw.FillRound(D(RectXY(r.l, r.t + 14.f, 4.f, H(r) - 28.f)), 2.f, accent);
    float x = r.l + 20.f;
    g_draw.Text(label, RectXY(x, r.t + 14.f, W(r) - 40.f, 18.f), md3::fs::LabelMd,
                p.onSurfaceVariant, REG, 0, true);
    g_draw.Text(value, RectXY(x, r.t + 36.f, W(r) - 40.f, 40.f), md3::fs::HeadlineSm,
                p.onSurface, BOLD, 0, true);
    if (!sub.empty()) {
        g_draw.Text(sub, RectXY(x, r.t + 78.f, W(r) - 40.f, 18.f), md3::fs::LabelMd,
                    p.onSurfaceMuted, REG, 0, true);
    }
    if (glyph) {
        float bx = r.r - 44.f;
        g_draw.FillRound(D(RectXY(bx, r.t + 16.f, 30.f, 30.f)), 15.f, accent, .12f);
        g_draw.Icon(glyph, RectXY(bx, r.t + 16.f, 30.f, 30.f), 15.f, accent);
    }
}

void Badge(UICtx& c, FRect r, const std::wstring& text, uint32_t bg, uint32_t fg) {
    g_draw.FillRound(D(r), H(r) * .5f, bg);
    g_draw.Text(text, r, md3::fs::LabelSm, fg, MED, 1, true);
}

bool TextField(UICtx& c, int id, FRect r, const std::wstring& label, std::wstring& value,
               bool password, const std::wstring& hint, bool focused) {
    const auto& p = *c.pal;
    bool hover = c.Hover(id);
    c.Add(id, r, HitKind::Field);
    g_draw.FillRound(D(r), md3::R_S, p.surface);
    g_draw.StrokeRound(D(r), md3::R_S, focused ? p.primary : (hover ? p.onSurfaceVariant : p.outline),
                       focused ? 2.f : 1.f);
    // 浮动标签
    float lx = r.l + 14.f;
    float lsz = focused || !value.empty() ? md3::fs::LabelSm : md3::fs::BodyMd;
    D2D1_RECT_F lb = focused || !value.empty()
        ? D2D1::RectF(lx - 4.f, r.t - 7.f, r.r - 10.f, r.t + 14.f)
        : D2D1::RectF(lx, r.t, r.r - 10.f, r.b);
    if (focused || !value.empty()) {
        // 遮挡框(让标签"浮"在边框上)
        float tw = g_draw.MeasureText(label, lsz, REG) + 10.f;
        g_draw.FillRound(D2D1::RectF(lx - 5.f, r.t - 8.f, lx - 5.f + tw, r.t + 8.f),
                         md3::R_XS, p.surface);
    }
    g_draw.Text(label, lb, lsz, focused ? p.primary : p.onSurfaceMuted, REG, 0, true);
    // 值
    std::wstring shown = password ? std::wstring(value.size(), L'\u2022') : value;
    if (shown.empty() && !focused && !hint.empty()) shown = hint;
    uint32_t vfg = value.empty() && !focused ? p.onSurfaceMuted : p.onSurface;
    D2D1_RECT_F vb = focused || !value.empty()
        ? D2D1::RectF(lx, r.t + 14.f, r.r - 14.f, r.b - 4.f)
        : D2D1::RectF(lx, r.t + 6.f, r.r - 14.f, r.b - 4.f);
    g_draw.Text(shown, vb, md3::fs::BodyMd, vfg, REG, 0, true, 1.f, false, true);
    // 光标
    if (focused) {
        float cx = lx + g_draw.MeasureText(password ? std::wstring(value.size(), L'\u2022') : value,
                                           md3::fs::BodyMd, REG) + 1.f;
        g_draw.Line(cx, r.t + 16.f, cx, r.b - 10.f, p.primary, 2.f);
    }
    return hover;
}

bool Select(UICtx& c, int id, FRect r, const std::wstring& label,
            const std::vector<std::wstring>& opts, int& sel, bool enabled) {
    const auto& p = *c.pal;
    bool hover = enabled && c.Hover(id);
    c.Add(id, r, HitKind::Button, enabled);
    g_draw.FillRound(D(r), md3::R_S, p.surface);
    g_draw.StrokeRound(D(r), md3::R_S, hover ? p.onSurfaceVariant : p.outline, 1.f);
    float lx = r.l + 14.f;
    float lsz = md3::fs::LabelSm;
    float tw = g_draw.MeasureText(label, lsz, REG) + 10.f;
    g_draw.FillRound(D2D1::RectF(lx - 5.f, r.t - 8.f, lx - 5.f + tw, r.t + 8.f), md3::R_XS, p.surface);
    g_draw.Text(label, D2D1::RectF(lx - 4.f, r.t - 7.f, r.r - 10.f, r.t + 14.f), lsz,
                p.onSurfaceMuted, REG, 0, true);
    std::wstring cur = (sel >= 0 && sel < (int)opts.size()) ? opts[sel] : L"—";
    g_draw.Text(cur, D2D1::RectF(lx, r.t + 14.f, r.r - 34.f, r.b - 4.f), md3::fs::BodyMd,
                enabled ? p.onSurface : p.onSurfaceMuted, REG, 0, true, 1.f, false, true);
    g_draw.Icon(0xE70D, RectXY(r.r - 30.f, r.t + 16.f, 18.f, H(r) - 20.f), 11.f, p.onSurfaceMuted);
    return false;
}

bool Check(UICtx& c, int id, FRect r, const std::wstring& label, bool& val) {
    const auto& p = *c.pal;
    bool hover = c.Hover(id);
    c.Add(id, r, HitKind::Button);
    float bs = 18.f;
    FRect box = RectXY(r.l, MidY(r) - bs * .5f, bs, bs);
    if (val) {
        g_draw.FillRound(D(box), md3::R_XS, p.primary);
        g_draw.Icon(0xE73E, box, 12.f, p.onPrimary);
    } else {
        g_draw.StrokeRound(D(box), md3::R_XS, hover ? p.primary : p.outline, 2.f);
    }
    g_draw.Text(label, RectXY(box.r + 10.f, r.t, W(r) - bs - 10.f, H(r)), md3::fs::BodyMd,
                p.onSurface, REG, 0, true, 1.f, false, true);
    return false;
}

bool Tabs(UICtx& c, int idBase, FRect r, const std::vector<std::wstring>& items,
          int& sel, float itemW) {
    const auto& p = *c.pal;
    bool changed = false;
    if (itemW <= 0) {
        float maxw = 0;
        for (auto& s : items) maxw = std::max(maxw, g_draw.MeasureText(s, md3::fs::LabelLg, MED));
        itemW = maxw + 40.f;
    }
    float x = r.l;
    for (int i = 0; i < (int)items.size(); ++i) {
        int id = idBase + i;
        FRect tr = RectXY(x, r.t, itemW, H(r));
        bool hover = c.Hover(id);
        c.Add(id, tr, HitKind::Tab, true, i);
        bool on = (sel == i);
        if (on) {
            g_draw.FillRound(D(RectXY(tr.l + 6.f, tr.b - 3.f, itemW - 12.f, 3.f)), 1.5f, p.primary);
        } else if (hover) {
            g_draw.FillRound(D(Inset(tr, 4.f, 6.f)), md3::R_S, p.onSurface, .05f);
        }
        g_draw.Text(items[i], tr, md3::fs::LabelLg, on ? p.primary : p.onSurfaceVariant,
                    on ? BOLD : REG, 1, true);
        x += itemW;
    }
    return changed;
}

int Table(UICtx& c, int idBase, FRect r, const std::vector<Column>& cols,
          const std::vector<std::vector<std::wstring>>& rows,
          const std::vector<uint32_t>& rowAccent, int& scrollY, int& selRow,
          bool& dblClick, float rowH) {
    const auto& p = *c.pal;
    int clicked = -1;
    float headH = 38.f;
    FRect head = RectXY(r.l, r.t, W(r), headH);
    g_draw.FillRoundTop(D(head), md3::R_S, p.surfaceContainer);
    float totalW = 0;
    for (auto& col : cols) totalW += col.w;
    float sx = r.l + 14.f;
    for (auto& col : cols) {
        g_draw.Text(col.title, RectXY(sx, head.t, col.w - 8.f, headH), md3::fs::LabelMd,
                    p.onSurfaceVariant, MED, col.align, true, 1.f, false, true);
        sx += col.w;
    }

    FRect body = RectXY(r.l, r.t + headH, W(r), H(r) - headH);
    int visible = std::max(1, (int)(H(body) / rowH));
    int maxScroll = std::max(0, (int)rows.size() - visible);
    scrollY = std::max(0, std::min(scrollY, maxScroll));
    if (c.Hover(idBase) && c.ptr.wheel != 0.f) {
        scrollY = std::max(0, std::min(maxScroll, scrollY - (int)std::lround(c.ptr.wheel * 3.f)));
    }
    c.Add(idBase, body, HitKind::Scroll);

    g_draw.PushClip(D(body));
    float y = body.t - 0.f;
    for (int i = scrollY; i < (int)rows.size() && y < body.b; ++i, y += rowH) {
        FRect rr = RectXY(body.l, y, W(body), rowH);
        if (y + rowH < body.t) continue;
        int rid = idBase + 1 + i;
        bool hover = c.Hover(rid);
        c.Add(rid, rr, HitKind::Row, true, i);
        if (i == selRow) g_draw.FillRound(D(Inset(rr, 2.f, 1.f)), md3::R_XS, p.primaryContainer, .55f);
        else if (hover) g_draw.FillRound(D(Inset(rr, 2.f, 1.f)), md3::R_XS, p.onSurface, .045f);
        g_draw.Line(rr.l + 12.f, rr.b, rr.r - 12.f, rr.b, p.outlineVariant, 1.f);
        float cx2 = rr.l + 14.f;
        for (size_t ci = 0; ci < cols.size(); ++ci) {
            const std::wstring v = ci < rows[i].size() ? rows[i][ci] : L"";
            uint32_t fg = p.onSurface;
            DWORD wt = REG;
            if (ci == 0) { wt = MED; }
            if (!rowAccent.empty() && ci < rowAccent.size() && rowAccent[ci] && !v.empty()) {
                fg = rowAccent[ci];
            }
            g_draw.Text(v, RectXY(cx2, rr.t, cols[ci].w - 8.f, rowH), md3::fs::BodyMd, fg, wt,
                        cols[ci].align, true, 1.f, false, true);
            cx2 += cols[ci].w;
        }
        if (hover && c.ptr.pressedId == rid) { clicked = i; }
    }
    g_draw.PopClip();

    // 滚动条
    if (maxScroll > 0 && rows.size() > 0) {
        float trackH = H(body) - 8.f;
        float thumbH = std::max(28.f, trackH * visible / (float)rows.size());
        float t = scrollY / (float)maxScroll;
        float ty = body.t + 4.f + (trackH - thumbH) * t;
        g_draw.FillRound(D(RectXY(body.r - 8.f, ty, 5.f, thumbH)), 2.5f, p.onSurface, .18f);
    }
    // 双击检测由外部(App)通过 pressedId 时间差判定, 这里只回传单击
    dblClick = false;
    return clicked;
}

void ScrollBar(UICtx& c, int id, FRect track, int contentH, int viewH, int& scrollY) {
    const auto& p = *c.pal;
    if (contentH <= viewH) { scrollY = 0; return; }
    int maxScroll = contentH - viewH;
    scrollY = std::max(0, std::min(scrollY, maxScroll));
    float thumbH = std::max(36.f, H(track) * viewH / (float)contentH);
    float t = scrollY / (float)maxScroll;
    float ty = track.t + (H(track) - thumbH) * t;
    g_draw.FillRound(D(RectXY(track.l, track.t, W(track), H(track))), W(track) * .5f, p.onSurface, .06f);
    g_draw.FillRound(D(RectXY(track.l, ty, W(track), thumbH)), W(track) * .5f, p.onSurface, .26f);
    c.Add(id, track, HitKind::Scroll);
    if (c.Hover(id) && c.ptr.wheel != 0.f)
        scrollY = std::max(0, std::min(maxScroll, scrollY - (int)std::lround(c.ptr.wheel * 2.f)));
}

void LineChart(UICtx& c, FRect r, const std::vector<float>& vals,
               const std::vector<std::wstring>& labels, uint32_t lineColor) {
    const auto& p = *c.pal;
    if (r.r - r.l < 60.f || r.b - r.t < 60.f) return;
    float pl = 52.f, pr = 18.f, pt = 16.f, pb = 30.f;
    FRect plot = RectXY(r.l + pl, r.t + pt, W(r) - pl - pr, H(r) - pt - pb);
    float vmax = 0.f;
    for (float v : vals) vmax = std::max(vmax, v);
    if (vmax <= 0.f) vmax = 1.f;
    // 网格 + Y 轴
    for (int k = 0; k <= 4; ++k) {
        float yy = plot.t + (H(plot)) * k / 4.f;
        g_draw.Line(plot.l, yy, plot.r, yy, p.outlineVariant, 1.f);
        wchar_t buf[32];
        swprintf_s(buf, L"%.0f", vmax * (1.f - k / 4.f));
        g_draw.Text(buf, RectXY(r.l, yy - 9.f, pl - 10.f, 18.f), md3::fs::LabelSm,
                    p.onSurfaceMuted, REG, 2, true);
    }
    if (vals.empty()) return;
    int n = (int)vals.size();
    std::vector<D2D1_POINT_2F> pts(n);
    for (int i = 0; i < n; ++i) {
        float xx = plot.l + (n > 1 ? (W(plot) * i / (float)(n - 1)) : W(plot) * .5f);
        float yy = plot.b - H(plot) * (vals[i] / vmax);
        pts[i] = D2D1::Point2F(xx, yy);
    }
    // 面积填充(多边形) + 折线
    if (n > 1) {
        std::vector<D2D1_POINT_2F> poly;
        poly.push_back(D2D1::Point2F(pts[0].x, plot.b));
        for (auto& pt : pts) poly.push_back(pt);
        poly.push_back(D2D1::Point2F(pts[n - 1].x, plot.b));
        g_draw.FillPolygon(poly, lineColor, .13f);
        for (int i = 1; i < n; ++i)
            g_draw.Line(pts[i - 1].x, pts[i - 1].y, pts[i].x, pts[i].y, lineColor, 2.4f);
    }
    // 点 + 标签
    for (int i = 0; i < n; ++i) {
        g_draw.FillCircle(pts[i].x, pts[i].y, 4.f, p.surface);
        g_draw.FillCircle(pts[i].x, pts[i].y, 3.f, lineColor);
        if (i < (int)labels.size())
            g_draw.Text(labels[i], RectXY(pts[i].x - 26.f, plot.b + 6.f, 52.f, 18.f),
                        md3::fs::LabelSm, p.onSurfaceMuted, REG, 1, true, 1.f, false, true);
        wchar_t vb[24];
        swprintf_s(vb, L"%.0f", vals[i]);
        g_draw.Text(vb, RectXY(pts[i].x - 26.f, pts[i].y - 22.f, 52.f, 16.f),
                    md3::fs::LabelSm, p.onSurface, MED, 1, true);
    }
}

void Progress(UICtx& c, FRect r, float pct, uint32_t color) {
    const auto& p = *c.pal;
    pct = std::max(0.f, std::min(1.f, pct));
    g_draw.FillRound(D(r), H(r) * .5f, p.surfaceVariant);
    if (pct > 0.f) {
        g_draw.FillRound(D(RectXY(r.l, r.t, std::max(4.f, W(r) * pct), H(r))), H(r) * .5f, color);
    }
}

void Divider(UICtx& c, FRect r) {
    g_draw.Line(r.l, MidY(r), r.r, MidY(r), c.pal->outlineVariant, 1.f);
}

} // namespace ui
