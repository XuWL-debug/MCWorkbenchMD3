#pragma once
#include <cstdint>
#include <vector>
#include <string>

namespace img {

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> px;   // BGRA, 每像素4字节

    bool empty() const { return w <= 0 || h <= 0 || px.empty(); }
    void alloc(int W, int H, uint32_t fill = 0);
    uint8_t* at(int x, int y) { return &px[(size_t)(y * w + x) * 4]; }
    const uint8_t* at(int x, int y) const { return &px[(size_t)(y * w + x) * 4]; }
};

bool DecodePng(const std::vector<uint8_t>& data, Image& out);
bool DecodePngFile(const std::wstring& path, Image& out);
bool EncodePng(const Image& im, std::vector<uint8_t>& outData);
bool SavePng(const Image& im, const std::wstring& path);

Image Crop(const Image& src, int x, int y, int w, int h);
Image ResizeNearest(const Image& src, int nw, int nh);
void BlendOver(Image& dst, const Image& src, int ox, int oy);  // src 覆盖到 dst
Image OnWhite(const Image& src);                                // 铺白底, 转 RGB(A=255)

// 皮肤 icon 模式
enum class IconMode { Face, Helm, Body, BodyHelm };

// 生成网易要求的 1000x1000 ICON(白底)
Image MakeIcon1000(const Image& skin, IconMode mode);

// 左侧预览用的伪 3D 角度渲染(纯 2D 变换, 无 WebGL 依赖)
// yaw: -180..180 度, pitch: -45..45 度; 返回固定输出尺寸图
Image RenderAngled(const Image& skin, float yawDeg, float pitchDeg, int outW = 256, int outH = 256);

} // namespace img
