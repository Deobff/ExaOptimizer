#include "ui.h"

#include <commctrl.h>

#pragma comment(lib, "comctl32.lib")

namespace exa {

static const COLORREF kBackgroundColor = 0x000F0707;
static const COLORREF kTextColor       = 0x00F8E0E0;

static const COLORREF kProgressBkColor  = 0x00231414;
static const COLORREF kProgressBarColor = 0x00FF7A4A;

LRESULT CALLBACK LauncherWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    case WM_ERASEBKGND:
    {
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect((HDC)wParam, &rc, g_hbrBackground);
        return 1;
    }

    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wParam, kTextColor);
        SetBkColor((HDC)wParam, kBackgroundColor);
        return (LRESULT)g_hbrBackground;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool CreateLauncherWindow(HINSTANCE hInstance)
{
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC  = ICC_PROGRESS_CLASS;
    InitCommonControlsEx(&icc);

    g_hbrBackground = CreateSolidBrush(kBackgroundColor);

    WNDCLASSW wc = {};
    wc.hInstance     = hInstance;
    wc.lpfnWndProc   = LauncherWndProc;
    wc.hCursor       = LoadCursorW(nullptr, (LPCWSTR)32512);
    wc.hIcon         = LoadIconW(hInstance, (LPCWSTR)100);
    wc.hbrBackground = g_hbrBackground;
    wc.lpszClassName = kWindowClassName;
    RegisterClassW(&wc);

    const int x = (GetSystemMetrics(SM_CXSCREEN) - 420) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - 140) / 2;

    g_hwndMain = CreateWindowExW(
        WS_EX_TOPMOST,
        kWindowClassName,
        kWindowTitle,
        WS_POPUP | WS_BORDER,
        x, y, 420, 140,
        nullptr, nullptr, hInstance, nullptr);

    const HICON icon = (HICON)LoadImageW(hInstance, (LPCWSTR)100, IMAGE_ICON, 16, 16, 0);
    SendMessageW(g_hwndMain, WM_SETICON, 0, (LPARAM)icon);

    HDC hdc = GetDC(g_hwndMain);
    (void)hdc;
    ReleaseDC(g_hwndMain, nullptr);

    const HFONT fontStatus = CreateFontW(-13, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                        DEFAULT_PITCH, kFontName);

    g_hwndStatus = CreateWindowExW(0, L"STATIC", L"Checking for updates...",
                                   WS_CHILD | WS_VISIBLE,
                                   20, 20, 380, 20,
                                   g_hwndMain, nullptr, hInstance, nullptr);
    SendMessageW(g_hwndStatus, WM_SETFONT, (WPARAM)fontStatus, TRUE);

    g_hwndProgress = CreateWindowExW(0, PROGRESS_CLASSW, nullptr,
                                     WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
                                     20, 56, 380, 22,
                                     g_hwndMain, nullptr, hInstance, nullptr);
    SendMessageW(g_hwndProgress, PBM_SETRANGE32, 0, 100);
    SendMessageW(g_hwndProgress, PBM_SETPOS, 0, 0);
    SendMessageW(g_hwndProgress, PBM_SETBARCOLOR, 0, (LPARAM)kProgressBarColor);
    SendMessageW(g_hwndProgress, PBM_SETBKCOLOR, 0, (LPARAM)kProgressBkColor);

    const HFONT fontFooter = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                        DEFAULT_PITCH, kFontName);

    HWND footer = CreateWindowExW(0, L"STATIC", L"EXA V5 Launcher",
                                  WS_CHILD | WS_VISIBLE | SS_RIGHT,
                                  200, 96, 200, 16,
                                  g_hwndMain, nullptr, hInstance, nullptr);
    SendMessageW(footer, WM_SETFONT, (WPARAM)fontFooter, TRUE);

    ShowWindow(g_hwndMain, SW_SHOW);
    UpdateWindow(g_hwndMain);

    PumpMessages();
    return true;
}

}
