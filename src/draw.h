#pragma once
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <string>
#include <map>
#include <vector>
#include "theme.h"

// D2D/DWrite 封装: 圆角矩形 / 文字 / 图标 / 图片, 全部走抗锯齿
class Draw {
public:
    bool Init(HWND hwnd);
    void Resize(UINT w, UINT h);
    void Begin();
    void End();
    bool Ready() const { return rt_ != nullptr; }

    ID2D1HwndRenderTarget* RT() { return rt_; }

    void FillRect(D2D1_RECT_F r, uint32_t rgb, float a = 1.f);
    void FillRound(D2D1_RECT_F r, float radius, uint32_t rgb, float a = 1.f);
    void StrokeRound(D2D1_RECT_F r, float radius, uint32_t rgb, float thickness = 1.f, float a = 1.f);
    void FillCircle(float cx, float cy, float r, uint32_t rgb, float a = 1.f);
    void Line(float x1, float y1, float x2, float y2, uint32_t rgb, float w = 1.f, float a = 1.f);
    void FillRoundTop(D2D1_RECT_F r, float radius, uint32_t rgb, float a = 1.f);

    // 文字: align(0=左 1=中 2=右), vcenter 默认 true, maxW 用于省略号截断
    float Text(const std::wstring& s, D2D1_RECT_F box, float size, uint32_t rgb,
               DWORD weight = DWRITE_FONT_WEIGHT_NORMAL, int align = 0, bool vcenter = true,
               float a = 1.f, bool wrap = false, bool ellipsis = false);
    float TextAt(const std::wstring& s, float x, float y, float size, uint32_t rgb,
                 DWORD weight = DWRITE_FONT_WEIGHT_NORMAL, float a = 1.f);
    float MeasureText(const std::wstring& s, float size, DWORD weight = DWRITE_FONT_WEIGHT_NORMAL);

    // Segoe MDL2 / Fluent 图标 (glyph 为 UTF-32 码点)
    void Icon(unsigned glyph, D2D1_RECT_F box, float size, uint32_t rgb, float a = 1.f, int align = 1);

    // 位图 (BGRA 数据)
    void Bitmap(const std::vector<uint8_t>& bgra, int w, int h, D2D1_RECT_F dst, bool nearest = false);
    void FillPolygon(const std::vector<D2D1_POINT_2F>& pts, uint32_t rgb, float a = 1.f);

    void PushClip(D2D1_RECT_F r);
    void PopClip();

    float Dpi() const { return dpi_; }
private:
    ID2D1Factory* factory_ = nullptr;
    ID2D1HwndRenderTarget* rt_ = nullptr;
    IDWriteFactory* dw_ = nullptr;
    std::map<int, ID2D1SolidColorBrush*> brushes_;
    std::map<int, IDWriteTextFormat*> fmts_;
    std::map<int, IDWriteTextFormat*> iconFmts_;
    std::vector<D2D1::Matrix3x2F> clips_;
    float dpi_ = 1.f;

    ID2D1SolidColorBrush* Brush(uint32_t rgb, float a);
    IDWriteTextFormat* Fmt(float size, DWORD weight, int align, bool wrap);
    void ClearCaches();
};

extern Draw g_draw;
