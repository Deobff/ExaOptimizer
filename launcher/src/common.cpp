#include "common.h"

#include <commctrl.h>

namespace exa {

HWND   g_hwndMain       = nullptr;
HWND   g_hwndStatus     = nullptr;
HWND   g_hwndProgress   = nullptr;
HBRUSH g_hbrBackground  = nullptr;

void PumpMessages()
{
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void SetStatusText(const wchar_t* text)
{
    if (g_hwndStatus != nullptr)
        SetWindowTextW(g_hwndStatus, text);
}

void SetProgressPos(int percent)
{
    if (g_hwndProgress != nullptr)
        SendMessageW(g_hwndProgress, PBM_SETPOS, (WPARAM)percent, 0);
}

void PumpAndRefresh()
{
    PumpMessages();
}

std::wstring Widen(const std::string& text)
{
    if (text.empty())
        return std::wstring();

    const int cch = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (cch <= 1)
        return std::wstring();

    std::wstring wide(static_cast<size_t>(cch - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], cch);
    return wide;
}

}
