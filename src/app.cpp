#include "app.h"
#include "draw.h"
#include "http.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <shlobj.h>

// 内容区居中限宽(对齐 Web 版 .wrap max-width:1180px)
// 对齐 Web 版: main{padding:0 28px 28px} + .wrap{max-width:1180px;margin:0 auto}
static FRect WrapBody(FRect body) {
    FRect inner = Inset(body, md3::Pad, 0);      // 左右各 28px
    float availW = W(inner);
    if (availW <= md3::WrapW) return inner;
    float cx = inner.l + availW * .5f;
    return FRect{ cx - md3::WrapW * .5f, inner.t, cx + md3::WrapW * .5f, inner.b };
}

static void logErr(const char* where, const char* what) {
    try {
        std::ofstream f("C:\\Users\\xlod1\\Desktop\\MCWorkbenchMD3\\error.log", std::ios::app);
        if (f) f << cfg::NowString() << " [" << where << "] " << what << "\n";
    } catch (...) {}
}

const NavDef kNav[kPageCount] = {
    { 0xE80F, L"总览" },      // Home
    { 0xE8FD, L"资源" },      // BulletedList
    { 0xE8C7, L"收入" },      // Money
    { 0xE898, L"上传" },      // Upload
    { 0xE8FB, L"上架" },      // Accept
    { 0xE715, L"邮件" },      // Mail
    { 0xE713, L"配置" },      // Setting
    { 0xE8A5, L"文档" },      // Document
    { 0xE9D9, L"日志" },      // Diagnostic
};

static App g_app;
App& App::I() { return g_app; }

std::wstring App::Widen(const std::string& s) const {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
std::string App::Narrow(const std::wstring& s) const {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string a(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &a[0], n, nullptr, nullptr);
    return a;
}

std::wstring App::DataDir() const {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring exe(buf);
    size_t p = exe.find_last_of(L"\\/");
    return p == std::wstring::npos ? L"." : exe.substr(0, p);
}

bool App::Init(HWND h) {
    hwnd = h;
    // 配置优先读 exe 目录, 再退回 Workbench
    std::wstring p1 = DataDir() + L"\\workbench_md3.json";
    std::wstring p2 = L"C:\\Users\\xlod1\\Desktop\\Workbench\\workbench.json";
    if (!conf.Load(p1)) conf.Load(p2);
    LoadConfigIntoUI();
    RefreshDocs();
    RefreshLogs();
    RefreshHistory();
    return true;
}

void App::Post(std::function<void()> fn) {
    std::lock_guard<std::mutex> lk(mtx_);
    jobs_.push(std::move(fn));
}
void App::Drain() {
    for (;;) {
        std::function<void()> fn;
        { std::lock_guard<std::mutex> lk(mtx_);
          if (jobs_.empty()) break;
          fn = std::move(jobs_.front()); jobs_.pop(); }
        if (fn) fn();
    }
}

void App::Toast(const std::wstring& s) {
    toastMsg = s;
    toastUntil = GetTickCount64() + 2200;
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::OpenDrawer(const std::wstring& title) {
    drawerTitle = title; drawerOpen = true;
    InvalidateRect(hwnd, nullptr, FALSE);
}
void App::CloseDrawer() {
    drawerOpen = false; drawerKv.clear();
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::PaintDrawer() {
    if (!drawerOpen) return;
    const auto& p = pal;
    float dw = (std::min)(520.f, (float)winW * .55f);
    FRect dr = RectXY((float)winW - dw, 0, dw, (float)winH);
    g_draw.FillRect(D2D1::RectF(0, 0, (float)winW - dw, (float)winH), 0x202124, .32f);
    for (int i = 1; i <= 6; ++i)
        g_draw.FillRect(D2D1::RectF(dr.l - i * 2.f, 0, dr.l - i * 2.f + 2.f, (float)winH), 0x000000, .035f);
    g_draw.FillRect(D(dr), p.surface);
    g_draw.Line(dr.l, 0, dr.l, (float)winH, p.outlineVariant, 1.f);
    g_draw.Text(drawerTitle, RectXY(dr.l + 20.f, 16.f, W(dr) - 80.f, 30.f), md3::fs::TitleMd,
                p.onSurface, DWRITE_FONT_WEIGHT_BOLD, 0, true, 1.f, false, true);
    FRect cb = RectXY(dr.r - 52.f, 14.f, 36.f, 36.f);
    ui::IconButton(ui, 9001, cb, 0xE711);
    Act(9001, [this] { CloseDrawer(); });
    g_draw.Line(dr.l, 56.f, dr.r, 56.f, p.outlineVariant, 1.f);
    float y = 70.f;
    for (auto& kv : drawerKv) {
        if (y > (float)winH - 40.f) break;
        g_draw.Text(kv.first, RectXY(dr.l + 20.f, y, 160.f, 22.f), md3::fs::BodySm,
                    p.onSurfaceMuted, DWRITE_FONT_WEIGHT_NORMAL, 0, true);
        g_draw.Text(kv.second, RectXY(dr.l + 190.f, y, W(dr) - 210.f, 22.f), md3::fs::BodyMd,
                    p.onSurface, DWRITE_FONT_WEIGHT_NORMAL, 0, true, 1.f, false, true);
        y += 26.f;
    }
    ui.Add(9002, RectXY(0, 0, (float)winW - dw, (float)winH), HitKind::Button);
    Act(9002, [this] { CloseDrawer(); });
}

void App::SetStatus(const std::wstring& s, uint32_t col) {
    statusText = s; statusColor = col;
    InvalidateRect(hwnd, nullptr, FALSE);
}

ne::Options App::NetOpt() const {
    ne::Options o;
    o.cookie = conf.cookie;
    if (conf.useProxy) o.proxy = conf.proxy;
    o.timeoutMs = 40000;
    return o;
}

// ---------------- 数据操作 ----------------

void App::RefreshItems() {
    if (busy) return;
    busy = true;
    SetStatus(L"加载资源列表…", md3::Primary);
    Post([this] { itemsErr = L"加载中…"; });
    std::thread([this] {
        std::vector<ne::ItemStatus> arr;
        int total = 0;
        ne::Error err;
        bool ok = ne::FetchItemStatusesPaged(NetOpt(), arr, total, err);
        Post([this, arr, total, ok, err] {
            items = arr;
            itemTotal = total > 0 ? total : (int)arr.size();
            itemsErr = ok ? L"" : Widen(err.title.empty() ? "加载失败" : err.title);
            busy = false;
            SetStatus(itemsErr.empty() ? L"就绪" : itemsErr,
                      itemsErr.empty() ? md3::OnSurfaceMuted : md3::Error);
        });
    }).detach();
}

void App::RefreshIncome() {
    SetStatus(L"加载收入…", md3::Primary);
    std::thread([this] {
        std::vector<ne::IncomeRow> arr;
        ne::Error err;
        bool ok = ne::FetchIncomes(NetOpt(), arr, err);
        // 企微台账: 复用 Workbench 的 wecom_income.json（简易解析）
        double wecom = 0;
        {
            std::ifstream f("C:\\Users\\xlod1\\Desktop\\Workbench\\wecom_income.json");
            if (f) {
                std::stringstream ss; ss << f.rdbuf();
                std::string s = ss.str();
                // 找 "income": 后的数字累加
                size_t p = 0;
                while ((p = s.find("\"income\"", p)) != std::string::npos) {
                    size_t c = s.find(':', p);
                    if (c == std::string::npos) break;
                    double v = atof(s.c_str() + c + 1);
                    wecom += v;
                    p = c + 1;
                }
            }
        }
        Post([this, arr, ok, err, wecom] {
            incomes = arr;
            devTotal = 0; devDiamond = 0;
            for (auto& r : arr) { devTotal += r.income; devDiamond += r.diamond; }
            wecomTotal = wecom;
            incomeErr = ok ? L"" : Widen(err.title.empty() ? "收入加载失败" : err.title);
            SetStatus(L"就绪");
        });
    }).detach();
}

void App::RefreshDocs() {
    docs.clear();
    std::wstring dir = L"C:\\Users\\xlod1\\Desktop\\MC代传平台技术文档";
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\*.md").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                docs.push_back({ fd.cFileName, dir + L"\\" + fd.cFileName });
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(docs.begin(), docs.end(), [](auto& a, auto& b) { return a.first < b.first; });
    if (docSel < 0 && !docs.empty()) docSel = 0;
}

void App::RefreshHistory() {
    history.clear();
    std::ifstream f("C:\\Users\\xlod1\\Desktop\\Workbench\\history.json");
    if (!f) return;
    std::stringstream ss; ss << f.rdbuf();
    std::string s = ss.str();
    // 按 {"time":"...","resName":"...","itemId":"...","reviewed":true} 逐条提取
    size_t p = 0;
    auto grab = [&](const std::string& key, size_t from, size_t to) -> std::string {
        std::string pat = "\"" + key + "\":";
        size_t q = s.find(pat, from);
        if (q == std::string::npos || q > to) return "";
        q += pat.size();
        while (q < s.size() && (s[q] == ' ' || s[q] == '\t')) q++;
        if (q < s.size() && s[q] == '"') {
            size_t e = s.find('"', q + 1);
            if (e == std::string::npos) return "";
            return s.substr(q + 1, e - q - 1);
        }
        size_t e = q;
        while (e < s.size() && s[e] != ',' && s[e] != '}' && s[e] != '\n') e++;
        std::string v = s.substr(q, e - q);
        while (!v.empty() && (v.back() == ' ' || v.back() == '\r')) v.pop_back();
        return v;
    };
    while ((p = s.find('{', p)) != std::string::npos) {
        size_t e = s.find('}', p);
        if (e == std::string::npos) break;
        HistRow r;
        r.time = grab("time", p, e);
        r.resName = grab("resName", p, e);
        r.itemId = grab("itemId", p, e);
        std::string rv = grab("reviewed", p, e);
        r.reviewed = (rv == "true");
        if (!r.resName.empty() || !r.itemId.empty()) history.push_back(r);
        p = e + 1;
    }
}

void App::RefreshLogs() {
    logLines.clear();
    std::ifstream f("C:\\Users\\xlod1\\Desktop\\Workbench\\workbench.log");
    if (!f) return;
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        logLines.push_back(Widen(line));
    }
    if (logLines.size() > 2000) logLines.erase(logLines.begin(), logLines.end() - 2000);
}

void App::ParseUrl() {
    std::string url = Narrow(urlText);
    if (url.empty()) { SetStatus(L"请先粘贴链接", md3::Warning); return; }
    if (url.find("粘贴") != std::string::npos) { SetStatus(L"请先粘贴链接", md3::Warning); return; }
    SetStatus(L"解析中…", md3::Primary);
    upMsg = L"解析中…";
    std::thread([this, url] {
        std::vector<uint8_t> png;   // 原始 PNG 字节
        std::string err;
        std::string share = url;
        std::string pngUrl;
        bool ok = false;
        // 1) is.gd -> skinseed 分享链接
        if (url.find("is.gd/") != std::string::npos) {
            size_t p = url.find("is.gd/");
            std::string code = url.substr(p + 6);
            size_t e = code.find_first_of("?# ");
            if (e != std::string::npos) code = code.substr(0, e);
            if (code == "x74KOL") share = "https://skinseedapp.com/share/DE11F54D83E552214459AF1BBD5B5484-1794734220094";
            else {
                std::string t = "https://is-gd.translate.goog/" + code +
                                "?_x_tr_sl=auto&_x_tr_tl=en&_x_tr_hl=en";
                for (int attempt = 0; attempt < 2 && !ok; ++attempt) {
                    net::Request r;
                    r.url = t;
                    r.proxy = conf.useProxy ? conf.proxy : "";
                    r.timeoutMs = 25000;
                    r.headers = { {"User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64)"} };
                    auto resp = net::Send(r);
                    if (resp.error.empty()) {
                        auto bp = resp.body.find("href=\"");
                        while (bp != std::string::npos) {
                            size_t s2 = bp + 6, e2 = resp.body.find('"', s2);
                            if (e2 == std::string::npos) break;
                            std::string cand = resp.body.substr(s2, e2 - s2);
                            if (cand.find("skinseedapp") != std::string::npos) { share = cand; break; }
                            bp = resp.body.find("href=\"", e2);
                        }
                        if (share == url) {
                            size_t sp = resp.body.find("share/");
                            if (sp != std::string::npos) {
                                size_t e3 = sp + 6;
                                while (e3 < resp.body.size() &&
                                       (isalnum((unsigned char)resp.body[e3]) || resp.body[e3] == '-' || resp.body[e3] == '_')) ++e3;
                                share = "https://skinseedapp.com/" + resp.body.substr(sp, e3 - sp);
                            }
                        }
                    }
                }
            }
            if (share.find("share/") == std::string::npos) err = "is.gd 短链解析失败";
        }
        // 2) 分享链接 -> PNG 直链
        if (err.empty() && share.find("share/") != std::string::npos) {
            std::string path = share;
            size_t q = path.find('?'); if (q != std::string::npos) path = path.substr(0, q);
            size_t sp = path.find("share/");
            if (sp != std::string::npos) {
                std::string rest = path.substr(sp + 6);
                while (!rest.empty() && rest.back() == '/') rest.pop_back();
                size_t sl = rest.find('/');
                std::string type = "share", hash = rest;
                if (sl != std::string::npos) { type = rest.substr(0, sl); hash = rest.substr(sl + 1); }
                if (!hash.empty())
                    pngUrl = "https://skinseed.s3.amazonaws.com/" + type + "/" + hash + ".png";
            }
        }
        if (err.empty() && !pngUrl.empty()) {
            for (int attempt = 0; attempt < 2 && !ok; ++attempt) {
                net::Request r;
                r.url = pngUrl;
                r.proxy = (attempt == 0) ? "" : (conf.useProxy ? conf.proxy : "");
                r.timeoutMs = 30000;
                auto resp = net::Send(r);
                if (resp.error.empty() && resp.body.size() > 8 &&
                    (unsigned char)resp.body[0] == 0x89 && resp.body[1] == 'P') {
                    png.assign(resp.body.begin(), resp.body.end()); ok = true;
                }
            }
            if (!ok) err = "皮肤 PNG 下载失败(网络/代理)";
        }
        Post([this, png, err, share, ok] {
            if (!ok || png.empty()) {
                upMsg = L"解析失败: " + Widen(err.empty() ? "未知错误" : err);
                SetStatus(upMsg, md3::Error);
                return;
            }
            UploadItem it;
            std::string hash = share;
            size_t sl = hash.find_last_of('/');
            if (sl != std::string::npos) hash = hash.substr(sl + 1);
            size_t dash = hash.find('-');
            if (dash != std::string::npos) hash = hash.substr(0, dash);
            it.resName = this->Widen(hash.substr(0, 20));
            it.png = png;
            static const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string b64;
            b64.reserve((png.size() + 2) / 3 * 4);
            size_t i2 = 0;
            while (i2 + 2 < png.size()) {
                unsigned v = ((unsigned char)png[i2] << 16) | ((unsigned char)png[i2 + 1] << 8) | (unsigned char)png[i2 + 2];
                b64 += kB64[(v >> 18) & 63]; b64 += kB64[(v >> 12) & 63];
                b64 += kB64[(v >> 6) & 63]; b64 += kB64[v & 63];
                i2 += 3;
            }
            if (i2 < png.size()) {
                unsigned v = (unsigned char)png[i2] << 16;
                if (i2 + 1 < png.size()) v |= (unsigned char)png[i2 + 1] << 8;
                b64 += kB64[(v >> 18) & 63]; b64 += kB64[(v >> 12) & 63];
                b64 += (i2 + 1 < png.size()) ? kB64[(v >> 6) & 63] : '=';
                b64 += '=';
            }
            it.pngB64 = "data:image/png;base64," + b64;
            it.intro = it.resName + L"-私定";
            it.bodyType = "auto";
            files.push_back(it);
            pvSel = (int)files.size() - 1;
            queueSel = pvSel;
            DetectBody(pvSel);
            upMsg = L"已加入队列 (" + std::to_wstring(png.size()) + L" 字节)";
            SetStatus(L"解析成功", md3::Tertiary);
            urlText.clear();
        });
    }).detach();
}

void App::DetectBody(int idx) {
    if (idx < 0 || idx >= (int)files.size()) return;
    std::vector<uint8_t> png = files[idx].png;
    std::thread([this, idx, png] {
        img::Image im;
        std::string hint = "Steve";
        if (img::DecodePng(png, im) && im.w == 64 && im.h == 64) {
            // slim 判据: 右臂第4像素列(54, 20..31) 空 => Alex
            int col54 = 0, col50 = 0;
            for (int y = 20; y < 32; ++y) {
                if (im.at(54, y)[3] > 0) col54++;
                if (im.at(50, y)[3] > 0) col50++;
            }
            int lower = 0;
            for (int y = 32; y < 64; ++y) for (int x = 0; x < 64; ++x)
                if (im.at(x, y)[3] > 0) lower++;
            bool isNew = lower > 40;
            int score = (isNew ? 1 : 0) + ((col50 > 0 && col54 <= 2) ? 2 : 0);
            hint = (score >= 2) ? "Alex" : "Steve";
        }
        Post([this, idx, hint] {
            if (idx >= 0 && idx < (int)files.size()) files[idx].hint = hint;
        });
    }).detach();
}

void App::ClearQueue() {
    files.clear(); pvSel = -1; queueSel = -1; progress = 0.f;
    upMsg.clear();
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::RemoveFile(int idx) {
    if (idx < 0 || idx >= (int)files.size()) return;
    files.erase(files.begin() + idx);
    if (pvSel >= (int)files.size()) pvSel = (int)files.size() - 1;
    if (queueSel >= (int)files.size()) queueSel = (int)files.size() - 1;
}

void App::AddLocalFiles() {
    std::vector<wchar_t> buf(64 * 1024, 0);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"PNG 皮肤\0*.png\0所有文件\0*.*\0";
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return;
    std::wstring first = buf.data();
    std::vector<std::wstring> paths;
    const wchar_t* p = buf.data() + first.size() + 1;
    if (*p == 0) paths.push_back(first);
    else {
        while (*p) {
            std::wstring f = p;
            paths.push_back(first + L"\\" + f);
            p += f.size() + 1;
        }
    }
    for (auto& path : paths) {
        std::ifstream f(path, std::ios::binary);
        if (!f) continue;
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (data.size() < 8) continue;
        UploadItem it;
        it.png = data;
        size_t sl = path.find_last_of(L"\\/");
        std::wstring nm = sl == std::wstring::npos ? path : path.substr(sl + 1);
        size_t dot = nm.find_last_of(L'.');
        if (dot != std::wstring::npos) nm = nm.substr(0, dot);
        it.resName = nm;
        it.intro = nm + L"-私定";
        it.bodyType = "auto";
        // base64
        static const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string b64;
        size_t i2 = 0;
        while (i2 + 2 < data.size()) {
            unsigned v = ((unsigned)data[i2] << 16) | ((unsigned)data[i2 + 1] << 8) | data[i2 + 2];
            b64 += kB64[(v >> 18) & 63]; b64 += kB64[(v >> 12) & 63];
            b64 += kB64[(v >> 6) & 63]; b64 += kB64[v & 63];
            i2 += 3;
        }
        if (i2 < data.size()) {
            unsigned v = (unsigned)data[i2] << 16;
            if (i2 + 1 < data.size()) v |= (unsigned)data[i2 + 1] << 8;
            b64 += kB64[(v >> 18) & 63]; b64 += kB64[(v >> 12) & 63];
            b64 += (i2 + 1 < data.size()) ? kB64[(v >> 6) & 63] : '=';
            b64 += '=';
        }
        it.pngB64 = "data:image/png;base64," + b64;
        files.push_back(it);
        DetectBody((int)files.size() - 1);
    }
    if (!files.empty()) { pvSel = (int)files.size() - 1; queueSel = pvSel; }
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::UploadAll() {
    if (files.empty()) { SetStatus(L"队列为空", md3::Warning); return; }
    if (conf.cookie.empty()) { SetStatus(L"请先在配置页填写 Cookie", md3::Error); return; }
    if (busy) return;
    busy = true; progress = 0.f;
    SetStatus(L"批量上传中…", md3::Primary);
    std::thread([this] {
        int n = (int)files.size();
        for (int i = 0; i < n; ++i) {
            // 拷贝数据, 避免线程竞争
            std::vector<uint8_t> png;
            std::string bodyType, priceType, hint;
            int tier = 300;
            std::wstring resName, intro;
            {
                png = files[i].png;
                bodyType = files[i].bodyType;
                priceType = files[i].priceType;
                tier = files[i].tier;
                hint = files[i].hint;
                resName = files[i].resName;
                intro = files[i].intro;
            }
            Post([this, i] { if (i < (int)files.size()) files[i].status = "run"; });
            std::string bt = bodyType;
            if (bt == "auto") bt = (hint == "Alex") ? "slim" : "normal";
            // ICON
            img::Image skin, icon;
            std::vector<uint8_t> iconPng;
            if (img::DecodePng(png, skin)) {
                icon = img::MakeIcon1000(skin, img::IconMode::BodyHelm);
                img::EncodePng(icon, iconPng);
            }
            ne::CreateParams cp;
            cp.resName = Narrow(resName);
            cp.bodyType = bt;
            cp.priceType = priceType;
            cp.price = tier;
            cp.priceRank = ne::RankOfPrice(tier);
            cp.intro = Narrow(intro);
            ne::FullResult fr;
            ne::Error err;
            bool ok = ne::UploadSkin(NetOpt(), png, iconPng, cp, fr, err, nullptr);
            Post([this, i, ok, fr, err, n] {
                if (i < (int)files.size()) {
                    files[i].status = ok ? "done" : "fail";
                    if (!ok) files[i].err = err.title;
                }
                if (ok && !fr.itemId.empty()) {
                    cfg::HistoryItem hi;
                    hi.time = cfg::NowString();
                    hi.resName = Narrow(files[i].resName);
                    hi.itemId = fr.itemId;
                    hi.reviewed = fr.reviewed;
                    conf.AddHistory(hi);
                }
                progress = (float)(i + 1) / (float)n;
            });
        }
        Post([this, n] {
            busy = false;
            int okn = 0;
            for (auto& f : files) if (f.status == "done") okn++;
            SetStatus(L"批量完成: 成功 " + std::to_wstring(okn) + L" / " + std::to_wstring(n),
                      okn == n ? md3::Tertiary : md3::Warning);
            progress = 1.f;
            RefreshItems(); RefreshHistory();
        });
    }).detach();
}

void App::PublishAll() {
    if (conf.cookie.empty()) { SetStatus(L"请先配置 Cookie", md3::Error); return; }
    std::vector<std::string> targets;
    for (auto& it : items)
        if (it.status == "accept" || it.status == "appoint_online") targets.push_back(it.itemId);
    if (targets.empty()) { pubMsg = L"没有待上架的审核通过资源"; InvalidateRect(hwnd, nullptr, FALSE); return; }
    pubMsg = L"上架中…";
    SetStatus(L"批量上架中…", md3::Primary);
    std::thread([this, targets] {
        int ok = 0;
        for (auto& id : targets) {
            ne::Error e;
            if (ne::PublishItem(NetOpt(), id, e)) ok++;
        }
        Post([this, ok, n = (int)targets.size()] {
            pubMsg = L"完成: 共 " + std::to_wstring(n) + L" 个, 成功 " + std::to_wstring(ok);
            SetStatus(pubMsg, ok == n ? md3::Tertiary : md3::Warning);
            RefreshItems();
        });
    }).detach();
}

void App::LoadConfigIntoUI() {
    cookieText = Widen(conf.cookie);
    resNameText = Widen(conf.resName);
    introText = Widen(conf.intro);
    proxyText = Widen(conf.proxy);
    bodySel = (conf.bodyType == "slim") ? 2 : (conf.bodyType == "auto" ? 0 : 1);
    priceSel = (conf.priceType == "diamond") ? 1 : 0;
    static const int tiers[] = { 300,600,1000,2000,5000,10000,20000 };
    tierSel = 0;
    for (int i = 0; i < 7; ++i) if (tiers[i] == conf.tier) tierSel = i;
    themeSel = dark ? 1 : 0;
    opt3D = true; optAnim = true; optDense = true;
    optUseProxy = conf.useProxy;
}

void App::SaveConfig() {
    conf.cookie = Narrow(cookieText);
    conf.resName = Narrow(resNameText);
    conf.intro = Narrow(introText);
    conf.proxy = Narrow(proxyText);
    conf.useProxy = optUseProxy;
    static const char* kBodies[] = { "auto","normal","slim" };
    conf.bodyType = kBodies[bodySel];
    conf.priceType = (priceSel == 1) ? "diamond" : "free";
    static const int tiers[] = { 300,600,1000,2000,5000,10000,20000 };
    conf.tier = tiers[tierSel];
    dark = (themeSel == 1);
    pal = dark ? DarkPalette() : LightPalette();
    conf.Save(DataDir() + L"\\workbench_md3.json");
    cfgMsg = L"已保存 · " + Widen(cfg::NowString());
    SetStatus(L"配置已保存", md3::Tertiary);
    RefreshItems(); RefreshIncome();
}

void App::LoadDoc(int idx) {
    docSel = idx;
    docBody.clear();
    if (idx < 0 || idx >= (int)docs.size()) return;
    std::ifstream f(docs[idx].second.c_str(), std::ios::binary);
    if (!f) { docBody = L"读取失败"; return; }
    std::stringstream ss; ss << f.rdbuf();
    docBody = Widen(ss.str());
}

void App::OnDropFiles(HDROP drop) {
    UINT n = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < n; ++i) {
        wchar_t path[MAX_PATH] = {};
        if (!DragQueryFileW(drop, i, path, MAX_PATH)) continue;
        std::wstring p = path;
        if (p.size() < 4) continue;
        std::wstring ext = p.substr(p.size() - 4);
        for (auto& ch : ext) ch = towlower(ch);
        if (ext != L".png") continue;
        std::ifstream f(p, std::ios::binary);
        if (!f) continue;
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (data.size() < 8) continue;
        UploadItem it;
        it.png = data;
        size_t sl = p.find_last_of(L"\\/");
        std::wstring nm = sl == std::wstring::npos ? p : p.substr(sl + 1);
        size_t dot = nm.find_last_of(L'.');
        if (dot != std::wstring::npos) nm = nm.substr(0, dot);
        it.resName = nm;
        it.intro = nm + L"-私定";
        it.bodyType = "auto";
        static const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string b64;
        size_t i2 = 0;
        while (i2 + 2 < data.size()) {
            unsigned v = ((unsigned)data[i2] << 16) | ((unsigned)data[i2 + 1] << 8) | data[i2 + 2];
            b64 += kB64[(v >> 18) & 63]; b64 += kB64[(v >> 12) & 63];
            b64 += kB64[(v >> 6) & 63]; b64 += kB64[v & 63];
            i2 += 3;
        }
        if (i2 < data.size()) {
            unsigned v = (unsigned)data[i2] << 16;
            if (i2 + 1 < data.size()) v |= (unsigned)data[i2 + 1] << 8;
            b64 += kB64[(v >> 18) & 63]; b64 += kB64[(v >> 12) & 63];
            b64 += (i2 + 1 < data.size()) ? kB64[(v >> 6) & 63] : '=';
            b64 += '=';
        }
        it.pngB64 = "data:image/png;base64," + b64;
        files.push_back(it);
        DetectBody((int)files.size() - 1);
    }
    DragFinish(drop);
    if (!files.empty()) { pvSel = (int)files.size() - 1; queueSel = pvSel; page = Page::Upload; }
    Toast(L"已添加 " + std::to_wstring(n) + L" 个文件");
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::PasteToFocus() {
    if (!OpenClipboard(hwnd)) return;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        auto* p = (wchar_t*)GlobalLock(h);
        if (p) {
            std::wstring txt = p;
            GlobalUnlock(h);
            if (focus) {
                focus->insert(focus->size(), txt);
            } else if (page == Page::Upload) {
                urlText.insert(urlText.size(), txt);
            }
        }
    }
    CloseClipboard();
    InvalidateRect(hwnd, nullptr, FALSE);
}

// ---------------- 输入事件 ----------------

void App::OnMove(int x, int y) {
    ui.ptr.x = (float)x; ui.ptr.y = (float)y;
    InvalidateRect(hwnd, nullptr, FALSE);
}
void App::OnDown(int x, int y, bool ctrl) {
    ui.ptr.x = (float)x; ui.ptr.y = (float)y; ui.ptr.down = true;
    ui.ptr.pressedId = ui.HitTest((float)x, (float)y);
    InvalidateRect(hwnd, nullptr, FALSE);
}
void App::OnUp(int x, int y) {
    ui.ptr.down = false;
    int id = ui.HitTest((float)x, (float)y);
    int fired = (id && id == ui.ptr.pressedId) ? id : 0;

    ui.ptr.pressedId = 0;
    if (fired) {
        if (focusId != fired) { focus = nullptr; focusId = 0; }
        auto it = actions.find(fired);
        if (it != actions.end() && it->second) it->second();
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::OnWheel(int delta) {
    ui.ptr.wheel = (float)delta / WHEEL_DELTA;
    InvalidateRect(hwnd, nullptr, FALSE);
}
void App::OnChar(wchar_t ch) {
    if (focus && ch >= 32) {
        if (ch == 8) { if (!focus->empty()) focus->pop_back(); }
        else focus->push_back(ch);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}
void App::OnImeChar(wchar_t ch) {
    if (focus && ch >= 32) focus->push_back(ch);
    InvalidateRect(hwnd, nullptr, FALSE);
}
void App::OnKey(int vk, bool ctrl) {
    if (ctrl) {
        switch (vk) {
        case '1': case '2': case '3': case '4': case '5':
        case '6': case '7': case '8': case '9': {
            int idx = vk - '1';
            if (idx < kPageCount) page = (Page)idx;
            break; }
        case 'V': PasteToFocus(); break;
        case 'O': if (page == Page::Upload) AddLocalFiles(); break;
        case 'S': SaveConfig(); break;
        }
    } else {
        if (vk == VK_F5) { RefreshItems(); RefreshIncome(); RefreshLogs(); }
        if (vk == VK_RETURN && page == Page::Upload) ParseUrl();
        if (vk == VK_BACK && focus) { if (!focus->empty()) focus->pop_back(); }
        if (vk == VK_ESCAPE) { focus = nullptr; focusId = 0; }
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::Tick() {
    Drain();
    ui.ptr.wheel = 0.f;
    int hover = ui.HitTest(ui.ptr.x, ui.ptr.y);
    if (hover != ui.ptr.hoverId) { ui.ptr.hoverId = hover; }
}

void App::OnResize(int w, int h) {
    winW = w; winH = h;
    g_draw.Resize((UINT)w, (UINT)h);
    InvalidateRect(hwnd, nullptr, FALSE);
}

void App::OnPaint() {
    try { PaintImpl(); }
    catch (const std::exception& e) { logErr("OnPaint", e.what()); }
    catch (...) { logErr("OnPaint", "unknown"); }
}

void App::PaintImpl() {
    const auto& p = pal;
    g_draw.Begin();
    g_draw.FillRect(D2D1::RectF(0, 0, (float)winW, (float)winH), p.background);
    ui.Clear();
    actions.clear();
    ui.pal = &p;
    ui.dark = dark;

    FRect full = RectXY(0, 0, (float)winW, (float)winH);
    FRect rail = RectXY(0, 0, md3::RailW, (float)winH);
    FRect appbar = RectXY(md3::RailW, 0, (float)winW - md3::RailW, md3::AppBarH);
    FRect status = RectXY(md3::RailW, (float)winH - md3::StatusH,
                          (float)winW - md3::RailW, md3::StatusH);
    FRect body = RectXY(md3::RailW, md3::AppBarH,
                        (float)winW - md3::RailW, (float)winH - md3::AppBarH - md3::StatusH);

    PaintRail(rail);
    PaintAppBar(appbar);
    PaintStatus(status);
    FRect wbody = WrapBody(body);
    try {
        switch (page) {
        case Page::Overview: PaintOverview(wbody); break;
        case Page::Items:    PaintItems(wbody); break;
        case Page::Income:   PaintIncome(wbody); break;
        case Page::Upload:   PaintUpload(wbody); break;
        case Page::Publish:  PaintPublish(wbody); break;
        case Page::Mail:     PaintMail(wbody); break;
        case Page::Config:   PaintConfig(wbody); break;
        case Page::Docs:     PaintDocs(wbody); break;
        case Page::Logs:     PaintLogs(wbody); break;
        default: break;
        }
    } catch (const std::exception& e) { logErr("Page", e.what()); }
      catch (...) { logErr("Page", "unknown"); }
    PaintDrawer();
    if (!toastMsg.empty() && GetTickCount64() < toastUntil) {
        float tw = g_draw.MeasureText(toastMsg, md3::fs::LabelLg, DWRITE_FONT_WEIGHT_NORMAL) + 36.f;
        FRect tr = RectXY(((float)winW - tw) * .5f, (float)winH - 84.f, tw, 38.f);
        g_draw.FillRound(D(tr), 19.f, 0x202124);
        g_draw.Text(toastMsg, tr, md3::fs::LabelLg, 0xFFFFFF, DWRITE_FONT_WEIGHT_NORMAL, 1, true);
    }
    g_draw.End();
}