#include "common.h"
#include "Hwid.h"
#include "Security.h"
#include "License.h"
#include "Pages.h"
#include "Ipc.h"
#include "WebView2Host.h"

#include <aclapi.h>
#include <thread>

#pragma comment(lib, "advapi32.lib")

using namespace exa;

static bool IsRunAsAdmin()
{
    BOOL isMember = FALSE;
    PSID adminSid = nullptr;

    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuthority, 2,
                                 SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS,
                                 0, 0, 0, 0, 0, 0, &adminSid))
    {
        CheckTokenMembership(nullptr, adminSid, &isMember);
        FreeSid(adminSid);
    }
    return isMember != FALSE;
}

static void LicenseRefreshThread()
{
    while (true)
    {
        Sleep(5 * 60 * 1000);
        ValidateLicense();
    }
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nShowCmd)
{
    const HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    LogLine("[main] start");
    LogLine(std::string("[main] anti-analysis=") + (kEnableAntiAnalysis ? "on" : "off"));

    HANDLE hSingleton = CreateMutexW(nullptr, TRUE, L"Local\\ExaV5OptimizerSingleton");
    if (hSingleton != nullptr && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        HWND existing = FindWindowW(kWindowClass, nullptr);
        if (existing != nullptr)
        {
            ShowWindow(existing, SW_RESTORE);
            SetForegroundWindow(existing);
        }
        LogLine("[main] another instance is running, exit");
        return 0;
    }

#ifndef EXA_SKIP_ADMIN
    if (!IsRunAsAdmin())
    {
        MessageBoxA(nullptr, "Please run this program as Administrator!",
                    "Admin Required", MB_ICONERROR);
        return 1;
    }
#endif

    if (!VerifyImageTextSection())
    {

        G().licensed = false;
    }

    const HwidSources sources = CollectHwidSources();
    G().srcMobo    = sources.mobo;
    G().srcCpuid   = sources.cpuid;
    G().srcDisk    = sources.disk;
    G().srcWinGuid = sources.winGuid;
    G().hwid       = ComputeHwid(G().srcMobo);
    LogLine("[main] hwid=" + G().hwid);

    if (kDeveloperMode)
    {
        G().username         = kDeveloperName;
        G().prefix           = kDeveloperPrefix;
        G().licensed         = true;
        G().offlineGraceUsed = false;
    }
    else
    {
        LoadToken();

        const LicenseResult lr = ValidateLicense();
        if (!lr.valid)
        {
            const int64_t nowTicks100ns = (int64_t)GetTickCount64() * 10000;
            if (!G().token.empty() &&
                G().lastValidTime != 0 &&
                (nowTicks100ns - G().lastValidTime) < kOfflineGraceMs * 10000)
            {
                G().offlineGraceUsed = true;
                G().licensed = true;
            }
        }
    }

    std::wstring pagesDir;
    if (!PreparePages(&pagesDir))
    {
        LogLine("[main] PreparePages failed");
        return 1;
    }
    LogLine("[main] pages at " + Narrow(pagesDir));

    if (!Window().Create(hInstance, kAppName, 1300, 900))
    {
        LogLine("[main] Create window failed");
        return 0;
    }

    Window().SetMessageCallback([](const std::wstring& w) {
        HandleWebMessage(w);
    });

    if (!Window().InitWebView2())
        LogLine("[main] InitWebView2 failed");

    if (!kDeveloperMode)
        std::thread(LicenseRefreshThread).detach();
    if (kEnableAntiAnalysis)
        std::thread(SecurityWatchdogThread).detach();

    const wchar_t* firstPage = kDeveloperMode ? L"index.html" : L"start.html";
    Window().RequestPage(firstPage);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    LogLine("[main] message loop exited");
    Window().Close();
    if (SUCCEEDED(hrCom) || hrCom == S_FALSE)
        CoUninitialize();
    return (int)msg.wParam;
}
