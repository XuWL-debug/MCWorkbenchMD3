#define NOMINMAX
#include "image.h"
#include <cmath>
#include <algorithm>
#include <windows.h>
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace img {

static IWICImagingFactory* Factory() {
    static IWICImagingFactory* f = nullptr;
    if (!f) {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                         IID_PPV_ARGS(&f));
    }
    return f;
}

void Image::alloc(int W, int H, uint32_t fill) {
    w = W; h = H;
    px.assign((size_t)W * H * 4, 0);
    for (size_t i = 0; i < (size_t)W * H; ++i) {
        px[i*4+0] = (uint8_t)(fill & 0xFF);
        px[i*4+1] = (uint8_t)((fill >> 8) & 0xFF);
        px[i*4+2] = (uint8_t)((fill >> 16) & 0xFF);
        px[i*4+3] = (uint8_t)((fill >> 24) & 0xFF);
    }
}

bool DecodePng(const std::vector<uint8_t>& data, Image& out) {
    auto fac = Factory();
    if (!fac || data.empty()) return false;

    IWICStream* stream = nullptr;
    if (FAILED(fac->CreateStream(&stream))) return false;
    if (FAILED(stream->InitializeFromMemory((BYTE*)data.data(), (DWORD)data.size()))) {
        stream->Release(); return false;
    }

    IWICBitmapDecoder* dec = nullptr;
    HRESULT hr = fac->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec);
    if (FAILED(hr)) { stream->Release(); return false; }

    IWICBitmapFrameDecode* frame = nullptr;
    hr = dec->GetFrame(0, &frame);
    if (FAILED(hr)) { dec->Release(); stream->Release(); return false; }

    IWICFormatConverter* conv = nullptr;
    hr = fac->CreateFormatConverter(&conv);
    if (FAILED(hr)) { frame->Release(); dec->Release(); stream->Release(); return false; }

    hr = conv->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
                          nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) {
        conv->Release(); frame->Release(); dec->Release(); stream->Release(); return false;
    }

    UINT W = 0, H = 0;
    conv->GetSize(&W, &H);
    out.w = (int)W; out.h = (int)H;
    out.px.resize((size_t)W * H * 4);
    hr = conv->CopyPixels(nullptr, W * 4, (UINT)out.px.size(), out.px.data());

    conv->Release(); frame->Release(); dec->Release(); stream->Release();
    return SUCCEEDED(hr);
}

bool DecodePngFile(const std::wstring& path, Image& out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz; GetFileSizeEx(f, &sz);
    std::vector<uint8_t> buf((size_t)sz.QuadPart);
    DWORD rd = 0;
    ReadFile(f, buf.data(), (DWORD)buf.size(), &rd, nullptr);
    CloseHandle(f);
    buf.resize(rd);
    return DecodePng(buf, out);
}

bool EncodePng(const Image& im, std::vector<uint8_t>& outData) {
    auto fac = Factory();
    if (!fac || im.empty()) return false;

    IWICStream* stream = nullptr;
    if (FAILED(fac->CreateStream(&stream))) return false;
    if (FAILED(stream->InitializeFromMemory(nullptr, 0))) { /* 需要可增长流 */ }

    // 用 HGLOBAL 流更简单
    stream->Release();
    IStream* mem = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &mem))) return false;

    IWICBitmapEncoder* enc = nullptr;
    if (FAILED(fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc))) {
        mem->Release(); return false;
    }
    if (FAILED(enc->Initialize(mem, WICBitmapEncoderNoCache))) {
        enc->Release(); mem->Release(); return false;
    }

    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    if (FAILED(enc->CreateNewFrame(&frame, &props))) {
        enc->Release(); mem->Release(); return false;
    }
    frame->Initialize(props);
    frame->SetSize((UINT)im.w, (UINT)im.h);

    WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
    frame->SetPixelFormat(&fmt);

    frame->WritePixels((UINT)im.h, (UINT)im.w * 4, (UINT)im.px.size(), (BYTE*)im.px.data());
    frame->Commit();
    enc->Commit();

    // 取出字节
    STATSTG st{};
    mem->Stat(&st, STATFLAG_NONAME);
    ULARGE_INTEGER sz; sz.QuadPart = st.cbSize.QuadPart;
    if (sz.QuadPart > 0) {
        outData.resize((size_t)sz.QuadPart);
        LARGE_INTEGER zero{}; mem->Seek(zero, STREAM_SEEK_SET, nullptr);
        ULONG rd = 0;
        mem->Read(outData.data(), (ULONG)outData.size(), &rd);
        outData.resize(rd);
    }

    if (props) props->Release();
    frame->Release();
    enc->Release();
    mem->Release();
    return !outData.empty();
}

bool SavePng(const Image& im, const std::wstring& path) {
    std::vector<uint8_t> data;
    if (!EncodePng(im, data)) return false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    WriteFile(f, data.data(), (DWORD)data.size(), &wr, nullptr);
    CloseHandle(f);
    return wr == data.size();
}

Image Crop(const Image& src, int x, int y, int w, int h) {
    Image o; o.alloc(w, h, 0);
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            int sx = x + i, sy = y + j;
            if (sx < 0 || sy < 0 || sx >= src.w || sy >= src.h) continue;
            const uint8_t* s = src.at(sx, sy);
            uint8_t* d = o.at(i, j);
            d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3];
        }
    }
    return o;
}

Image ResizeNearest(const Image& src, int nw, int nh) {
    Image o; o.alloc(nw, nh, 0);
    if (src.empty()) return o;
    for (int j = 0; j < nh; ++j) {
        int sy = (int)((long long)j * src.h / nh);
        for (int i = 0; i < nw; ++i) {
            int sx = (int)((long long)i * src.w / nw);
            const uint8_t* s = src.at(sx, sy);
            uint8_t* d = o.at(i, j);
            d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3];
        }
    }
    return o;
}

static inline uint8_t Div255(int v) { return (uint8_t)((v * 257 + 257) >> 16); }

void BlendOver(Image& dst, const Image& src, int ox, int oy) {
    for (int j = 0; j < src.h; ++j) {
        for (int i = 0; i < src.w; ++i) {
            int dx = ox + i, dy = oy + j;
            if (dx < 0 || dy < 0 || dx >= dst.w || dy >= dst.h) continue;
            const uint8_t* s = src.at(i, j);
            uint8_t* d = dst.at(dx, dy);
            int sa = s[3];
            if (sa == 0) continue;
            if (sa == 255) { d[0]=s[0]; d[1]=s[1]; d[2]=s[2]; d[3]=255; continue; }
            int ia = 255 - sa;
            d[0] = (uint8_t)(Div255(s[0] * sa + d[0] * ia));
            d[1] = (uint8_t)(Div255(s[1] * sa + d[1] * ia));
            d[2] = (uint8_t)(Div255(s[2] * sa + d[2] * ia));
            int na2 = sa + Div255(d[3] * ia);
            d[3] = (uint8_t)(na2 > 255 ? 255 : na2);
        }
    }
}

Image OnWhite(const Image& src) {
    Image o; o.alloc(src.w, src.h, 0xFFFFFFFF);
    BlendOver(o, src, 0, 0);
    for (size_t i = 0; i < (size_t)o.w * o.h; ++i) o.px[i*4+3] = 255;
    return o;
}

Image MakeIcon1000(const Image& skin, IconMode mode) {
    Image s = skin;
    if (s.w != 64 || s.h != 64) s = ResizeNearest(skin, 64, 64);

    if (mode == IconMode::Face || mode == IconMode::Helm) {
        Image face = Crop(s, 8, 8, 8, 8);
        if (mode == IconMode::Helm) {
            Image ov = Crop(s, 32, 8, 8, 8);
            BlendOver(face, ov, 0, 0);
        }
        Image big = ResizeNearest(face, 1000, 1000);
        return OnWhite(big);
    }

    // 全身: 逻辑画布 40x40, 人形 16x32 居中 (偏移 x=12,y=4)
    Image canvas; canvas.alloc(40, 40, 0);
    auto put = [&](int bx, int by, int bw, int bh, int dx, int dy) {
        Image part = Crop(s, bx, by, bw, bh);
        BlendOver(canvas, part, dx, dy);
    };
    put(8, 8, 8, 8, 16, 4);        // 头
    put(20, 20, 8, 12, 16, 12);    // 身
    put(44, 20, 4, 12, 12, 12);    // 右臂(画面左)
    put(36, 52, 4, 12, 24, 12);    // 左臂(画面右)
    put(4, 20, 4, 12, 16, 24);     // 右腿
    put(20, 52, 4, 12, 20, 24);    // 左腿

    if (mode == IconMode::BodyHelm) {
        put(32, 8, 8, 8, 16, 4);     // 头覆盖
        put(20, 36, 8, 12, 16, 12);  // 身覆盖
        put(44, 36, 4, 12, 12, 12);
        put(36, 36, 4, 12, 24, 12);
        put(4, 36, 4, 12, 16, 24);
        put(20, 36, 4, 12, 20, 24);
    }

    Image big = ResizeNearest(canvas, 1000, 1000);
    return OnWhite(big);
}

Image RenderAngled(const Image& skin, float yawDeg, float pitchDeg, int outW, int outH) {
    Image out;
    out.alloc(outW, outH, 0);

    // 用全身正面模型作为基础贴图(40x40 逻辑画布)
    Image src = skin;
    if (src.w != 64 || src.h != 64) src = ResizeNearest(skin, 64, 64);
    Image body; body.alloc(40, 40, 0);
    auto put = [&](int bx, int by, int bw, int bh, int dx, int dy) {
        Image p = Crop(src, bx, by, bw, bh);
        BlendOver(body, p, dx, dy);
    };
    put(8,8,8,8, 16,4);
    put(20,20,8,12, 16,12);
    put(44,20,4,12, 12,12);
    put(36,52,4,12, 24,12);
    put(4,20,4,12, 16,24);
    put(20,52,4,12, 20,24);
    put(32,8,8,8, 16,4);      // 头发覆盖
    put(20,36,8,12, 16,12);   // 衣服覆盖

    // yaw 决定水平压缩比(正面=1, 侧面=0.35), 模拟绕 Y 轴旋转
    double rad = yawDeg * 3.141592653589793 / 180.0;
    double sx = 0.35 + 0.65 * std::fabs(std::cos(rad));
    if (sx < 0.15) sx = 0.15;
    // pitch 让整体上下轻微位移 + 顶部压缩(俯仰感)
    double pr = pitchDeg / 45.0;
    double topScale = 1.0 - 0.12 * std::fabs(pr);

    int modelW = (int)(22 * sx);      // 人形实际宽度约 20px(逻辑)
    int modelH = 34;
    if (modelW < 6) modelW = 6;

    // 目标绘制区域(居中)
    int dstW = (int)(outW * 0.62);
    int dstH = (int)(outH * 0.82);
    int dstX = (outW - dstW) / 2;
    int dstY = (outH - dstH) / 2 + (int)(pr * 6);

    // 逐像素采样(最近邻) + 侧面明暗(背光变暗)
    bool back = std::fabs(std::cos(rad)) < 0.0 || (yawDeg > 90 || yawDeg < -90);
    double shade = back ? 0.62 : (0.78 + 0.22 * std::fabs(std::cos(rad)));

    for (int j = 0; j < dstH; ++j) {
        // pitch: 顶部行做压缩
        double tj = (double)j / dstH;
        double srcYf = tj * modelH * (1.0 + (1.0 - topScale) * (1.0 - tj));
        int sy = (int)(4 + srcYf);   // 逻辑画布里人形从 y=4 开始
        if (sy < 0 || sy >= 40) continue;
        for (int i = 0; i < dstW; ++i) {
            int sxPix = (int)(9 + ((double)i / dstW) * modelW);   // 逻辑画布人形 x≈12..28
            if (sxPix < 0 || sxPix >= 40) continue;
            const uint8_t* s = body.at(sxPix, sy);
            if (s[3] == 0) continue;
            int dx = dstX + i, dy = dstY + j;
            if (dx < 0 || dy < 0 || dx >= outW || dy >= outH) continue;
            uint8_t* d = out.at(dx, dy);
            d[0] = (uint8_t)(s[0] * shade);
            d[1] = (uint8_t)(s[1] * shade);
            d[2] = (uint8_t)(s[2] * shade);
            d[3] = 255;
        }
    }
    return out;
}

} // namespace img
