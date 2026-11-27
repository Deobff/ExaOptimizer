#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace exa {

extern HWND   g_hwndMain;
extern HWND   g_hwndStatus;
extern HWND   g_hwndProgress;
extern HBRUSH g_hbrBackground;

void PumpMessages();

void SetStatusText(const wchar_t* text);
void SetProgressPos(int percent);
void PumpAndRefresh();

std::wstring Widen(const std::string& text);

constexpr wchar_t kServerHost[]   = L"112.126.62.145";
constexpr unsigned short kServerPort = 3000;
constexpr wchar_t kUserAgent[]    = L"ExaV5Launcher/1.0";

constexpr wchar_t kApiVersion[]   = L"/exa/api/version";
constexpr wchar_t kApiDownload[]  = L"/exa/download/latest";
constexpr wchar_t kHwidQuery[]    = L"?hwid=";

constexpr wchar_t kDefaultZipName[] = L"ExaV5.zip";
constexpr wchar_t kAppFolderName[]  = L"\\ExaV5";
constexpr wchar_t kVersionFileName[]     = L"\\version.txt";
constexpr wchar_t kBetaVersionFileName[] = L"\\version_beta.txt";
constexpr wchar_t kExeFileName[]    = L"\\ExaV5.exe";

constexpr wchar_t kWindowClassName[] = L"ExaV5Launcher";
constexpr wchar_t kWindowTitle[]     = L"EXA V5";
constexpr wchar_t kFontName[]        = L"Segoe UI";
constexpr wchar_t kRoleBeta[]        = L"Beta";

constexpr char kJsonKeyVersion[]  = "version";
constexpr char kJsonKeyFilename[] = "filename";
constexpr char kJsonKeyRole[]     = "role";

}
