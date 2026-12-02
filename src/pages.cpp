#include "app.h"
#include "draw.h"
#include <algorithm>
#include <cmath>
#include <sstream>

static inline std::wstring WS(const wchar_t* s) { return std::wstring(s ? s : L""); }

// ===== Web 版通用构件 =====
// h2(18px) + .sub(12px), 返回内容起始 y
static float H2Sub(App& a, FRect body, const wchar_t* title, const wchar_t* sub) {
    const auto& p = a.pal;
    float y = body.t + 18.f;
    g_draw.Text(title, RectXY(body.l, y, 600.f, 26.f), md3::H2Font,
                p.onSurface, DWRITE_FONT_WEIGHT_BOLD, 0, true);
    y += 28.f;
    g_draw.Text(sub, RectXY(body.l, y, 700.f, 18.f), md3::SubFont,
                p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    return y + 26.f;   // .sub margin-bottom 12
}

// .card: radius 8, border 1px, padding 12x14
static void WebCard(App& a, FRect r) {
    g_draw.FillRound(D(r), md3::CardR, a.pal.surface);
    g_draw.StrokeRound(D(r), md3::CardR, a.pal.outlineVariant, 1.f);
}
// .card h3(12px sub) + .big(26px) + sub(11px)
static void WebStatCard(App& a, FRect r, const wchar_t* label, const std::wstring& val,
                        const std::wstring& sub, uint32_t valColor) {
    const auto& p = a.pal;
    WebCard(a, r);
    float x = r.l + md3::CardPadX;
    float y = r.t + md3::CardPadY;
    g_draw.Text(label, RectXY(x, y, W(r) - 28.f, 18.f), md3::CardH3,
                p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    y += 20.f;
    g_draw.Text(val, RectXY(x, y, W(r) - 28.f, 34.f), md3::BigFont,
                valColor, DWRITE_FONT_WEIGHT_BOLD, 0, true);
    y += 36.f;
    if (!sub.empty())
        g_draw.Text(sub, RectXY(x, y, W(r) - 28.f, 18.f), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
}
// .panel: radius 8, padding 14x16, margin-bottom 12
static void WebPanel(App& a, FRect r, const wchar_t* title = nullptr) {
    g_draw.FillRound(D(r), md3::CardR, a.pal.surface);
    g_draw.StrokeRound(D(r), md3::CardR, a.pal.outlineVariant, 1.f);
    if (title)
        g_draw.Text(title, RectXY(r.l + md3::PanelPadX, r.t + md3::PanelPadY, W(r) - 32.f, 18.f),
                    13.f, a.pal.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
}
// .grid: minmax(200,1fr) gap 10 — 计算每张卡宽度
static float GridCardW(float availW, int n, float minW = 200.f) {
    float w = (availW - md3::GridGap * (n - 1)) / n;
    return w < minW ? minW : w;
}

// ===== Navigation Rail (216px, Web 版风格) =====
void App::PaintRail(FRect area) {
    const auto& p = pal;
    g_draw.FillRect(D(area), p.surface);
    g_draw.Line(area.r - 1.f, area.t, area.r - 1.f, area.b, p.outlineVariant, 1.f);
    FRect brand = RectXY(area.l, area.t, W(area), md3::BrandH);
    g_draw.Text(L"MC 开发者工作台", RectXY(brand.l + 18.f, brand.t + 18.f, W(brand) - 36.f, 24.f),
                md3::fs::TitleMd, p.onSurface, DWRITE_FONT_WEIGHT_BOLD, 0, true);
    g_draw.Text(L"网易开发者后台 · 业务控制台", RectXY(brand.l + 18.f, brand.t + 41.f, W(brand) - 36.f, 18.f),
                md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    float dx = brand.l + 18.f;
    const uint32_t dots[4] = { 0x4285F4, 0xEA4335, 0xFBBC04, 0x34A853 };
    for (int i = 0; i < 4; ++i) { g_draw.FillCircle(dx + 4.f, brand.t + 68.f, 4.f, dots[i]); dx += 12.f; }
    g_draw.Line(area.l, brand.b - 1.f, area.r - 1.f, brand.b - 1.f, p.outlineVariant, 1.f);
    float y = brand.b + 6.f;
    for (int i = 0; i < kPageCount; ++i) {
        int id = 100 + i;
        FRect r = RectXY(area.l, y, W(area), md3::NavItemH);
        bool on = ((int)page == i);
        bool hover = ui.Hover(id);
        ui.Add(id, r, HitKind::Button);
        if (on) {
            g_draw.FillRect(D(r), p.primaryContainer, .72f);
            g_draw.FillRect(D(RectXY(r.l, r.t, 3.f, H(r))), p.primary);
        } else if (hover) g_draw.FillRect(D(r), p.onSurface, .045f);
        float ix = r.l + 20.f;
        g_draw.Icon(kNav[i].glyph, RectXY(ix, r.t + (H(r) - 18.f) * .5f, 18.f, 18.f), 17.f,
                    on ? p.primary : p.onSurfaceVariant, 1.f, 0);
        g_draw.Text(kNav[i].label, RectXY(ix + 28.f, r.t, W(r) - 60.f, H(r)),
                    md3::fs::LabelLg, on ? p.primary : p.onSurfaceVariant,
                    on ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        Act(id, [this, i] { page = (Page)i; });
        y += md3::NavItemH;
    }
    float by = area.b - 44.f;
    g_draw.Line(area.l, by, area.r - 1.f, by, p.outlineVariant, 1.f);
    g_draw.Text(L"C++ 原生 · Direct2D · 无 Web", RectXY(area.l + 18.f, by, W(area) - 36.f, 44.f),
                md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
}

// ===== AppBar (52px, 固定标题 + 右侧状态) =====
void App::PaintAppBar(FRect area) {
    const auto& p = pal;
    g_draw.FillRect(D(area), p.surface);
    g_draw.Line(area.l, area.b - 1.f, area.r, area.b - 1.f, p.outlineVariant, 1.f);
    g_draw.Text(L"MC 开发者工作台", RectXY(area.l + md3::Pad, area.t, 200.f, H(area)),
                15.f, p.onSurface, DWRITE_FONT_WEIGHT_BOLD, 0, true);
    g_draw.Text(L"网易开发者后台 · 资源 / 收入 / 上传",
                RectXY(area.l + md3::Pad + 172.f, area.t, 320.f, H(area)),
                md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    float rx = area.r - md3::Pad;
    FRect rr = RectXY(rx - 36.f, area.t + (H(area) - 36.f) * .5f, 36.f, 36.f);
    ui::IconButton(ui, 190, rr, 0xE72C);
    Act(190, [this] { RefreshItems(); RefreshIncome(); RefreshLogs(); Toast(L"已刷新"); });
    rx -= 44.f;
    bool hasCookie = !conf.cookie.empty();
    std::wstring cs = hasCookie ? L"已配置" : L"未配置";
    float cw = g_draw.MeasureText(cs, md3::fs::LabelSm, 600) + 44.f;
    FRect chip = RectXY(rx - cw, area.t + (H(area) - 26.f) * .5f, cw, 26.f);
    g_draw.FillRound(D(chip), 13.f, hasCookie ? p.tertiaryContainer : p.errorContainer);
    g_draw.FillCircle(chip.l + 12.f, MidY(chip), 3.5f, hasCookie ? p.tertiary : p.error);
    g_draw.Text(cs, RectXY(chip.l + 21.f, chip.t, cw - 26.f, H(chip)), md3::fs::LabelSm,
                hasCookie ? p.tertiary : p.error, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    rx -= (cw + 10.f);
    if (!items.empty()) {
        std::wstring s = std::to_wstring(itemTotal) + L" 个资源";
        float tw = g_draw.MeasureText(s, md3::fs::LabelSm, 400) + 8.f;
        g_draw.Text(s, RectXY(rx - tw, area.t, tw, H(area)), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 2, true);
    }
}

void App::PaintStatus(FRect area) {
    const auto& p = pal;
    g_draw.FillRect(D(area), p.surface);
    g_draw.Line(area.l, area.t, area.r, area.t, p.outlineVariant, 1.f);
    g_draw.FillCircle(area.l + 20.f, MidY(area), 3.5f, statusColor);
    g_draw.Text(statusText, RectXY(area.l + 32.f, area.t, W(area) - 260.f, H(area)),
                md3::fs::LabelMd, p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
    if (busy) ui::Progress(ui, RectXY(area.r - 200.f, MidY(area) - 2.f, 140.f, 4.f), progress, p.primary);
    SYSTEMTIME st{}; GetLocalTime(&st);
    wchar_t buf[64];
    swprintf_s(buf, L"%04d-%02d-%02d %02d:%02d:%02d",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    g_draw.Text(buf, RectXY(area.r - 210.f, area.t, 190.f, H(area)), md3::fs::LabelSm,
                p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 2, true);
}
// ===== 总览 (对齐 Web 版: 5 card grid + 2 panel) =====
void App::PaintOverview(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"总览", L"后台资源、审核状态、最近上传一屏掌握");
    float availW = W(body);

    int passed = 0, review = 0;
    for (auto& it : items) { if (it.passed) passed++; if (Widen(it.statusCn).find(L"审") != std::wstring::npos) review++; }

    // ---- .grid 5 卡 ----
    float cw = GridCardW(availW, 5, 200.f);
    float ch = 108.f;
    auto money = [this](double v) { char b[40]; snprintf(b, sizeof(b), "%.2f", v); return Widen(b); };
    FRect c1 = RectXY(body.l, y, cw, ch);
    WebStatCard(*this, c1, L"后台资源总数", std::to_wstring(itemTotal), L"", p.onSurface);
    // 状态标签行
    {
        float tx = c1.l + md3::CardPadX, ty = c1.t + 74.f;
        std::vector<std::pair<std::wstring,int>> sts;
        for (auto& it : items) {
            std::wstring k = Widen(it.statusCn);
            bool found = false;
            for (auto& s : sts) if (s.first == k) { s.second++; found = true; break; }
            if (!found) sts.push_back({k, 1});
        }
        for (auto& s : sts) {
            float tw = g_draw.MeasureText(s.first + L" " + std::to_wstring(s.second), md3::fs::LabelSm, 500) + 16.f;
            if (tx + tw > c1.r - 10.f) break;
            g_draw.FillRound(D(RectXY(tx, ty, tw, 20.f)), 10.f, p.surfaceVariant);
            g_draw.Text(s.first + L" " + std::to_wstring(s.second), RectXY(tx, ty, tw, 20.f),
                        md3::fs::LabelSm, p.onSurfaceVariant, DWRITE_FONT_WEIGHT_MEDIUM, 1, true);
            tx += tw + 4.f;
        }
    }
    WebStatCard(*this, RectXY(body.l + cw + md3::GridGap, y, cw, ch), L"审核中",
                std::to_wstring(review), L"已上架/通过 " + std::to_wstring(passed), p.primary);
    WebStatCard(*this, RectXY(body.l + (cw + md3::GridGap) * 2, y, cw, ch), L"本地上传记录",
                std::to_wstring(history.size()), L"本工作台发布", p.onSurface);
    WebStatCard(*this, RectXY(body.l + (cw + md3::GridGap) * 3, y, cw, ch), L"累计收入",
                L"¥" + money(devTotal + wecomTotal), std::to_wstring(incomes.size()) + L" 个月结算", p.onSurface);

    // Cookie 卡(第5张) — 值用徽章
    FRect c5 = RectXY(body.l + (cw + md3::GridGap) * 4, y, cw, ch);
    WebCard(*this, c5);
    g_draw.Text(L"Cookie", RectXY(c5.l + md3::CardPadX, c5.t + md3::CardPadY, W(c5) - 28.f, 18.f),
                md3::CardH3, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    {
        bool has = !conf.cookie.empty();
        std::wstring bt = has ? L"已配置" : L"未配置";
        float bw = g_draw.MeasureText(bt, md3::fs::BodyMd, 600) + 24.f;
        FRect br = RectXY(c5.l + md3::CardPadX, c5.t + 40.f, bw, 26.f);
        g_draw.FillRound(D(br), 13.f, has ? p.tertiaryContainer : p.errorContainer);
        g_draw.Text(bt, br, md3::fs::BodyMd, has ? p.tertiary : p.error, DWRITE_FONT_WEIGHT_SEMI_BOLD, 1, true);
    }
    g_draw.Text(L"用于后台接口鉴权", RectXY(c5.l + md3::CardPadX, c5.t + 74.f, W(c5) - 28.f, 18.f),
                md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);

    y += ch + 14.f;  // .grid margin-bottom 14

    // ---- panel: 最近上传 (表格) ----
    float ph = (std::min)(270.f, body.b - y - 190.f);
    if (ph < 140.f) ph = 140.f;
    FRect hp = RectXY(body.l, y, availW, ph);
    WebPanel(*this, hp);
    g_draw.Text(L"最近上传", RectXY(hp.l + md3::PanelPadX, hp.t + md3::PanelPadY, 200.f, 18.f),
                13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    {
        float bw = g_draw.MeasureText(L"查看全部", md3::fs::LabelMd, 500) + 20.f;
        FRect bb = RectXY(hp.r - md3::PanelPadX - bw, hp.t + md3::PanelPadY - 2.f, bw, 24.f);
        ui::Button(ui, 210, bb, L"查看全部", ui::BtnStyle::Text);
        Act(210, [this] { page = Page::Items; });
    }
    // 表头
    float ty2 = hp.t + 46.f;
    const float colT[3] = { 150.f, 0.f, 140.f };
    g_draw.Text(L"时间", RectXY(hp.l + md3::PanelPadX, ty2, 150.f, 24.f), md3::fs::LabelSm,
                p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    g_draw.Text(L"资源名", RectXY(hp.l + md3::PanelPadX + 150.f, ty2, 200.f, 24.f), md3::fs::LabelSm,
                p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    g_draw.Text(L"itemId", RectXY(hp.r - md3::PanelPadX - 260.f, ty2, 160.f, 24.f), md3::fs::LabelSm,
                p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    g_draw.Text(L"状态", RectXY(hp.r - md3::PanelPadX - 90.f, ty2, 90.f, 24.f), md3::fs::LabelSm,
                p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    g_draw.Line(hp.l + md3::PanelPadX, ty2 + 26.f, hp.r - md3::PanelPadX, ty2 + 26.f, p.outlineVariant, 1.f);
    ty2 += 28.f;
    if (history.empty()) {
        g_draw.Text(L"暂无上传记录", RectXY(hp.l + md3::PanelPadX, ty2, W(hp) - 32.f, 30.f),
                    md3::fs::BodyMd, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    } else {
        int shown = 0;
        for (int i = (int)history.size() - 1; i >= 0 && ty2 < hp.b - 12.f && shown < 5; --i, ++shown) {
            auto& hh = history[i];
            g_draw.Text(Widen(hh.time).substr(5, 11), RectXY(hp.l + md3::PanelPadX, ty2, 150.f, 26.f),
                        md3::fs::BodySm, p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
            g_draw.Text(Widen(hh.resName), RectXY(hp.l + md3::PanelPadX + 150.f, ty2, 300.f, 26.f),
                        md3::fs::BodyMd, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true, 1.f, false, true);
            g_draw.Text(Widen(hh.itemId), RectXY(hp.r - md3::PanelPadX - 260.f, ty2, 160.f, 26.f),
                        md3::fs::BodySm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
            std::wstring st = hh.reviewed ? L"已送审" : L"草稿";
            float sw = g_draw.MeasureText(st, md3::fs::LabelSm, 600) + 16.f;
            FRect sr = RectXY(hp.r - md3::PanelPadX - sw + 10.f, ty2 + 4.f, sw, 18.f);
            g_draw.FillRound(D(sr), 9.f, hh.reviewed ? p.tertiaryContainer : p.surfaceVariant);
            g_draw.Text(st, sr, md3::fs::LabelSm, hh.reviewed ? p.tertiary : p.onSurfaceVariant,
                        DWRITE_FONT_WEIGHT_SEMI_BOLD, 1, true);
            ty2 += 28.f;
        }
    }
    y += ph + md3::PanelGap;

    // ---- panel: 快捷操作 ----
    float qh = body.b - y;
    if (qh < 70.f) return;
    FRect qp = RectXY(body.l, y, availW, qh);
    WebPanel(*this, qp);
    g_draw.Text(L"快捷操作", RectXY(qp.l + md3::PanelPadX, qp.t + md3::PanelPadY, 200.f, 18.f),
                13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    float bx = qp.l + md3::PanelPadX, byy = qp.t + 40.f;
    struct Q { const wchar_t* t; Page pg; unsigned g; };
    Q qs[] = { {L"上传发布", Page::Upload, 0xE898}, {L"收入曲线", Page::Income, 0xE9D2},
               {L"资源列表", Page::Items, 0xE8FD}, {L"一键上架", Page::Publish, 0xE8FB} };
    for (int i = 0; i < 4; ++i) {
        float bw = g_draw.MeasureText(qs[i].t, md3::fs::LabelLg, 600) + 56.f;
        if (bx + bw > qp.r - md3::PanelPadX) { bx = qp.l + md3::PanelPadX; byy += 46.f; }
        if (byy + 36.f > qp.b - 8.f) break;
        int id = 220 + i;
        ui::Button(ui, id, RectXY(bx, byy, bw, 36.f), qs[i].t, ui::BtnStyle::Tonal, qs[i].g);
        Page go = qs[i].pg;
        Act(id, [this, go] { page = go; });
        bx += bw + 8.f;
    }
    {
        float bw = g_draw.MeasureText(L"打开网易后台", md3::fs::LabelLg, 600) + 56.f;
        if (bx + bw > qp.r - md3::PanelPadX) { bx = qp.l + md3::PanelPadX; byy += 46.f; }
        if (byy + 36.f <= qp.b - 8.f) {
            ui::Button(ui, 230, RectXY(bx, byy, bw, 36.f), L"打开网易后台", ui::BtnStyle::Outlined, 0xE8A7);
            Act(230, [] { ShellExecuteW(nullptr, L"open", L"https://mcdev.webapp.163.com/", nullptr, nullptr, SW_SHOWNORMAL); });
        }
    }
}
// ===== 资源列表 (对齐 Web 版: panel{h3[共N条 + 分页 + 按钮] + table 7列}) =====
void App::PaintItems(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"资源列表", L"全量加载 + 本地分页 · 6 位组件码");
    float availW = W(body);
    // 过滤
    std::vector<int> idx;
    std::wstring q = itemsSearch;
    for (int i = 0; i < (int)items.size(); ++i) {
        auto& it = items[i];
        if (itemsFilter == 1 && it.status != "online" && !it.passed) continue;
        if (itemsFilter == 2 && Widen(it.statusCn).find(L"审") == std::wstring::npos) continue;
        if (itemsFilter == 3 && it.status != "init") continue;
        if (itemsFilter == 4 && it.status != "reject") continue;
        if (!q.empty()) {
            std::wstring nm = Widen(it.name), cd = Widen(it.code6);
            if (nm.find(q) == std::wstring::npos && cd.find(q) == std::wstring::npos) continue;
        }
        idx.push_back(i);
    }
    const int PG = 20;
    int pages_ = std::max(1, ((int)idx.size() + PG - 1) / PG);
    if (itemsPage >= pages_) itemsPage = pages_ - 1;
    if (itemsPage < 0) itemsPage = 0;

    FRect pn = RectXY(body.l, y, availW, body.b - y);
    WebPanel(*this, pn);
    // ---- h3 行: 共N条 | 分页 | 一键上架 | 刷新 ----
    float hy = pn.t + md3::PanelPadY;
    g_draw.Text(L"共 " + std::to_wstring(idx.size()) + L" 条",
                RectXY(pn.l + md3::PanelPadX, hy, 140.f, 22.f), 13.f,
                p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    float rx = pn.r - md3::PanelPadX;
    // 刷新按钮(固定宽, 避免 MeasureText 偏差导致重叠)
    {
        FRect b = RectXY(rx - 72.f, hy - 4.f, 72.f, 30.f);
        ui::Button(ui, 300, b, L"刷新", ui::BtnStyle::Filled, 0xE72C);
        Act(300, [this] { RefreshItems(); Toast(L"正在刷新…"); });
        rx -= 80.f;
    }
    // 一键全部上架
    {
        FRect b = RectXY(rx - 136.f, hy - 4.f, 136.f, 30.f);
        ui::Button(ui, 301, b, L"一键全部上架", ui::BtnStyle::Outlined, 0xE8FB);
        Act(301, [this] { PublishAll(); });
        rx -= 144.f;
    }
    // 分页: 下一页 / 页码 / 上一页
    {
        FRect nb = RectXY(rx - 30.f, hy - 4.f, 30.f, 30.f);
        ui::IconButton(ui, 302, nb, 0xE76C);
        Act(302, [this, pages_] { if (itemsPage + 1 < pages_) { itemsPage++; itemsSel = -1; } });
        rx -= 36.f;
        std::wstring pg = L"第 " + std::to_wstring(itemsPage + 1) + L" / " + std::to_wstring(pages_) + L" 页";
        g_draw.Text(pg, RectXY(rx - 106.f, hy, 106.f, 22.f), md3::fs::LabelMd,
                    p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 2, true);
        rx -= 114.f;
        FRect pb = RectXY(rx - 30.f, hy - 4.f, 30.f, 30.f);
        ui::IconButton(ui, 303, pb, 0xE76B);
        Act(303, [this] { if (itemsPage > 0) { itemsPage--; itemsSel = -1; } });
        rx -= 38.f;
    }
    // 搜索框
    {
        FRect sb = RectXY(rx - 200.f, hy - 5.f, 200.f, 32.f);
        ui::TextField(ui, 304, sb, L"搜索名称/组件码", itemsSearch);
        Act(304, [this] { focus = &itemsSearch; focusId = 304; });
        rx -= 208.f;
    }
    // 筛选胶囊
    {
        const wchar_t* fs[] = { L"全部", L"已上架", L"审核中", L"草稿", L"驳回" };
        const float fw[5] = { 52.f, 66.f, 66.f, 52.f, 52.f };
        float tx = pn.l + md3::PanelPadX + 96.f;
        for (int i = 0; i < 5; ++i) {
            FRect tb = RectXY(tx, hy - 3.f, fw[i], 26.f);
            bool on = (itemsFilter == i);
            int id = 310 + i;
            ui.Add(id, tb, HitKind::Tab, true, i);
            if (on) {
                g_draw.FillRound(D(tb), 13.f, p.primaryContainer);
                g_draw.Text(fs[i], tb, md3::fs::LabelMd, p.onPrimaryContainer, DWRITE_FONT_WEIGHT_BOLD, 1, true);
            } else {
                if (ui.Hover(id)) g_draw.FillRound(D(tb), 13.f, p.onSurface, .055f);
                g_draw.Text(fs[i], tb, md3::fs::LabelMd, p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 1, true);
            }
            Act(id, [this, i] { itemsFilter = i; itemsPage = 0; });
            tx += fw[i] + 4.f;
        }
    }
    // ---- 表格 (7 列, 对齐 Web 版) ----
    float ty = hy + 34.f;
    const float colW[7] = { 220.f, 110.f, 96.f, 80.f, 126.f, 140.f, 150.f };
    const wchar_t* colT[7] = { L"资源名", L"状态", L"组件码", L"价格", L"创建时间", L"驳回理由", L"操作" };
    float tx = pn.l + md3::PanelPadX;
    for (int i = 0; i < 7; ++i) {
        g_draw.Text(colT[i], RectXY(tx, ty, colW[i] - 6.f, 22.f), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
        tx += colW[i];
    }
    g_draw.Line(pn.l + md3::PanelPadX, ty + 24.f, pn.r - md3::PanelPadX, ty + 24.f, p.outlineVariant, 1.f);
    ty += 28.f;
    float rowH = 36.f;
    int startIdx = itemsPage * PG;
    for (int k = startIdx; k < std::min((int)idx.size(), startIdx + PG); ++k) {
        if (ty + rowH > pn.b - 8.f) break;
        auto& it = items[idx[k]];
        int rid = 330 + (k - startIdx);
        bool hov = ui.Hover(rid);
        ui.Add(rid, RectXY(pn.l + md3::PanelPadX, ty, W(pn) - md3::PanelPadX * 2, rowH), HitKind::Row, true, k);
        if (k == itemsSel) g_draw.FillRound(D(RectXY(pn.l + md3::PanelPadX, ty, W(pn) - md3::PanelPadX * 2, rowH)), 4.f, p.primaryContainer, .5f);
        else if (hov) g_draw.FillRound(D(RectXY(pn.l + md3::PanelPadX, ty, W(pn) - md3::PanelPadX * 2, rowH)), 4.f, p.onSurface, .04f);
        float cx = pn.l + md3::PanelPadX;
        // 资源名(蓝色可点)
        g_draw.Text(Widen(it.name), RectXY(cx, ty, colW[0] - 6.f, rowH), md3::fs::BodyMd,
                    p.primary, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true, 1.f, false, true);
        cx += colW[0];
        // 状态标签
        {
            std::wstring st = Widen(it.statusCn);
            uint32_t bg = p.surfaceVariant, fg = p.onSurfaceVariant;
            if (it.passed) { bg = p.tertiaryContainer; fg = p.tertiary; }
            else if (Widen(it.statusCn).find(L"驳回") != std::wstring::npos) { bg = p.errorContainer; fg = p.error; }
            else if (Widen(it.statusCn).find(L"审") != std::wstring::npos) { bg = p.primaryContainer; fg = p.onPrimaryContainer; }
            float bw = g_draw.MeasureText(st, md3::fs::LabelSm, 600) + 16.f;
            if (bw > colW[1] - 4.f) bw = colW[1] - 4.f;
            FRect tr = RectXY(cx, ty + (rowH - 20.f) * .5f, bw, 20.f);
            g_draw.FillRound(D(tr), 10.f, bg);
            g_draw.Text(st, tr, md3::fs::LabelSm, fg, DWRITE_FONT_WEIGHT_SEMI_BOLD, 1, true, 1.f, false, true);
        }
        cx += colW[1];
        // 组件码(等宽蓝)
        if (it.passed) {
            g_draw.Text(Widen(it.code6.empty() ? "—" : it.code6), RectXY(cx, ty, colW[2] - 6.f, rowH),
                        md3::fs::BodyMd, p.primary, DWRITE_FONT_WEIGHT_BOLD, 0, true);
        } else {
            g_draw.Text(L"—", RectXY(cx, ty, colW[2] - 6.f, rowH), md3::fs::BodyMd,
                        p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        }
        cx += colW[2];
        // 价格
        {
            std::wstring pr = (it.priceType == "free") ? L"免费"
                            : (it.price > 0 ? std::to_wstring(it.price) + L" 钻" : L"—");
            g_draw.Text(pr, RectXY(cx, ty, colW[3] - 6.f, rowH), md3::fs::BodySm,
                        p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        }
        cx += colW[3];
        // 时间
        g_draw.Text(Widen(it.createTime).substr(0, 16), RectXY(cx, ty, colW[4] - 6.f, rowH),
                    md3::fs::BodySm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
        cx += colW[4];
        // 驳回理由
        g_draw.Text(Widen(it.feedback), RectXY(cx, ty, colW[5] - 6.f, rowH), md3::fs::BodySm,
                    p.error, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
        cx += colW[5];
        // 操作列(对齐用户要求): 草稿→提审 / 驳回→重提审 / 过审→上架 / 全部可删除
        {
            float bx2 = cx;
            std::string iid = it.itemId;
            std::string st = it.status;
            if (st == "init") {
                FRect b = RectXY(bx2, ty + (rowH - 26.f) * .5f, 58.f, 26.f);
                ui::Button(ui, 400 + (k - startIdx), b, L"提审", ui::BtnStyle::Filled);
                Act(400 + (k - startIdx), [this, iid] {
                    Toast(L"提审中…");
                    std::thread([this, iid] {
                        ne::Error e;
                        bool ok = ne::RetryApplyReview(NetOpt(), iid, e);
                        Post([this, ok, e] {
                            Toast(ok ? L"已提审成功" : (L"提审失败: " + Widen(e.title)));
                            if (ok) { RefreshItems(); }
                        });
                    }).detach();
                });
            } else if (st == "reject" || st == "rejected") {
                FRect b = RectXY(bx2, ty + (rowH - 26.f) * .5f, 68.f, 26.f);
                ui::Button(ui, 400 + (k - startIdx), b, L"重提审", ui::BtnStyle::Danger);
                Act(400 + (k - startIdx), [this, iid] {
                    Toast(L"重提审中…");
                    std::thread([this, iid] {
                        ne::Error e;
                        bool ok = ne::RetryApplyReview(NetOpt(), iid, e);
                        Post([this, ok, e] {
                            Toast(ok ? L"已重新提审" : (L"重提审失败: " + Widen(e.title)));
                            if (ok) { RefreshItems(); }
                        });
                    }).detach();
                });
            } else if (st == "accept" || st == "passed" || st == "approved" || st == "appoint_online") {
                FRect b = RectXY(bx2, ty + (rowH - 26.f) * .5f, 52.f, 26.f);
                ui::Button(ui, 400 + (k - startIdx), b, L"上架", ui::BtnStyle::Filled);
                Act(400 + (k - startIdx), [this, iid] {
                    Toast(L"上架中…");
                    std::thread([this, iid] {
                        ne::Error e;
                        bool ok = ne::PublishItem(NetOpt(), iid, e);
                        Post([this, ok, e] {
                            Toast(ok ? L"上架成功" : (L"上架失败: " + Widen(e.title)));
                            if (ok) RefreshItems();
                        });
                    }).detach();
                });
            } else {
                g_draw.Text(L"—", RectXY(bx2, ty, 40.f, rowH), md3::fs::BodySm,
                            p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
            }
            bx2 += 74.f;
            // 删除(所有状态可用)
            FRect db = RectXY(bx2, ty + (rowH - 26.f) * .5f, 52.f, 26.f);
            ui::Button(ui, 470 + (k - startIdx), db, L"删除", ui::BtnStyle::Text);
            Act(470 + (k - startIdx), [this, iid, nm = std::wstring(Widen(it.name))] {
                if (MessageBoxW(hwnd, (L"确认删除「" + nm + L"」？\n此操作不可撤销。").c_str(),
                                L"删除确认", MB_YESNO | MB_ICONWARNING) != IDYES) return;
                Toast(L"删除中…");
                std::thread([this, iid] {
                    ne::Error e;
                    bool ok = ne::DeleteItem(NetOpt(), iid, e);
                    Post([this, ok, e] {
                        Toast(ok ? L"已删除" : (L"删除失败: " + Widen(e.title)));
                        if (ok) RefreshItems();
                    });
                }).detach();
            });
        }
        // 行点击 → 打开详情抽屉
        {
            int realIdx = idx[k];
            Act(rid, [this, realIdx] {
                std::string iid = items[realIdx].itemId;
                std::wstring nm = Widen(items[realIdx].name);
                OpenDrawer(nm);
                drawerKv = { {L"itemId", Widen(iid)}, {L"状态", Widen(items[realIdx].statusCn)},
                             {L"组件码", Widen(items[realIdx].code6.empty() ? "—" : items[realIdx].code6)},
                             {L"价格", Widen(items[realIdx].priceType == "free" ? "免费" : std::to_string(items[realIdx].price) + " 钻")},
                             {L"创建时间", Widen(items[realIdx].createTime)} };
                std::thread([this, iid] {
                    ne::ItemDetail d; ne::Error e;
                    if (ne::FetchItemDetail(NetOpt(), iid, d, e)) {
                        Post([this, d] {
                            drawerKv.push_back({L"体型", Widen(d.bodyType)});
                            drawerKv.push_back({L"编号", Widen(d.normalNumber)});
                            drawerKv.push_back({L"简介", Widen(d.intro)});
                            drawerKv.push_back({L"皮肤", Widen(d.skinUrl)});
                            drawerKv.push_back({L"ICON", Widen(d.iconUrl)});
                            InvalidateRect(hwnd, nullptr, FALSE);
                        });
                    }
                }).detach();
            });
        }
        ty += rowH;
        g_draw.Line(pn.l + md3::PanelPadX, ty, pn.r - md3::PanelPadX, ty, p.outlineVariant, .8f);
    }
    if (idx.empty())
        g_draw.Text(itemsErr.empty() ? L"无匹配资源" : itemsErr,
                    RectXY(pn.l + md3::PanelPadX, ty + 10.f, W(pn) - 32.f, 30.f),
                    md3::fs::BodyMd, itemsErr.empty() ? p.onSurfaceMuted : p.error,
                    DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
}
// ===== 收入 (对齐 Web 版: 4 card grid + 曲线 + 月度) =====
void App::PaintIncome(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"收入", L"开发者后台 + 企业微信收入 · 合并趋势");
    float availW = W(body);
    auto money = [this](double v) { char b[40]; snprintf(b, sizeof(b), "%.2f", v); return Widen(b); };
    double totalAll = devTotal + wecomTotal;
    float cw = GridCardW(availW, 4, 200.f);
    const float ch = 108.f;
    WebStatCard(*this, RectXY(body.l, y, cw, ch), L"总收入(合计)", L"¥" + money(totalAll), L"开发者 + 企微", p.onSurface);
    WebStatCard(*this, RectXY(body.l + cw + md3::GridGap, y, cw, ch), L"开发者后台",
                L"¥" + money(devTotal), std::to_wstring(incomes.size()) + L" 个月结算", p.primary);
    WebStatCard(*this, RectXY(body.l + (cw + md3::GridGap) * 2, y, cw, ch), L"企业微信",
                L"¥" + money(wecomTotal), L"对外收款台账", p.tertiary);
    WebStatCard(*this, RectXY(body.l + (cw + md3::GridGap) * 3, y, cw, ch), L"累计钻石",
                money(devDiamond), L"后台结算", p.onSurface);
    y += ch + 14.f;

    // 曲线 panel
    float restH = body.b - y;
    float ph = restH * .52f;
    if (ph < 200.f) ph = 200.f;
    FRect cp = RectXY(body.l, y, availW, ph);
    WebPanel(*this, cp);
    g_draw.Text(L"收入趋势", RectXY(cp.l + md3::PanelPadX, cp.t + md3::PanelPadY, 200.f, 18.f),
                13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    std::vector<float> vals;
    std::vector<std::wstring> labels;
    for (auto& r : incomes) {
        vals.push_back((float)r.income);
        std::wstring m = Widen(r.month);
        labels.push_back(m.size() >= 7 ? m.substr(2, 5) : m);
    }
    ui::LineChart(ui, RectXY(cp.l + 12.f, cp.t + 40.f, W(cp) - 24.f, H(cp) - 52.f),
                  vals, labels, p.primary);
    y += ph + md3::PanelGap;

    // 月度明细 panel
    float mh = body.b - y;
    if (mh < 100.f) return;
    FRect mp = RectXY(body.l, y, availW, mh);
    WebPanel(*this, mp);
    g_draw.Text(L"月度收入明细", RectXY(mp.l + md3::PanelPadX, mp.t + md3::PanelPadY, 240.f, 18.f),
                13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    float ty = mp.t + 44.f;
    const float cw2[4] = { 140.f, 160.f, 160.f, 160.f };
    const wchar_t* ct[4] = { L"月份", L"开发者(¥)", L"企业微信(¥)", L"合计(¥)" };
    float tx = mp.l + md3::PanelPadX;
    for (int i = 0; i < 4; ++i) {
        g_draw.Text(ct[i], RectXY(tx, ty, cw2[i] - 8.f, 22.f), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
        tx += cw2[i];
    }
    g_draw.Line(mp.l + md3::PanelPadX, ty + 24.f, mp.r - md3::PanelPadX, ty + 24.f, p.outlineVariant, 1.f);
    ty += 28.f;
    for (int i = (int)incomes.size() - 1; i >= 0 && ty < mp.b - 10.f; --i) {
        auto& r = incomes[i];
        float rx2 = mp.l + md3::PanelPadX;
        g_draw.Text(Widen(r.month), RectXY(rx2, ty, cw2[0] - 8.f, 26.f), md3::fs::BodyMd,
                    p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
        rx2 += cw2[0];
        g_draw.Text(money(r.income), RectXY(rx2, ty, cw2[1] - 8.f, 26.f), md3::fs::BodyMd,
                    p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        rx2 += cw2[1];
        g_draw.Text(L"0.00", RectXY(rx2, ty, cw2[2] - 8.f, 26.f), md3::fs::BodyMd,
                    p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        rx2 += cw2[2];
        g_draw.Text(money(r.income), RectXY(rx2, ty, cw2[3] - 8.f, 26.f), md3::fs::BodyMd,
                    p.onSurface, DWRITE_FONT_WEIGHT_BOLD, 0, true);
        ty += 28.f;
    }
}

// ===== 上传 (对齐 Web 版 up-split: 左右各半) =====
void App::PaintUpload(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"上传发布", L"粘贴短链解析 / 拖入 PNG → ICON → 创建 → 送审 · 批量 · 每项独立价格");
    float availW = W(body);
    float lw = (availW - 14.f) * .5f;
    float colH = body.b - y;

    // ===== 左栏 =====
    // panel1: 短链解析
    FRect p1 = RectXY(body.l, y, lw, 132.f);
    WebPanel(*this, p1, L"短链解析");
    FRect ur = RectXY(p1.l + md3::PanelPadX, p1.t + 42.f, W(p1) - md3::PanelPadX * 2 - 96.f, 38.f);
    ui::TextField(ui, 500, ur, L"粘贴 is.gd 短链或 skinseedapp 分享链接", urlText);
    Act(500, [this] { focus = &urlText; focusId = 500; });
    {
        FRect pb = RectXY(ur.r + 8.f, ur.t, 88.f, 38.f);
        ui::Button(ui, 501, pb, L"解析并加入", ui::BtnStyle::Filled);
        Act(501, [this] { ParseUrl(); });
    }
    if (!upMsg.empty())
        g_draw.Text(upMsg, RectXY(p1.l + md3::PanelPadX, p1.t + 88.f, W(p1) - md3::PanelPadX * 2, 24.f),
                    md3::fs::LabelMd, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
    y += 132.f + md3::PanelGap;

    // panel2: 本地文件
    FRect p2 = RectXY(body.l, y, lw, 62.f);
    WebPanel(*this, p2);
    {
        FRect ab = RectXY(p2.l + md3::PanelPadX, p2.t + 11.f, W(p2) - md3::PanelPadX * 2, 40.f);
        ui::Button(ui, 502, ab, L"点击选择 / 拖入多个 64×64 皮肤 PNG", ui::BtnStyle::Tonal, 0xE710);
        Act(502, [this] { AddLocalFiles(); });
    }
    y += 62.f + md3::PanelGap;

    // panel3: 队列
    float qh = body.b - y;
    if (qh > 120.f) {
        FRect p3 = RectXY(body.l, y, lw, qh);
        WebPanel(*this, p3);
        g_draw.Text(L"上传队列 (" + std::to_wstring(files.size()) + L" 项)",
                    RectXY(p3.l + md3::PanelPadX, p3.t + md3::PanelPadY, 260.f, 18.f),
                    13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
        float ty = p3.t + 42.f;
        const float cw3[5] = { 150.f, 78.f, 64.f, 60.f, 56.f };
        const wchar_t* ct3[5] = { L"资源名", L"体型", L"价格", L"状态", L"" };
        float tx = p3.l + md3::PanelPadX;
        for (int i = 0; i < 4; ++i) {
            g_draw.Text(ct3[i], RectXY(tx, ty, cw3[i] - 4.f, 20.f), md3::fs::LabelSm,
                        p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
            tx += cw3[i];
        }
        ty += 24.f;
        for (int i = 0; i < (int)files.size() && ty < p3.b - 8.f; ++i) {
            auto& f = files[i];
            int rid = 510 + i;
            bool hov = ui.Hover(rid);
            ui.Add(rid, RectXY(p3.l + md3::PanelPadX, ty, W(p3) - md3::PanelPadX * 2, 30.f), HitKind::Row, true, i);
            if (pvSel == i) g_draw.FillRound(D(RectXY(p3.l + md3::PanelPadX, ty, W(p3) - md3::PanelPadX * 2, 30.f)), 4.f, p.primaryContainer, .5f);
            else if (hov) g_draw.FillRound(D(RectXY(p3.l + md3::PanelPadX, ty, W(p3) - md3::PanelPadX * 2, 30.f)), 4.f, p.onSurface, .04f);
            float cx = p3.l + md3::PanelPadX;
            g_draw.Text(f.resName, RectXY(cx, ty, cw3[0] - 4.f, 30.f), md3::fs::BodySm,
                        p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true, 1.f, false, true);
            cx += cw3[0];
            g_draw.Text(L"智能 " + Widen(f.hint), RectXY(cx, ty, cw3[1] - 4.f, 30.f), md3::fs::LabelSm,
                        p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
            cx += cw3[1];
            g_draw.Text(f.priceType == "free" ? L"免费" : std::to_wstring(f.tier),
                        RectXY(cx, ty, cw3[2] - 4.f, 30.f), md3::fs::LabelSm,
                        p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
            cx += cw3[2];
            std::wstring st = (f.status == "wait") ? L"待传" : (f.status == "run") ? L"上传中"
                            : (f.status == "done") ? L"已送审" : L"失败";
            uint32_t sc = (f.status == "done") ? p.tertiary : (f.status == "fail") ? p.error : p.onSurfaceMuted;
            g_draw.Text(st, RectXY(cx, ty, cw3[3] - 4.f, 30.f), md3::fs::LabelSm, sc,
                        DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
            Act(rid, [this, i] { pvSel = i; });
            ty += 30.f;
        }
        if (files.empty())
            g_draw.Text(L"队列为空 · 粘贴短链或选择 PNG",
                        RectXY(p3.l + md3::PanelPadX, ty + 6.f, W(p3) - 32.f, 26.f),
                        md3::fs::BodySm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    }

    // ===== 右栏: 预览 (3D + 原图 + ICON 同屏) =====
    float rx = body.l + lw + 14.f;
    FRect pv = RectXY(rx, body.t + 78.f, availW - lw - 14.f, colH);
    WebPanel(*this, pv);
    g_draw.Text(L"预览", RectXY(pv.l + md3::PanelPadX, pv.t + md3::PanelPadY, 100.f, 18.f),
                13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);

    bool hasFile = (pvSel >= 0 && pvSel < (int)files.size());
    float innerL = pv.l + md3::PanelPadX;
    float innerW = W(pv) - md3::PanelPadX * 2;
    float top = pv.t + 44.f;
    float bottomLimit = pv.b - 30.f;   // 底部留信息行

    // --- 上: 3D 大图 (约 52% 高度) ---
    float ctrlH = 34.f;
    float thirdH = 118.f;              // 下排两张小图高度
    float avail3D = bottomLimit - top - ctrlH - thirdH - 26.f;
    if (avail3D < 120.f) avail3D = 120.f;
    FRect cvr3d = RectXY(innerL, top, innerW, avail3D);
    g_draw.FillRound(D(cvr3d), md3::CardR, p.surfaceContainer);

    img::Image skin;
    bool skinOk = hasFile && img::DecodePng(files[pvSel].png, skin);

    if (hasFile && skinOk) {
        // 3D
        img::Image out3 = img::RenderAngled(skin, pvYaw, pvPitch, 320, 320);
        auto fillBg = [&](img::Image& im) {
            uint8_t* px = im.px.data();
            for (int k = 0; k < im.w * im.h; ++k) if (px[k * 4 + 3] == 0) {
                px[k * 4 + 0] = (uint8_t)((p.surfaceContainer >> 16) & 0xFF);
                px[k * 4 + 1] = (uint8_t)((p.surfaceContainer >> 8) & 0xFF);
                px[k * 4 + 2] = (uint8_t)(p.surfaceContainer & 0xFF);
                px[k * 4 + 3] = 255;
            }
        };
        fillBg(out3);
        {
            float iw = (float)out3.w, ih = (float)out3.h;
            float sc = (std::min)((W(cvr3d) - 16.f) / iw, (H(cvr3d) - 16.f) / ih);
            iw *= sc; ih *= sc;
            g_draw.Bitmap(out3.px, out3.w, out3.h,
                          D(RectXY(CX(cvr3d) - iw * .5f, MidY(cvr3d) - ih * .5f, iw, ih)), false);
        }
        // 角标
        g_draw.Text(L"3D 模型", RectXY(cvr3d.l + 10.f, cvr3d.t + 6.f, 80.f, 18.f),
                    md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);

        // --- 中: 旋转/俯仰控制 ---
        float cy2 = cvr3d.b + 4.f;
        g_draw.Text(L"旋转", RectXY(innerL, cy2, 32.f, ctrlH), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        FRect s1 = RectXY(innerL + 36.f, cy2, 118.f, ctrlH);
        g_draw.FillRound(D(RectXY(s1.l, cy2 + ctrlH * .5f - 2.f, W(s1), 4.f)), 2.f, p.surfaceVariant);
        g_draw.FillCircle(s1.l + W(s1) * ((pvYaw + 180.f) / 360.f), cy2 + ctrlH * .5f, 6.f, p.primary);
        ui.Add(550, s1, HitKind::Field);
        if (ui.Hover(550) && ui.ptr.down)
            pvYaw = ui.ptr.x < s1.l ? -180.f : ui.ptr.x > s1.r ? 180.f
                  : (ui.ptr.x - s1.l) / W(s1) * 360.f - 180.f;
        g_draw.Text(L"俯仰", RectXY(s1.r + 8.f, cy2, 32.f, ctrlH), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        FRect s2 = RectXY(s1.r + 42.f, cy2, 84.f, ctrlH);
        g_draw.FillRound(D(RectXY(s2.l, cy2 + ctrlH * .5f - 2.f, W(s2), 4.f)), 2.f, p.surfaceVariant);
        g_draw.FillCircle(s2.l + W(s2) * ((pvPitch + 30.f) / 60.f), cy2 + ctrlH * .5f, 6.f, p.primary);
        ui.Add(551, s2, HitKind::Field);
        if (ui.Hover(551) && ui.ptr.down)
            pvPitch = ui.ptr.x < s2.l ? -30.f : ui.ptr.x > s2.r ? 30.f
                    : (ui.ptr.x - s2.l) / W(s2) * 60.f - 30.f;
        {
            FRect rb = RectXY(pv.r - md3::PanelPadX - 84.f, cy2 + 2.f, 84.f, ctrlH - 4.f);
            ui::Button(ui, 552, rb, L"重置视角", ui::BtnStyle::Text);
            Act(552, [this] { pvYaw = 35.f; pvPitch = 10.f; });
        }

        // --- 下: 皮肤原图 | 组件 ICON 并排 ---
        float rowY = cvr3d.b + ctrlH + 6.f;
        float gap2 = 10.f;
        float cellW = (innerW - gap2) * .5f;
        FRect cSkin = RectXY(innerL, rowY, cellW, thirdH);
        FRect cIcon = RectXY(innerL + cellW + gap2, rowY, cellW, thirdH);
        g_draw.FillRound(D(cSkin), md3::CardR, p.surfaceContainer);
        g_draw.FillRound(D(cIcon), md3::CardR, p.surfaceContainer);
        // 原图
        {
            img::Image im = img::ResizeNearest(skin, 256, 256);
            float iw = (float)im.w, ih = (float)im.h;
            float sc = (std::min)((W(cSkin) - 12.f) / iw, (H(cSkin) - 26.f) / ih);
            iw *= sc; ih *= sc;
            g_draw.Bitmap(im.px, im.w, im.h,
                          D(RectXY(CX(cSkin) - iw * .5f, cSkin.t + 4.f + (H(cSkin) - 26.f - ih) * .5f, iw, ih)), true);
            g_draw.Text(L"皮肤原图 64×64", RectXY(cSkin.l, cSkin.b - 18.f, W(cSkin), 16.f),
                        md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 1, true);
        }
        // ICON
        {
            img::Image ic = img::MakeIcon1000(skin, img::IconMode::BodyHelm);
            img::Image im = img::ResizeNearest(ic, 256, 256);
            float iw = (float)im.w, ih = (float)im.h;
            float sc = (std::min)((W(cIcon) - 12.f) / iw, (H(cIcon) - 26.f) / ih);
            iw *= sc; ih *= sc;
            g_draw.Bitmap(im.px, im.w, im.h,
                          D(RectXY(CX(cIcon) - iw * .5f, cIcon.t + 4.f + (H(cIcon) - 26.f - ih) * .5f, iw, ih)), true);
            g_draw.Text(L"组件 ICON 1000×1000", RectXY(cIcon.l, cIcon.b - 18.f, W(cIcon), 16.f),
                        md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 1, true);
        }
        // 底部信息
        g_draw.Text(files[pvSel].resName + L" · 智能 " + Widen(files[pvSel].hint) +
                    L" · 旋转 " + std::to_wstring((int)pvYaw) + L"°",
                    RectXY(innerL, pv.b - 24.f, innerW, 18.f),
                    md3::fs::LabelSm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
    } else {
        // 空态
        g_draw.Icon(0xE91B, RectXY(CX(cvr3d) - 22.f, MidY(cvr3d) - 40.f, 44.f, 44.f), 36.f, p.outline);
        g_draw.Text(L"添加皮肤后显示 3D 模型 / 皮肤原图 / 组件 ICON",
                    RectXY(cvr3d.l, MidY(cvr3d) + 12.f, W(cvr3d), 24.f), md3::fs::BodyMd,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 1, true);
    }
    // 底部操作
    {
        float by2 = body.b - 44.f;
        FRect ub = RectXY(body.l, by2, 170.f, 40.f);
        ui::Button(ui, 560, ub, L"批量上传并送审", ui::BtnStyle::Filled, 0xE898, !files.empty() && !busy);
        Act(560, [this] { UploadAll(); });
        FRect cb2 = RectXY(body.l + 178.f, by2, 100.f, 40.f);
        ui::Button(ui, 561, cb2, L"清空队列", ui::BtnStyle::Outlined, 0xE74D, !files.empty());
        Act(561, [this] { ClearQueue(); Toast(L"队列已清空"); });
        if (busy) ui::Progress(ui, RectXY(body.l + 290.f, by2 + 18.f, 180.f, 5.f), progress, p.primary);
    }
}
// ===== 一键上架 =====
void App::PaintPublish(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"一键上架", L"审核通过(accept)的资源批量上架");
    float availW = W(body);
    std::vector<int> tg;
    for (int i = 0; i < (int)items.size(); ++i)
        if (items[i].status == "accept" || items[i].status == "appoint_online") tg.push_back(i);
    FRect pn = RectXY(body.l, y, availW, body.b - y - 56.f);
    WebPanel(*this, pn);
    g_draw.Text(L"过审资源 (" + std::to_wstring(tg.size()) + L" 个待上架)",
                RectXY(pn.l + md3::PanelPadX, pn.t + md3::PanelPadY, 320.f, 18.f),
                13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    float ty = pn.t + 44.f;
    const float cw[3] = { 400.f, 160.f, 140.f };
    const wchar_t* ct[3] = { L"资源名", L"状态", L"组件码" };
    float tx = pn.l + md3::PanelPadX;
    for (int i = 0; i < 3; ++i) {
        g_draw.Text(ct[i], RectXY(tx, ty, cw[i] - 8.f, 22.f), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
        tx += cw[i];
    }
    g_draw.Line(pn.l + md3::PanelPadX, ty + 24.f, pn.r - md3::PanelPadX, ty + 24.f, p.outlineVariant, 1.f);
    ty += 28.f;
    for (int k = 0; k < (int)tg.size() && ty < pn.b - 10.f; ++k) {
        auto& it = items[tg[k]];
        float rx = pn.l + md3::PanelPadX;
        g_draw.Text(Widen(it.name), RectXY(rx, ty, cw[0] - 8.f, 30.f), md3::fs::BodyMd,
                    p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true, 1.f, false, true);
        rx += cw[0];
        g_draw.Text(Widen(it.statusCn), RectXY(rx, ty, cw[1] - 8.f, 30.f), md3::fs::BodySm,
                    p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        rx += cw[1];
        g_draw.Text(Widen(it.code6.empty() ? "—" : it.code6), RectXY(rx, ty, cw[2] - 8.f, 30.f),
                    md3::fs::BodyMd, p.primary, DWRITE_FONT_WEIGHT_BOLD, 0, true);
        ty += 30.f;
    }
    if (tg.empty())
        g_draw.Text(L"暂无审核通过的资源", RectXY(pn.l + md3::PanelPadX, ty + 6.f, W(pn) - 32.f, 26.f),
                    md3::fs::BodyMd, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
    FRect pb = RectXY(body.l, body.b - 44.f, 170.f, 40.f);
    ui::Button(ui, 620, pb, L"一键全部上架", ui::BtnStyle::Filled, 0xE8FB, !tg.empty());
    Act(620, [this] { PublishAll(); });
    if (!pubMsg.empty())
        g_draw.Text(pubMsg, RectXY(body.l + 182.f, body.b - 44.f, availW - 190.f, 40.f),
                    md3::fs::LabelMd, p.onSurfaceVariant, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
}

// ===== 邮件 =====
void App::PaintMail(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"邮件", L"企业微信邮件通道 · 开发者后台通知");
    float availW = W(body);
    FRect st = RectXY(body.l, y, availW, 88.f);
    WebPanel(*this, st, L"通道状态");
    {
        bool ready = !conf.cookie.empty();
        std::wstring bt = ready ? L"已接入" : L"未就绪";
        float bw = g_draw.MeasureText(bt, md3::fs::LabelMd, 600) + 20.f;
        FRect br = RectXY(st.l + md3::PanelPadX, st.t + 44.f, bw, 24.f);
        g_draw.FillRound(D(br), 12.f, ready ? p.tertiaryContainer : p.warningContainer);
        g_draw.Text(bt, br, md3::fs::LabelMd, ready ? p.tertiary : p.warning, DWRITE_FONT_WEIGHT_SEMI_BOLD, 1, true);
        g_draw.Text(L"企业微信邮件需 wecom-cli 独立鉴权(errcode 853003)。未鉴权时仅显示状态，不影响其他功能。",
                    RectXY(br.r + 12.f, st.t + 42.f, W(st) - bw - 52.f, 28.f), md3::fs::LabelMd,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
    }
    y += 88.f + md3::PanelGap;
    {
        float bw = g_draw.MeasureText(L"打开邮箱", md3::fs::LabelMd, 600) + 32.f;
        FRect bb = RectXY(st.r - md3::PanelPadX - bw, st.t + 40.f, bw, 30.f);
        ui::Button(ui, 700, bb, L"打开邮箱", ui::BtnStyle::Outlined, 0xE715);
        Act(700, [] { ShellExecuteW(nullptr, L"open", L"https://exmail.qq.com", nullptr, nullptr, SW_SHOWNORMAL); });
    }
    FRect pn = RectXY(body.l, y, availW, body.b - y);
    WebPanel(*this, pn, L"最近邮件");
    float ty = pn.t + 44.f;
    const float cw[3] = { 460.f, 220.f, 150.f };
    const wchar_t* ct[3] = { L"主题", L"发件人", L"时间" };
    float tx = pn.l + md3::PanelPadX;
    for (int i = 0; i < 3; ++i) {
        g_draw.Text(ct[i], RectXY(tx, ty, cw[i] - 8.f, 22.f), md3::fs::LabelSm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
        tx += cw[i];
    }
    g_draw.Line(pn.l + md3::PanelPadX, ty + 24.f, pn.r - md3::PanelPadX, ty + 24.f, p.outlineVariant, 1.f);
    ty += 30.f;
    g_draw.Text(L"(未鉴权) 无法列出邮件", RectXY(pn.l + md3::PanelPadX, ty, W(pn) - 32.f, 26.f),
                md3::fs::BodySm, p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
}

// ===== 配置中心 (分组 panel, 2 列) =====
void App::PaintConfig(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"配置中心", L"全部可配项即时保存生效");
    float availW = W(body);
    float cw = (availW - md3::PanelGap) * .5f;
    auto field = [&](FRect& box, int id, const wchar_t* label, std::wstring& val, bool pass) {
        ui::TextField(ui, id, box, label, val, pass);
        Act(id, [this, &val, id] { focus = &val; focusId = id; });
        box.t += 50.f;
    };
    // 卡1 连接
    FRect p1 = RectXY(body.l, y, cw, 190.f);
    WebPanel(*this, p1, L"连接与鉴权");
    {
        FRect b = RectXY(p1.l + md3::PanelPadX, p1.t + 44.f, W(p1) - md3::PanelPadX * 2, 40.f);
        field(b, 810, L"网易后台 Cookie", cookieText, true);
        b = RectXY(p1.l + md3::PanelPadX, b.t, W(p1) - md3::PanelPadX * 2, 40.f);
        field(b, 811, L"代理地址 (127.0.0.1:7890)", proxyText, false);
        ui::Check(ui, 812, RectXY(p1.l + md3::PanelPadX, p1.t + 148.f, 200.f, 28.f), L"启用代理", optUseProxy);
        Act(812, [this] { optUseProxy = !optUseProxy; });
    }
    // 卡2 上传默认
    FRect p2 = RectXY(body.l, y + 190.f + md3::PanelGap, cw, 236.f);
    WebPanel(*this, p2, L"上传默认");
    {
        std::vector<std::wstring> bodies = { L"智能识别", L"Steve 宽臂", L"Alex 细臂" };
        FRect b = RectXY(p2.l + md3::PanelPadX, p2.t + 44.f, W(p2) - md3::PanelPadX * 2, 40.f);
        ui::Select(ui, 820, b, L"默认体型", bodies, bodySel);
        Act(820, [this] { bodySel = (bodySel + 1) % 3; });
        std::vector<std::wstring> prices = { L"免费", L"钻石" };
        b = RectXY(p2.l + md3::PanelPadX, b.t + 50.f, W(p2) - md3::PanelPadX * 2, 40.f);
        ui::Select(ui, 821, b, L"默认价格", prices, priceSel);
        Act(821, [this] { priceSel = (priceSel + 1) % 2; });
        std::vector<std::wstring> tiers = { L"300", L"600", L"1000", L"2000", L"5000", L"10000", L"20000" };
        b = RectXY(p2.l + md3::PanelPadX, b.t + 50.f, W(p2) - md3::PanelPadX * 2, 40.f);
        ui::Select(ui, 822, b, L"默认档位", tiers, tierSel);
        Act(822, [this] { tierSel = (tierSel + 1) % 7; });
        ui::Check(ui, 823, RectXY(p2.l + md3::PanelPadX, b.t + 50.f, 260.f, 28.f), L"智能识别体型", optAutoDetect);
        Act(823, [this] { optAutoDetect = !optAutoDetect; });
    }
    // 卡3 界面
    float cx2 = body.l + cw + md3::PanelGap;
    FRect p3 = RectXY(cx2, y, cw, 190.f);
    WebPanel(*this, p3, L"界面与交互");
    {
        std::vector<std::wstring> themes = { L"明亮", L"深色" };
        themeSel = dark ? 1 : 0;
        FRect b = RectXY(p3.l + md3::PanelPadX, p3.t + 44.f, W(p3) - md3::PanelPadX * 2, 40.f);
        ui::Select(ui, 830, b, L"主题", themes, themeSel);
        Act(830, [this] {
            themeSel = (themeSel + 1) % 2;
            dark = (themeSel == 1);
            pal = dark ? DarkPalette() : LightPalette();
            Toast(dark ? L"已切换深色" : L"已切换明亮");
        });
        ui::Check(ui, 831, RectXY(p3.l + md3::PanelPadX, b.t + 50.f, 200.f, 26.f), L"启用 3D 预览", opt3D);
        Act(831, [this] { opt3D = !opt3D; });
        ui::Check(ui, 832, RectXY(p3.l + md3::PanelPadX, b.t + 80.f, 200.f, 26.f), L"紧凑模式", optDense);
        Act(832, [this] { optDense = !optDense; });
        ui::Check(ui, 833, RectXY(p3.l + md3::PanelPadX, b.t + 110.f, 200.f, 26.f), L"过渡动效", optAnim);
        Act(833, [this] { optAnim = !optAnim; });
    }
    // 卡4 自动化
    FRect p4 = RectXY(cx2, y + 190.f + md3::PanelGap, cw, 236.f);
    WebPanel(*this, p4, L"性能与自动化");
    {
        FRect b = RectXY(p4.l + md3::PanelPadX, p4.t + 44.f, W(p4) - md3::PanelPadX * 2, 40.f);
        field(b, 840, L"资源名前缀 (可选)", resNameText, false);
        b = RectXY(p4.l + md3::PanelPadX, b.t, W(p4) - md3::PanelPadX * 2, 40.f);
        field(b, 841, L"统一简介", introText, false);
        ui::Check(ui, 842, RectXY(p4.l + md3::PanelPadX, p4.t + 148.f, 260.f, 26.f), L"过审自动上架", optAutoPublish);
        Act(842, [this] { optAutoPublish = !optAutoPublish; });
        FRect tb = RectXY(p4.l + md3::PanelPadX, p4.t + 184.f, 140.f, 36.f);
        ui::Button(ui, 843, tb, L"测试 Cookie", ui::BtnStyle::Outlined, 0xE9D9);
        Act(843, [this] {
            Toast(L"测试中…");
            std::thread([this] {
                ne::Error e;
                bool ok = ne::TestCookie(NetOpt(), e);
                Post([this, ok, e] { Toast(ok ? L"Cookie 有效" : (L"Cookie 无效: " + Widen(e.title))); });
            }).detach();
        });
    }
    // 保存
    FRect sb = RectXY(body.l, body.b - 44.f, 170.f, 40.f);
    ui::Button(ui, 850, sb, L"保存全部配置", ui::BtnStyle::Filled, 0xE73E);
    Act(850, [this] { SaveConfig(); Toast(L"配置已保存"); });
    if (!cfgMsg.empty())
        g_draw.Text(cfgMsg, RectXY(body.l + 182.f, body.b - 44.f, availW - 190.f, 40.f),
                    md3::fs::LabelMd, p.tertiary, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
}

// ===== 技术文档 =====
void App::PaintDocs(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"技术文档", L"MC 代传平台技术文档 · 点击左侧查看");
    float availW = W(body);
    float h = body.b - y;
    float lw = 240.f;
    FRect lc = RectXY(body.l, y, lw, h);
    WebPanel(*this, lc);
    float iy = lc.t + 8.f;
    for (int i = 0; i < (int)docs.size() && iy < lc.b - 20.f; ++i) {
        int id = 910 + i;
        FRect r = RectXY(lc.l + 8.f, iy, W(lc) - 16.f, 30.f);
        bool on = (docSel == i), hov = ui.Hover(id);
        ui.Add(id, r, HitKind::Row, true, i);
        if (on) g_draw.FillRound(D(r), 6.f, p.primaryContainer, .8f);
        else if (hov) g_draw.FillRound(D(r), 6.f, p.onSurface, .05f);
        g_draw.Text(docs[i].first, RectXY(r.l + 10.f, r.t, W(r) - 16.f, 30.f), md3::fs::BodySm,
                    on ? p.onPrimaryContainer : p.onSurfaceVariant,
                    on ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
        Act(id, [this, i] { LoadDoc(i); });
        iy += 32.f;
    }
    FRect rc = RectXY(lc.r + md3::PanelGap, y, availW - lw - md3::PanelGap, h);
    WebPanel(*this, rc);
    g_draw.Text(docSel >= 0 && docSel < (int)docs.size() ? docs[docSel].first : L"选择文档",
                RectXY(rc.l + md3::PanelPadX, rc.t + md3::PanelPadY, W(rc) - 32.f, 18.f),
                13.f, p.onSurface, DWRITE_FONT_WEIGHT_SEMI_BOLD, 0, true);
    FRect dr = RectXY(rc.l + md3::PanelPadX, rc.t + 44.f, W(rc) - md3::PanelPadX * 2, H(rc) - 56.f);
    g_draw.PushClip(D(dr));
    float ly = dr.t;
    std::wstring line;
    std::wstringstream ss(docBody);
    while (std::getline(ss, line) && ly < dr.b) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty()) { ly += 6.f; continue; }
        float sz = md3::fs::BodyMd;
        uint32_t col = p.onSurfaceVariant;
        DWORD wt = DWRITE_FONT_WEIGHT_NORMAL;
        if (line[0] == L'#') {
            int lv = 0;
            while (lv < (int)line.size() && line[lv] == L'#') lv++;
            line = line.substr(lv);
            while (!line.empty() && line[0] == L' ') line = line.substr(1);
            sz = lv <= 1 ? md3::fs::TitleMd : md3::fs::BodyLg;
            col = p.onSurface; wt = DWRITE_FONT_WEIGHT_BOLD;
            ly += 4.f;
        }
        g_draw.Text(line, RectXY(dr.l, ly, W(dr), sz + 6.f), sz, col, wt, 0, true, 1.f, false, true);
        ly += sz + 8.f;
    }
    g_draw.PopClip();
}

// ===== 日志 =====
void App::PaintLogs(FRect body) {
    const auto& p = pal;
    float y = H2Sub(*this, body, L"日志", L"工作台运行日志 / 错误记录");
    float availW = W(body);
    FRect pn = RectXY(body.l, y, availW, body.b - y);
    WebPanel(*this, pn);
    FRect inner = RectXY(pn.l + md3::PanelPadX, pn.t + md3::PanelPadY, W(pn) - md3::PanelPadX * 2, H(pn) - md3::PanelPadY * 2);
    g_draw.FillRound(D(inner), 6.f, 0x1F1F23);
    g_draw.PushClip(D(inner));
    float ly = inner.t + 8.f;
    int start = std::max(0, (int)logLines.size() - (int)((H(inner) - 16.f) / 17.f));
    for (int i = start; i < (int)logLines.size() && ly < inner.b - 6.f; ++i) {
        g_draw.TextAt(logLines[i], inner.l + 10.f, ly, 11.5f, 0xD6D9DE);
        ly += 17.f;
    }
    g_draw.PopClip();
}
