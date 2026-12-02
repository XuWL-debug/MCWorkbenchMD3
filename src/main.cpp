#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#include "resource.h"
#include "app.h"
#include "draw.h"

#pragma comment(lib, "dwmapi.lib")
#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static bool g_dpiAware = false;

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    App& app = App::I();
    switch (msg) {
    case WM_CREATE:
        app.hwnd = hwnd;
        if (!g_draw.Init(hwnd)) {
            MessageBoxW(hwnd, L"Direct2D 初始化失败", L"错误", MB_ICONERROR);
            return -1;
        }
        app.Init(hwnd);
        app.RefreshItems();
        app.RefreshIncome();
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd, &ps);
        if (g_draw.Ready()) app.OnPaint();
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;   // 自绘, 不擦除, 避免闪烁

    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            app.OnResize(LOWORD(lp), HIWORD(lp));
            if (g_draw.Ready()) { InvalidateRect(hwnd, nullptr, FALSE); UpdateWindow(hwnd); }
        }
        return 0;

    case WM_MOUSEMOVE:
        app.OnMove(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        // 拖动滑块时实时更新
        if (app.ui.ptr.down && (app.ui.ptr.pressedId == 550 || app.ui.ptr.pressedId == 551))
            InvalidateRect(hwnd, nullptr, FALSE);
        if (!app.ui.ptr.down) {
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
        return 0;

    case WM_MOUSELEAVE:
        app.ui.ptr.hoverId = 0;
        app.ui.ptr.x = app.ui.ptr.y = -1000.f;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_LBUTTONDOWN:
        SetCapture(hwnd);
        app.OnDown(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), (GetKeyState(VK_CONTROL) & 0x8000) != 0);
        SetFocus(hwnd);
        return 0;

    case WM_LBUTTONUP:
        app.OnUp(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        ReleaseCapture();
        return 0;

    case WM_MOUSEWHEEL:
        app.OnWheel(GET_WHEEL_DELTA_WPARAM(wp));
        return 0;

    case WM_CHAR:
        app.OnChar((wchar_t)wp);
        return 0;

    case WM_IME_CHAR:
        app.OnImeChar((wchar_t)wp);
        return 0;

    case WM_KEYDOWN:
        app.OnKey((int)wp, (GetKeyState(VK_CONTROL) & 0x8000) != 0);
        return 0;

    case WM_DROPFILES:
        app.OnDropFiles((HDROP)wp);
        return 0;

    case WM_TIMER:
        app.Tick();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_GETMINMAXINFO: {
        auto* mmi = (MINMAXINFO*)lp;
        mmi->ptMinTrackSize.x = 1080;
        mmi->ptMinTrackSize.y = 700;
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void EnableDpiAwareness() {
    auto fn = (BOOL(WINAPI*)(void*))GetProcAddress(
        GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (fn) { if (fn((void*)-4)) { g_dpiAware = true; return; } }
    SetProcessDPIAware();
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nShow) {
    EnableDpiAwareness();

    // 应用图标(内嵌 ico)
    HICON hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                    0, 0, LR_DEFAULTSIZE | LR_SHARED);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"MCWorkbenchMD3";
    wc.hIconSm = hIcon;
    wc.hIcon = hIcon ? hIcon : LoadIcon(nullptr, IDI_APPLICATION);
    if (!RegisterClassExW(&wc)) return 1;

    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int w = (std::min)(1360, sw - 120), h = (std::min)(900, sh - 120);
    int x = (sw - w) / 2, y = (sh - h) / 2;

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName,
        L"MC 开发者工作台 · Material Design 3",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        x, y, w, h, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;

    // 深色标题栏跟随系统(可选)
    BOOL darkTitle = FALSE;
    DwmSetWindowAttribute(hwnd, 20, &darkTitle, sizeof(darkTitle));

    DragAcceptFiles(hwnd, TRUE);
    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);
    SetTimer(hwnd, 1, 60, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    KillTimer(hwnd, 1);
    return (int)msg.wParam;
}
