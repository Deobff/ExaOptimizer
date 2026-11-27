#include "WebView2Host.h"
#include "Pages.h"

#include <shlobj.h>
#include <WebView2EnvironmentOptions.h>

#include <memory>

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace exa {

static const int kMaxAttempts = 3;

static std::string HexHr(HRESULT hr)
{
    char buf[24] = {};
    sprintf_s(buf, "0x%08X", static_cast<unsigned int>(hr));
    return std::string(buf);
}

static std::wstring RecordsRoot()
{
    wchar_t local[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, local)))
        return std::wstring();
    return std::wstring(local) + L"\\ExaV5\\WebView2";
}

static void DeleteTree(const std::wstring& path)
{
    WIN32_FIND_DATAW fd = {};
    HANDLE h = FindFirstFileW((path + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            const std::wstring child = path + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                DeleteTree(child);
            }
            else
            {
                SetFileAttributesW(child.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(child.c_str());
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(path.c_str());
}

static bool IsDirWritable(const std::wstring& dir)
{
    const std::wstring probe = dir + L"\\__probe.tmp";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (h == INVALID_HANDLE_VALUE)
    {
        LogLine("[wv2] not writable: " + Narrow(dir) +
                " err=" + std::to_string(GetLastError()));
        return false;
    }
    CloseHandle(h);
    DeleteFileW(probe.c_str());
    return true;
}

static std::wstring MakeAttemptDir(const std::wstring& root, int attempt)
{
    if (root.empty())
        return std::wstring();

    CreateDirectoryW(root.c_str(), nullptr);
    if (!IsDirWritable(root))
        return std::wstring();

    SYSTEMTIME st = {};
    GetLocalTime(&st);

    wchar_t name[160] = {};
    swprintf_s(name, L"%04d%02d%02d-%02d%02d%02d_p%lu_a%d",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
               GetCurrentProcessId(), attempt);

    const std::wstring dir = root + L"\\" + name;
    CreateDirectoryW(dir.c_str(), nullptr);
    if (!IsDirWritable(dir))
        return std::wstring();

    return dir;
}

static std::wstring BuildDataDir(int attempt)
{
    wchar_t buf[MAX_PATH] = {};

    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, buf)))
    {
        const std::wstring base = buf;
        CreateDirectoryW((base + L"\\ExaV5").c_str(), nullptr);
        const std::wstring dir = MakeAttemptDir(base + L"\\ExaV5\\WebView2", attempt);
        if (!dir.empty())
            return dir;
    }

    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_COMMON_APPDATA, nullptr, 0, buf)))
    {
        const std::wstring base = buf;
        CreateDirectoryW((base + L"\\ExaV5").c_str(), nullptr);
        const std::wstring dir = MakeAttemptDir(base + L"\\ExaV5\\WebView2", attempt);
        if (!dir.empty())
            return dir;
    }

    if (GetTempPathW(MAX_PATH, buf) > 0)
    {
        const std::wstring base = buf;
        CreateDirectoryW((base + L"ExaV5").c_str(), nullptr);
        const std::wstring dir = MakeAttemptDir(base + L"ExaV5\\WebView2", attempt);
        if (!dir.empty())
            return dir;
    }

    LogLine("[wv2] no writable data dir, fallback to default");
    return std::wstring();
}

static void CleanupOldDataDirs(const std::wstring& keep)
{
    if (keep.empty() || keep.find(L'\\') == std::wstring::npos)
        return;

    const std::wstring root = keep.substr(0, keep.rfind(L'\\'));
    if (root.empty())
        return;

    WIN32_FIND_DATAW fd = {};
    HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;

    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            continue;
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
            continue;

        const std::wstring full = root + L"\\" + fd.cFileName;
        if (_wcsicmp(full.c_str(), keep.c_str()) == 0)
            continue;

        DeleteTree(full);
    } while (FindNextFileW(h, &fd));

    FindClose(h);
}

WebView2Window& Window()
{
    static WebView2Window w;
    return w;
}

LRESULT CALLBACK WebView2Window::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == kMsgPostJson)
    {
        std::unique_ptr<std::string> payload(reinterpret_cast<std::string*>(lParam));
        if (payload)
            Window().PostJsonNow(*payload);
        return 0;
    }
    if (msg == WM_TIMER && wParam == kTimerNav)
    {
        Window().OnTimer();
        return 0;
    }
    if (msg == WM_TIMER && wParam == kTimerWatchdog)
    {
        Window().OnWatchdog();
        return 0;
    }
    if (msg == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    if (msg == WM_SIZE)
    {
        Window().ResizeWebView();
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool WebView2Window::Create(HINSTANCE hInst, const wchar_t* title, int w, int h)
{
    WNDCLASSW wc = {};
    wc.lpfnWndProc   = &WebView2Window::WndProc;
    wc.hInstance     = hInst;
    wc.lpszClassName = kWindowClass;
    wc.hbrBackground = (HBRUSH)6;
    wc.hCursor       = LoadCursorW(nullptr, (LPCWSTR)32512);
    wc.hIcon         = LoadIconW(hInst, (LPCWSTR)100);
    RegisterClassW(&wc);

    uiThreadId_ = GetCurrentThreadId();

    hwnd_ = CreateWindowExW(0, kWindowClass, title, 0x00CA0000,
                            CW_USEDEFAULT, CW_USEDEFAULT, w, h,
                            nullptr, nullptr, hInst, nullptr);
    if (!hwnd_)
    {
        LogLine("[wv2] CreateWindowExW failed");
        return false;
    }

    const HICON icon = (HICON)LoadImageW(hInst, (LPCWSTR)100, IMAGE_ICON, 16, 16, 0);
    SendMessageW(hwnd_, WM_SETICON, 0, (LPARAM)icon);
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    LogLine("[wv2] window created");
    return true;
}

bool WebView2Window::InitWebView2()
{
    StartEnvironment();
    return true;
}

void WebView2Window::RetryOrFail(const char* stage)
{
    LogLine(std::string("[wv2] failed at ") + stage +
            " attempt=" + std::to_string(attempt_));

    if (hwnd_)
        KillTimer(hwnd_, kTimerWatchdog);

    webview_.Reset();
    controller_.Reset();
    env_.Reset();
    ready_ = false;

    if (attempt_ < kMaxAttempts)
    {
        StartEnvironment();
        return;
    }

    const std::wstring msg =
        L"WebView2 初始化失败（已自动重试 3 次，含禁用 GPU / 沙箱兼容模式）。\n\n"
        L"请把下面这个日志文件发给开发者：\n"
        L"%TEMP%\\ExaV5\\exa.log";
    MessageBoxW(hwnd_, msg.c_str(), kAppName, MB_ICONERROR);
}

void WebView2Window::StartEnvironment()
{
    ++attempt_;
    dataDir_ = BuildDataDir(attempt_);
    if (!dataDir_.empty())
        CleanupOldDataDirs(dataDir_);

    std::wstring extraArgs;
    if (attempt_ == 2)
        extraArgs = L"--disable-gpu";
    else if (attempt_ >= 3)
        extraArgs = L"--disable-gpu --disable-software-rasterizer --no-sandbox";

    ComPtr<CoreWebView2EnvironmentOptions> options;
    if (!extraArgs.empty())
    {
        options = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
        if (options)
            options->put_AdditionalBrowserArguments(extraArgs.c_str());
    }

    LogLine("[wv2] attempt=" + std::to_string(attempt_) +
            " dir=" + Narrow(dataDir_) +
            " args=" + Narrow(extraArgs));

    if (hwnd_)
    {
        KillTimer(hwnd_, kTimerWatchdog);
        SetTimer(hwnd_, kTimerWatchdog, 8000, nullptr);
    }

    const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr,
        dataDir_.empty() ? nullptr : dataDir_.c_str(),
        options.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT
            {
                LogLine("[wv2] env hr=" + HexHr(result));
                if (FAILED(result) || !env)
                {
                    RetryOrFail("environment");
                    return result;
                }

                env_ = env;
                const HRESULT hrController = env_->CreateCoreWebView2Controller(
                    hwnd_,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [this](HRESULT r2, ICoreWebView2Controller* controller) -> HRESULT
                        {
                            LogLine("[wv2] controller hr=" + HexHr(r2));
                            if (FAILED(r2) || !controller)
                            {
                                RetryOrFail("controller");
                                return r2;
                            }

                            controller_ = controller;
                            controller_->put_IsVisible(TRUE);
                            controller_->get_CoreWebView2(&webview_);
                            if (!webview_)
                            {
                                RetryOrFail("get-core");
                                return E_FAIL;
                            }

                            ResizeWebView();

                            EventRegistrationToken tok{};

                            webview_->add_NavigationStarting(
                                Callback<ICoreWebView2NavigationStartingEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT
                                    {
                                        LPWSTR uri = nullptr;
                                        args->get_Uri(&uri);
                                        std::wstring target = uri ? uri : L"";
                                        if (uri)
                                            CoTaskMemFree(uri);

                                        const bool isBlank = target.empty() ||
                                                             target.find(L"about:") == 0;
                                        const bool isPage =
                                            target.find(L".html") != std::wstring::npos;
                                        const bool allowed = isBlank ||
                                            (target.find(L"file:") == 0 && isPage);

                                        LogLine("[nav] starting " + Narrow(target) +
                                                (allowed ? " (allow)" : " (BLOCK)"));

                                        if (!allowed)
                                            args->put_Cancel(TRUE);
                                        return S_OK;
                                    }).Get(), &tok);

                            webview_->add_NavigationCompleted(
                                Callback<ICoreWebView2NavigationCompletedEventHandler>(
                                    [](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT
                                    {
                                        BOOL ok = FALSE;
                                        COREWEBVIEW2_WEB_ERROR_STATUS st =
                                            COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
                                        args->get_IsSuccess(&ok);
                                        args->get_WebErrorStatus(&st);
                                        LogLine(std::string("[nav] completed ok=") + (ok ? "1" : "0") +
                                                " status=" + std::to_string(static_cast<int>(st)));
                                        return S_OK;
                                    }).Get(), &tok);

                            webview_->add_WebMessageReceived(
                                Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                    [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT
                                    {
                                        LPWSTR raw = nullptr;
                                        std::wstring payload;

                                        if (SUCCEEDED(args->TryGetWebMessageAsString(&raw)) && raw)
                                        {
                                            payload = raw;
                                            CoTaskMemFree(raw);
                                            raw = nullptr;
                                        }
                                        else if (SUCCEEDED(args->get_WebMessageAsJson(&raw)) && raw)
                                        {
                                            payload = raw;
                                            CoTaskMemFree(raw);
                                            raw = nullptr;
                                        }

                                        if (!payload.empty() && onMessage_)
                                        {
                                            LogLine("[ipc] << " + Narrow(payload));
                                            onMessage_(payload);
                                        }
                                        return S_OK;
                                    }).Get(), &tok);

                            ready_ = true;
                            if (hwnd_)
                                KillTimer(hwnd_, kTimerWatchdog);
                            LogLine("[wv2] ready (attempt=" + std::to_string(attempt_) + ")");
                            return S_OK;
                        }).Get());

                if (FAILED(hrController))
                {
                    RetryOrFail("controller-request");
                    return hrController;
                }
                return S_OK;
            }).Get());

    if (FAILED(hr))
        RetryOrFail("env-request");
}

void WebView2Window::ResizeWebView()
{
    if (!controller_ || !hwnd_)
        return;
    RECT rc;
    GetClientRect(hwnd_, &rc);
    controller_->put_Bounds(rc);
}

void WebView2Window::SetMessageCallback(MessageCallback cb)
{
    onMessage_ = std::move(cb);
}

void WebView2Window::RequestPage(const std::wstring& page)
{
    pendingPage_ = page;
    navAttempts_ = 0;
    if (hwnd_)
        SetTimer(hwnd_, kTimerNav, 250, nullptr);
    LogLine("[nav] request " + Narrow(page));
}

void WebView2Window::OnTimer()
{
    if (pendingPage_.empty())
    {
        KillTimer(hwnd_, kTimerNav);
        return;
    }

    if (!ready_)
    {
        if (++navAttempts_ > 200)
        {
            KillTimer(hwnd_, kTimerNav);
            LogLine("[nav] webview never became ready");
        }
        return;
    }

    if (Navigate(pendingPage_))
    {
        KillTimer(hwnd_, kTimerNav);
        pendingPage_.clear();
        return;
    }

    if (++navAttempts_ > 200)
    {
        KillTimer(hwnd_, kTimerNav);
        LogLine("[nav] navigate failed after retries");
    }
}

void WebView2Window::OnWatchdog()
{
    if (ready_)
    {
        if (hwnd_)
            KillTimer(hwnd_, kTimerWatchdog);
        return;
    }

    LogLine("[wv2] watchdog timeout on attempt=" + std::to_string(attempt_));
    RetryOrFail("watchdog-timeout");
}

bool WebView2Window::Navigate(const std::wstring& page)
{
    if (!ready_ || !webview_)
        return false;

    const std::wstring startPage = StartPagePath();
    const std::wstring baseDir = startPage.substr(0, startPage.rfind(L'\\'));
    const std::wstring filePath = baseDir + L"\\" + page;

    if (GetFileAttributesW(filePath.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        LogLine("[nav] missing file " + Narrow(filePath));
        return false;
    }

    std::wstring url = L"file:///" + filePath;
    for (size_t i = 0; i < url.size(); ++i)
    {
        if (url[i] == L'\\')
            url[i] = L'/';
    }

    const HRESULT hr = webview_->Navigate(url.c_str());
    LogLine("[nav] Navigate " + Narrow(url) + " hr=" + HexHr(hr));
    return SUCCEEDED(hr);
}

void WebView2Window::PostMessageJson(const std::string& json)
{
    if (!ready_ || !webview_ || !hwnd_)
    {
        LogLine("[ipc] >> dropped (not ready)");
        return;
    }

    if (GetCurrentThreadId() == uiThreadId_)
    {
        PostJsonNow(json);
        return;
    }

    std::string* payload = new std::string(json);
    if (!PostMessageW(hwnd_, kMsgPostJson, 0, reinterpret_cast<LPARAM>(payload)))
        delete payload;
}

void WebView2Window::PostJsonOnUiThread(const std::string& json)
{
    PostMessageJson(json);
}

void WebView2Window::PostJsonNow(const std::string& json)
{
    if (!webview_)
        return;

    const int len = MultiByteToWideChar(CP_UTF8, 0, json.c_str(), -1, nullptr, 0);
    if (len <= 1)
        return;

    std::wstring wide(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, json.c_str(), -1, &wide[0], len);

    const HRESULT hr = webview_->PostWebMessageAsJson(wide.c_str());
    LogLine("[ipc] >> " + json + " hr=" + HexHr(hr));
}

void WebView2Window::Close()
{
    if (hwnd_)
    {
        KillTimer(hwnd_, kTimerNav);
        KillTimer(hwnd_, kTimerWatchdog);
    }

    webview_.Reset();
    controller_.Reset();
    env_.Reset();
    ready_ = false;

    if (!dataDir_.empty())
    {
        DeleteTree(dataDir_);
        dataDir_.clear();
    }
}

}
