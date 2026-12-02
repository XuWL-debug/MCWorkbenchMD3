#pragma once
#include <d2d1.h>
#include <string>

// ===== Material Design 3 · Google 色彩系统 =====
namespace md3 {

inline D2D1_COLOR_F C(uint32_t rgb, float a = 1.f) {
    D2D1_COLOR_F c;
    c.r = ((rgb >> 16) & 0xFF) / 255.f;
    c.g = ((rgb >> 8) & 0xFF) / 255.f;
    c.b = (rgb & 0xFF) / 255.f;
    c.a = a;
    return c;
}
inline D2D1_COLOR_F CA(uint32_t rgb, float a) { return C(rgb, a); }

// --- Primary ---
constexpr uint32_t Primary            = 0x0B57D0;  // Google Blue 700
constexpr uint32_t OnPrimary          = 0xFFFFFF;
constexpr uint32_t PrimaryContainer   = 0xD3E3FD;
constexpr uint32_t OnPrimaryContainer = 0x041E49;
// --- Secondary / Tertiary ---
constexpr uint32_t Secondary          = 0x5F6368;
constexpr uint32_t SecondaryContainer = 0xE8EAED;
constexpr uint32_t Tertiary           = 0x146C2E;  // 成功绿
constexpr uint32_t TertiaryContainer  = 0xC4EED0;
// --- Surface ---
constexpr uint32_t Background         = 0xF8FAFD;
constexpr uint32_t Surface            = 0xFFFFFF;
constexpr uint32_t SurfaceContainerLow  = 0xF7F9FC;
constexpr uint32_t SurfaceContainer     = 0xF0F4F9;
constexpr uint32_t SurfaceContainerHigh = 0xE9EEF6;
constexpr uint32_t SurfaceVariant     = 0xF1F3F4;
// --- Content ---
constexpr uint32_t OnSurface          = 0x1F1F1F;
constexpr uint32_t OnSurfaceVariant   = 0x444746;
constexpr uint32_t OnSurfaceMuted     = 0x747775;
// --- Outline ---
constexpr uint32_t Outline            = 0xC4C7C5;
constexpr uint32_t OutlineVariant     = 0xE1E3E1;
// --- State ---
constexpr uint32_t Error              = 0xB3261E;
constexpr uint32_t ErrorContainer     = 0xF9DEDC;
constexpr uint32_t Warning            = 0x9A6A00;
constexpr uint32_t WarningContainer   = 0xFFE08A;

// ===== Shape scale =====
constexpr float R_XS = 4.f, R_S = 8.f, R_M = 12.f, R_L = 16.f, R_XL = 24.f, R_FULL = 999.f;

// ===== Type scale =====
namespace fs {
    constexpr float DisplaySm = 36.f;
    constexpr float HeadlineSm = 24.f;
    constexpr float TitleLg = 22.f;
    constexpr float TitleMd = 16.f;
    constexpr float TitleSm = 14.f;
    constexpr float BodyLg = 15.f;
    constexpr float BodyMd = 13.5f;
    constexpr float BodySm = 12.f;
    constexpr float LabelLg = 13.f;
    constexpr float LabelMd = 11.5f;
    constexpr float LabelSm = 11.f;
}

// ===== Layout =====
constexpr float RailW    = 216.f;  // 左侧导航宽(对齐 Web 版)
constexpr float AppBarH  = 52.f;   // 顶部栏(对齐 Web 版)
constexpr float StatusH  = 30.f;   // 底部状态条
constexpr float WrapW    = 1180.f; // 内容最大宽度(对齐 Web 版)
constexpr float Pad      = 28.f;   // 内容左右留白(对齐 Web 版)
constexpr float Gap      = 12.f;
constexpr float BrandH   = 88.f;   // 品牌区高度
constexpr float NavItemH = 42.f;
// ===== Web 版对齐尺寸 =====
constexpr float CardR    = 8.f;    // .card/.panel border-radius
constexpr float CardPadX = 14.f;   // .card padding 12px 14px
constexpr float CardPadY = 12.f;
constexpr float PanelPadX= 16.f;   // .panel padding 14px 16px
constexpr float PanelPadY= 14.f;
constexpr float PanelGap = 12.f;   // .panel margin-bottom
constexpr float GridGap  = 10.f;   // .grid gap
constexpr float BigFont  = 26.f;   // .big
constexpr float H2Font   = 18.f;   // h2
constexpr float SubFont  = 12.f;   // .sub
constexpr float CardH3   = 12.f;   // .card h3
constexpr float RowH     = 40.f;   // 表格行高   // 导航项高度

} // namespace md3

// ===== 几何 =====
struct FRect {
    float l = 0, t = 0, r = 0, b = 0;
    operator D2D1_RECT_F() const { return D2D1::RectF(l, t, r, b); }
};
inline FRect R(float l, float t, float r, float b) { return FRect{ l,t,r,b }; }
inline FRect RectXY(float x, float y, float w, float h) { return FRect{ x,y,x + w,y + h }; }
inline float W(FRect r) { return r.r - r.l; }
inline float H(FRect r) { return r.b - r.t; }
inline float CX(FRect r) { return (r.l + r.r) * .5f; }
inline float MidY(FRect r) { return (r.t + r.b) * .5f; }
inline D2D1_RECT_F D(FRect r) { return D2D1::RectF(r.l, r.t, r.r, r.b); }
inline bool InR(FRect r, float x, float y) { return x >= r.l && x <= r.r && y >= r.t && y <= r.b; }
inline FRect Inset(FRect r, float d) { return FRect{ r.l + d, r.t + d, r.r - d, r.b - d }; }
inline FRect Inset(FRect r, float dx, float dy) { return FRect{ r.l + dx, r.t + dy, r.r - dx, r.b - dy }; }

// ===== 色板(支持深色) =====
struct Palette {
    uint32_t primary = md3::Primary, onPrimary = md3::OnPrimary;
    uint32_t primaryContainer = md3::PrimaryContainer, onPrimaryContainer = md3::OnPrimaryContainer;
    uint32_t secondary = md3::Secondary, secondaryContainer = md3::SecondaryContainer;
    uint32_t tertiary = md3::Tertiary, tertiaryContainer = md3::TertiaryContainer;
    uint32_t background = md3::Background, surface = md3::Surface;
    uint32_t surfaceLow = md3::SurfaceContainerLow, surfaceContainer = md3::SurfaceContainer;
    uint32_t surfaceHigh = md3::SurfaceContainerHigh, surfaceVariant = md3::SurfaceVariant;
    uint32_t onSurface = md3::OnSurface, onSurfaceVariant = md3::OnSurfaceVariant;
    uint32_t onSurfaceMuted = md3::OnSurfaceMuted;
    uint32_t outline = md3::Outline, outlineVariant = md3::OutlineVariant;
    uint32_t error = md3::Error, errorContainer = md3::ErrorContainer;
    uint32_t warning = md3::Warning, warningContainer = md3::WarningContainer;
};

inline Palette LightPalette() { return Palette{}; }

inline Palette DarkPalette() {
    Palette p;
    p.primary = 0xA8C7FA; p.onPrimary = 0x062E6F;
    p.primaryContainer = 0x0842A0; p.onPrimaryContainer = 0xD3E3FD;
    p.secondary = 0xC4C7C5; p.secondaryContainer = 0x3C4043;
    p.tertiary = 0x6DD58C; p.tertiaryContainer = 0x0F5223;
    p.background = 0x131314; p.surface = 0x1B1B1F;
    p.surfaceLow = 0x1F1F23; p.surfaceContainer = 0x232327;
    p.surfaceHigh = 0x2A2A2F; p.surfaceVariant = 0x2E2E33;
    p.onSurface = 0xE3E3E3; p.onSurfaceVariant = 0xC4C7C5;
    p.onSurfaceMuted = 0x9AA0A6;
    p.outline = 0x5F6368; p.outlineVariant = 0x3C4043;
    p.error = 0xF2B8B5; p.errorContainer = 0x601410;
    p.warning = 0xFDD663; p.warningContainer = 0x5C4400;
    return p;
}
