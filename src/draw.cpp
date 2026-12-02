#include "draw.h"
#include <algorithm>

Draw g_draw;

template <class T> static void SafeRelease(T*& p) { if (p) { p->Release(); p = nullptr; } }

bool Draw::Init(HWND hwnd) {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory_))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&dw_)))) return false;

    RECT rc{}; GetClientRect(hwnd, &rc);
    UINT w = std::max<UINT>(1, rc.right - rc.left), h = std::max<UINT>(1, rc.bottom - rc.top);
    D2D1_SIZE_U size = D2D1::SizeU(w, h);
    if (FAILED(factory_->CreateHwndRenderTarget(
            D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.f, 96.f),
            D2D1::HwndRenderTargetProperties(hwnd, size, D2D1_PRESENT_OPTIONS_NONE), &rt_)))
        return false;
    rt_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    dpi_ = 1.f;
    return true;
}

void Draw::ClearCaches() {
    for (auto& kv : brushes_) SafeRelease(kv.second);
    brushes_.clear();
    for (auto& kv : fmts_) SafeRelease(kv.second);
    fmts_.clear();
    for (auto& kv : iconFmts_) SafeRelease(kv.second);
    iconFmts_.clear();
}

void Draw::Resize(UINT w, UINT h) {
    if (!rt_) return;
    rt_->Resize(D2D1::SizeU(std::max<UINT>(1, w), std::max<UINT>(1, h)));
    ClearCaches();
}

void Draw::Begin() {
    if (!rt_) return;
    rt_->BeginDraw();
    rt_->SetTransform(D2D1::Matrix3x2F::Identity());
    clips_.clear();
}

void Draw::End() {
    if (!rt_) return;
    HRESULT hr = rt_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) { ClearCaches(); }
}

ID2D1SolidColorBrush* Draw::Brush(uint32_t rgb, float a) {
    int key = (int)(rgb & 0xFFFFFF) | ((int)(a * 255.f) << 24);
    auto it = brushes_.find(key);
    if (it != brushes_.end()) return it->second;
    ID2D1SolidColorBrush* b = nullptr;
    if (FAILED(rt_->CreateSolidColorBrush(md3::C(rgb, a), &b))) return nullptr;
    brushes_[key] = b;
    return b;
}

IDWriteTextFormat* Draw::Fmt(float size, DWORD weight, int align, bool wrap) {
    // key 必须含 align，否则居中/左对齐/右对齐会复用同一个缓存 format
    int key = ((int)(size * 10) * 100 + (int)weight * 2 + (wrap ? 1 : 0)) * 4 + align;
    auto it = fmts_.find(key);
    if (it != fmts_.end()) return it->second;
    IDWriteTextFormat* f = nullptr;
    if (FAILED(dw_->CreateTextFormat(L"Microsoft YaHei UI", nullptr, (DWRITE_FONT_WEIGHT)weight,
                                     DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                     size, L"zh-CN", &f)))
        return nullptr;
    DWRITE_TEXT_ALIGNMENT ta = DWRITE_TEXT_ALIGNMENT_LEADING;
    if (align == 1) ta = DWRITE_TEXT_ALIGNMENT_CENTER;
    else if (align == 2) ta = DWRITE_TEXT_ALIGNMENT_TRAILING;
    f->SetTextAlignment(ta);
    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    f->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    fmts_[key] = f;
    return f;
}

void Draw::FillRect(D2D1_RECT_F r, uint32_t rgb, float a) {
    auto b = Brush(rgb, a); if (!b) return;
    rt_->FillRectangle(r, b);
}

void Draw::FillRound(D2D1_RECT_F r, float radius, uint32_t rgb, float a) {
    auto b = Brush(rgb, a); if (!b) return;
    rt_->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), b);
}

void Draw::FillRoundTop(D2D1_RECT_F r, float radius, uint32_t rgb, float a) {
    auto b = Brush(rgb, a); if (!b) return;
    D2D1_ROUNDED_RECT rr{ r, radius, radius };
    // 只圆上面两角: 下移半个 radius 再用裁剪
    PushClip(r);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(
        D2D1::RectF(r.left, r.top, r.right, r.bottom + radius), radius, radius), b);
    PopClip();
}

void Draw::StrokeRound(D2D1_RECT_F r, float radius, uint32_t rgb, float thickness, float a) {
    auto b = Brush(rgb, a); if (!b) return;
    rt_->DrawRoundedRectangle(D2D1::RoundedRect(r, radius, radius), b, thickness);
}

void Draw::FillCircle(float cx, float cy, float r, uint32_t rgb, float a) {
    auto b = Brush(rgb, a); if (!b) return;
    rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), b);
}

void Draw::Line(float x1, float y1, float x2, float y2, uint32_t rgb, float w, float a) {
    auto b = Brush(rgb, a); if (!b) return;
    rt_->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), b, w);
}

float Draw::Text(const std::wstring& s, D2D1_RECT_F box, float size, uint32_t rgb,
                 DWORD weight, int align, bool vcenter, float a, bool wrap, bool ellipsis) {
    if (s.empty() || !rt_) return 0.f;
    auto f = Fmt(size, weight, align, wrap); if (!f) return 0.f;
    auto b = Brush(rgb, a); if (!b) return 0.f;
    f->SetParagraphAlignment(vcenter ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    IDWriteTextLayout* lay = nullptr;
    if (FAILED(dw_->CreateTextLayout(s.c_str(), (UINT32)s.size(), f,
                                     std::max(1.f, box.right - box.left),
                                     std::max(1.f, box.bottom - box.top), &lay)) || !lay)
        return 0.f;
    if (ellipsis) {
        DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        IDWriteInlineObject* ell = nullptr;
        if (SUCCEEDED(dw_->CreateEllipsisTrimmingSign(f, &ell)) && ell) {
            lay->SetTrimming(&trim, ell);
            ell->Release();
        }
    }
    float used = 0.f;
    DWRITE_TEXT_METRICS tm{};
    if (SUCCEEDED(lay->GetMetrics(&tm))) used = tm.widthIncludingTrailingWhitespace;
    rt_->DrawTextLayout(D2D1::Point2F(box.left, box.top), lay, b);
    lay->Release();
    return used;
}

float Draw::TextAt(const std::wstring& s, float x, float y, float size, uint32_t rgb,
                   DWORD weight, float a) {
    if (s.empty() || !rt_) return 0.f;
    auto f = Fmt(size, weight, 0, false); if (!f) return 0.f;
    auto b = Brush(rgb, a); if (!b) return 0.f;
    f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    IDWriteTextLayout* lay = nullptr;
    if (FAILED(dw_->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, 4000.f, 4000.f, &lay)) || !lay)
        return 0.f;
    DWRITE_TEXT_METRICS tm{};
    float used = 0.f;
    if (SUCCEEDED(lay->GetMetrics(&tm))) used = tm.widthIncludingTrailingWhitespace;
    rt_->DrawTextLayout(D2D1::Point2F(x, y), lay, b);
    lay->Release();
    return used;
}

float Draw::MeasureText(const std::wstring& s, float size, DWORD weight) {
    if (s.empty() || !dw_) return 0.f;
    auto f = Fmt(size, weight, 0, false); if (!f) return 0.f;
    IDWriteTextLayout* lay = nullptr;
    if (FAILED(dw_->CreateTextLayout(s.c_str(), (UINT32)s.size(), f, 4000.f, 4000.f, &lay)) || !lay)
        return 0.f;
    DWRITE_TEXT_METRICS tm{};
    float used = 0.f;
    if (SUCCEEDED(lay->GetMetrics(&tm))) used = tm.widthIncludingTrailingWhitespace;
    lay->Release();
    return used;
}

void Draw::Icon(unsigned glyph, D2D1_RECT_F box, float size, uint32_t rgb, float a, int align) {
    if (!rt_) return;
    // 图标字体: Segoe MDL2 Assets (系统自带), 按字号缓存
    int ikey = (int)(size * 10);
    IDWriteTextFormat* iconFmt = nullptr;
    auto iit = iconFmts_.find(ikey);
    if (iit != iconFmts_.end()) iconFmt = iit->second;
    else {
        if (FAILED(dw_->CreateTextFormat(L"Segoe MDL2 Assets", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                         DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                         size, L"en-US", &iconFmt)))
            return;
        iconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        iconFmts_[ikey] = iconFmt;
    }
    iconFmt->SetTextAlignment(align == 0 ? DWRITE_TEXT_ALIGNMENT_LEADING
                              : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                           : DWRITE_TEXT_ALIGNMENT_CENTER);
    wchar_t buf[4] = {};
    if (glyph <= 0xFFFF) { buf[0] = (wchar_t)glyph; }
    else {
        // UTF-16 代理对
        unsigned v = glyph - 0x10000;
        buf[0] = (wchar_t)(0xD800 + (v >> 10));
        buf[1] = (wchar_t)(0xDC00 + (v & 0x3FF));
    }
    auto b = Brush(rgb, a); if (!b) return;
    rt_->DrawText(buf, (UINT32)wcslen(buf), iconFmt, box, b);
}

void Draw::Bitmap(const std::vector<uint8_t>& bgra, int w, int h, D2D1_RECT_F dst, bool nearest) {
    if (!rt_ || w <= 0 || h <= 0 || bgra.size() < (size_t)w * h * 4) return;
    ID2D1Bitmap* bmp = nullptr;
    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96.f, 96.f);
    if (FAILED(rt_->CreateBitmap(D2D1::SizeU((UINT32)w, (UINT32)h), bgra.data(),
                                 (UINT32)w * 4, props, &bmp)) || !bmp)
        return;
    ID2D1DrawingStateBlock* st = nullptr;
    factory_->CreateDrawingStateBlock(&st);
    if (st) rt_->SaveDrawingState(st);
    if (nearest) {
        // 像素风: 关掉插值
        rt_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    }
    rt_->DrawBitmap(bmp, dst, 1.f, nearest ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
                                           : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    if (st) { rt_->RestoreDrawingState(st); st->Release(); }
    bmp->Release();
}

void Draw::PushClip(D2D1_RECT_F r) {
    if (!rt_) return;
    rt_->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    clips_.push_back(D2D1::Matrix3x2F::Identity());
}

void Draw::PopClip() {
    if (!rt_ || clips_.empty()) return;
    rt_->PopAxisAlignedClip();
    clips_.pop_back();
}

void Draw::FillPolygon(const std::vector<D2D1_POINT_2F>& pts, uint32_t rgb, float a) {
    if (!rt_ || !factory_ || pts.size() < 3) return;
    auto b = Brush(rgb, a); if (!b) return;
    ID2D1PathGeometry* geo = nullptr;
    ID2D1GeometrySink* sink = nullptr;
    if (FAILED(factory_->CreatePathGeometry(&geo)) || !geo) return;
    if (FAILED(geo->Open(&sink)) || !sink) { geo->Release(); return; }
    sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
    for (size_t i = 1; i < pts.size(); ++i) sink->AddLine(pts[i]);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    rt_->FillGeometry(geo, b);
    sink->Release();
    geo->Release();
}
