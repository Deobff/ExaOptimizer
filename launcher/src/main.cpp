#include "common.h"
#include "hwid.h"
#include "http.h"
#include "jsonlite.h"
#include "filesys.h"
#include "shellzip.h"
#include "ui.h"

#include <shellapi.h>
#include <cstdlib>

using namespace exa;

static std::wstring ReadLocalVersion(const std::wstring& versionPath)
{
    return ReadSmallTextFile(versionPath);
}

static bool DownloadAndExtract(const std::wstring& baseDir,
                               const std::wstring& zipName,
                               const std::wstring& versionPath,
                               const std::wstring& currentVersion,
                               const std::wstring& hwid)
{
    SetStatusText(L"Downloading EXA Optimizer...");
    SetProgressPos(0);
    PumpAndRefresh();

    const std::wstring dlUrl = BuildApiUrl(kApiDownload, hwid);

    HttpResponse dl;
    if (!HttpGet(dlUrl, &dl, true) || dl.status != 200)
    {
        SetStatusText(L"Download failed - launching existing...");
        PumpAndRefresh();
        return false;
    }

    SetProgressPos(100);
    SetStatusText(L"Extracting...");
    PumpAndRefresh();

    const std::wstring zipPath = JoinPath(baseDir, zipName);

    HANDLE h = CreateFileW(zipPath.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, 0, nullptr);
    bool updated = false;

    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        WriteFile(h, dl.body.data(), (DWORD)dl.body.size(), &written, nullptr);
        CloseHandle(h);

        const bool extracted = ExtractZipWithShell(zipPath, baseDir);
        const std::wstring exePath = JoinPath(baseDir, kExeFileName);

        if (!extracted || GetFileAttributesW(exePath.c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            SetStatusText(L"Extraction failed - launching existing...");
        }
        else
        {
            WriteTextFileUtf8(versionPath, currentVersion);
            SetStatusText(L"Update complete!");
            SetProgressPos(100);
            updated = true;
        }
        PumpAndRefresh();
    }

    DeleteFileW(zipPath.c_str());
    return updated;
}

static void LaunchPayload(const std::wstring& baseDir, const std::wstring& exePath)
{
    SetStatusText(L"Launching EXA V5...");
    PumpAndRefresh();
    Sleep(300);

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize       = sizeof(sei);
    sei.lpVerb       = L"runas";
    sei.lpFile       = exePath.c_str();
    sei.lpDirectory  = baseDir.c_str();
    sei.nShow        = SW_SHOWNORMAL;
    sei.fMask        = SEE_MASK_FLAG_NO_UI;

    if (!ShellExecuteExW(&sei) && GetLastError() != ERROR_CANCELLED)
        MessageBoxW(nullptr, L"Failed to launch ExaV5.exe.", kWindowTitle, MB_ICONERROR);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int)
{

    std::wstring appData;
    std::wstring baseDir;
    if (GetAppDataPath(&appData))
    {
        baseDir = JoinPath(appData, kAppFolderName);
        CreateDirectoryW(baseDir.c_str(), nullptr);
    }

    const std::wstring versionPath = JoinPath(baseDir, kVersionFileName);
    const std::wstring exePath     = JoinPath(baseDir, kExeFileName);

    const std::wstring hwid = ComputeHwid();

    CreateLauncherWindow(hInstance);
    SetStatusText(L"Checking for updates...");
    SetProgressPos(0);
    PumpAndRefresh();

    const std::wstring url = BuildApiUrl(kApiVersion, hwid);

    HttpResponse resp;
    if (!HttpGet(url, &resp, false) || resp.status != 200)
    {

        if (GetFileAttributesW(exePath.c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            DestroyWindow(g_hwndMain);
            MessageBoxW(nullptr,
                        L"Cannot connect to update server and no local install found.\n"
                        L"\n"
                        L"Check your network connection and try again.",
                        kWindowTitle, MB_ICONERROR);
            return 1;
        }
        SetStatusText(L"Offline - launching cached version...");
        PumpAndRefresh();
        Sleep(800);
    }
    else
    {

        const std::string body(resp.body.begin(), resp.body.end());

        const std::string version  = ExtractJsonStringValue(body, kJsonKeyVersion);
        const std::string filename = ExtractJsonStringValue(body, kJsonKeyFilename);
        const std::string role     = ExtractJsonStringValue(body, kJsonKeyRole);

        std::wstring zipName = kDefaultZipName;
        if (!filename.empty())
            zipName = Widen(filename);

        const std::wstring currentVersion = Widen(version);

        std::wstring activeVersionPath = versionPath;
        if (role.find("Beta") != std::string::npos)
            activeVersionPath = JoinPath(baseDir, kBetaVersionFileName);

        const std::wstring localVersion = ReadLocalVersion(activeVersionPath);

        bool needUpdate = false;
        if (!currentVersion.empty())
            needUpdate = _wtoi(currentVersion.c_str()) > _wtoi(localVersion.c_str());
        if (GetFileAttributesW(exePath.c_str()) == INVALID_FILE_ATTRIBUTES)
            needUpdate = true;

        if (needUpdate && !currentVersion.empty())
        {
            DownloadAndExtract(baseDir, zipName, activeVersionPath, currentVersion, hwid);
            Sleep(500);
            PumpAndRefresh();
        }
    }

    if (GetFileAttributesW(exePath.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        LaunchPayload(baseDir, exePath);
        DestroyWindow(g_hwndMain);
        return 0;
    }

    DestroyWindow(g_hwndMain);
    MessageBoxW(nullptr,
                L"ExaV5.exe not found. Update may have failed.\n"
                L"\n"
                L"Try running the launcher again.",
                kWindowTitle, MB_ICONERROR);
    return 1;
}
