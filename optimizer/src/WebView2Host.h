#pragma once
#include "common.h"

#include <wrl.h>
#include <WebView2.h>

namespace exa {

class WebView2Window
{
public:
    using MessageCallback = std::function<void(const std::wstring&)>;

    ~WebView2Window() = default;

    bool Create(HINSTANCE hInst, const wchar_t* title, int w, int h);
    bool InitWebView2();
    void SetMessageCallback(MessageCallback cb);

    bool Navigate(const std::wstring& page);
    void PostMessageJson(const std::string& json);
    void Close();

    bool IsReady() const { return ready_; }

    void RequestPage(const std::wstring& page);
    void OnTimer();
    void OnWatchdog();

    HWND Hwnd() const { return hwnd_; }
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

    static const UINT kMsgPostJson = WM_APP + 100;
    static const UINT_PTR kTimerNav = 1;
    static const UINT_PTR kTimerWatchdog = 2;

    void PostJsonOnUiThread(const std::string& json);

private:
    void ResizeWebView();
    void PostJsonNow(const std::string& json);
    void StartEnvironment();
    void RetryOrFail(const char* stage);

    HWND hwnd_ = nullptr;
    DWORD uiThreadId_ = 0;
    int attempt_ = 0;
    std::wstring dataDir_;
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> env_;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller_;
    Microsoft::WRL::ComPtr<ICoreWebView2> webview_;
    MessageCallback onMessage_;
    std::wstring pendingPage_;
    int navAttempts_ = 0;
    bool ready_ = false;
};

WebView2Window& Window();

}
