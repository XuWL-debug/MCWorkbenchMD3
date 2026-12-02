#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include <mutex>
#include <queue>
#include <atomic>
#include <map>
#include "theme.h"
#include "widget.h"
#include "config.h"
#include "netease.h"
#include "image.h"

enum class Page { Overview = 0, Items, Income, Upload, Publish, Mail, Config, Docs, Logs, Count };
constexpr int kPageCount = (int)Page::Count;

struct NavDef { unsigned glyph; const wchar_t* label; };
extern const NavDef kNav[kPageCount];

struct UploadItem {
    std::wstring resName;
    std::string pngB64;
    std::vector<uint8_t> png;
    std::string bodyType = "auto";   // auto / normal / slim
    std::string hint = "Steve";      // 智能识别提示
    std::string priceType = "free";  // free / diamond
    int tier = 300;
    std::wstring intro;
    std::string status = "wait";     // wait/run/done/fail
    std::string err;
};

struct LogLine { std::string text; };
struct HistRow {
    std::string time, resName, itemId;
    bool reviewed = false;
};

class App {
public:
    static App& I();

    bool Init(HWND hwnd);
    void OnPaint();
    void PaintImpl();
    void OnResize(int w, int h);
    void OnMove(int x, int y);
    void OnDown(int x, int y, bool ctrl);
    void OnUp(int x, int y);
    void OnWheel(int delta);
    void OnChar(wchar_t ch);
    void OnKey(int vk, bool ctrl);
    void OnImeChar(wchar_t ch);
    void OnDropFiles(HDROP drop);
    void Tick();

    HWND hwnd = nullptr;
    int winW = 1280, winH = 860;

    Page page = Page::Overview;
    Palette pal = LightPalette();
    bool dark = false;
    UICtx ui;

    // ---- 数据 ----
    cfg::Config conf;
    std::vector<ne::ItemStatus> items;
    int itemTotal = 0;
    std::wstring itemsErr;
    std::vector<ne::IncomeRow> incomes;
    double devTotal = 0, wecomTotal = 0;
    double devDiamond = 0;
    std::wstring incomeErr;
    std::vector<UploadItem> files;
    std::vector<std::pair<std::wstring, std::wstring>> docs;   // name, path
    int docSel = -1;
    std::wstring docBody;
    std::vector<std::wstring> logLines;
    std::vector<HistRow> history;

    // ---- UI 状态 ----
    int navHover = 0;
    int itemsPage = 0, itemsFilter = 0, itemsSel = -1, itemsScroll = 0;
    std::wstring itemsSearch;
    std::wstring urlText;
    std::wstring cookieText;
    std::wstring resNameText;
    std::wstring introText;
    std::wstring proxyText;
    std::wstring mailCliText;
    int bodySel = 0, introMode = 0, priceSel = 0, tierSel = 0;
    int themeSel = 0;
    bool optAutoDetect = true, optAutoPublish = false, optUseProxy = true;
    bool opt3D = true, optAnim = true, optDense = true;
    std::wstring cfgMsg;
    std::wstring upMsg;
    int upTab = 0;              // 0=3D 1=原图 2=ICON
    int pvSel = -1;
    float pvYaw = 35.f, pvPitch = 10.f;
    int queueSel = -1;
    float progress = 0.f;
    bool busy = false;
    std::wstring statusText = L"就绪";
    uint32_t statusColor = md3::OnSurfaceMuted;
    std::wstring pubMsg;
    std::wstring mailMsg;

    // 文本编辑焦点
    // toast 提示(对齐 Web 版)
    std::wstring toastMsg;
    uint64_t toastUntil = 0;
    void Toast(const std::wstring& s);
    // 详情抽屉(对齐 Web 版右侧 520px 滑出)
    bool drawerOpen = false;
    std::wstring drawerTitle;
    std::vector<std::pair<std::wstring, std::wstring>> drawerKv;
    void OpenDrawer(const std::wstring& title);
    void CloseDrawer();
    void PaintDrawer();

    std::wstring* focus = nullptr;
    int focusId = 0;
    // 动作表: 绘制时注册, 鼠标抬起时执行
    std::map<int, std::function<void()>> actions;
    void Act(int id, std::function<void()> fn) { actions[id] = std::move(fn); }

private:
    // 异步: 工作线程只入队, 主线程消费
    std::mutex mtx_;
    std::queue<std::function<void()>> jobs_;
    void Post(std::function<void()> fn);
    void Drain();

public:
    void SetStatus(const std::wstring& s, uint32_t col = md3::OnSurfaceMuted);

    // 数据操作(异步)
    void RefreshItems();
    void RefreshIncome();
    void RefreshDocs();
    void RefreshLogs();
    void RefreshHistory();
    void ParseUrl();
    void AddLocalFiles();
    void RemoveFile(int idx);
    void ClearQueue();
    void UploadAll();
    void PublishAll();
    void SaveConfig();
    void LoadConfigIntoUI();
    void DetectBody(int idx);
    void LoadDoc(int idx);
    void PasteToFocus();

    // 页面绘制
    void PaintOverview(FRect body);
    void PaintItems(FRect body);
    void PaintIncome(FRect body);
    void PaintUpload(FRect body);
    void PaintPublish(FRect body);
    void PaintMail(FRect body);
    void PaintConfig(FRect body);
    void PaintDocs(FRect body);
    void PaintLogs(FRect body);

    // 公共外壳
    void PaintRail(FRect area);
    void PaintAppBar(FRect area);
    void PaintStatus(FRect area);

    std::wstring Widen(const std::string& s) const;
    std::string Narrow(const std::wstring& s) const;
    ne::Options NetOpt() const;
    std::wstring DataDir() const;
};
