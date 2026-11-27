#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wrl.h>
#include <string>
#include <vector>
#include <array>
#include <atomic>
#include <mutex>
#include <functional>
#include <cstdint>

#include <nlohmann/json.hpp>

namespace exa {

using json = nlohmann::json;

constexpr wchar_t kAppName[]        = L"EXA V5 Network Optimizer";
constexpr wchar_t kWindowClass[]    = L"ExaV5Window";
constexpr wchar_t kVersionTag[]     = L"V5";
constexpr char    kUserAgent[]      = "ExaV5/2.0";
constexpr wchar_t kServerHost[]     = L"112.126.62.145";
constexpr unsigned short kServerPort = 3000;
constexpr wchar_t kApiValidate[]    = L"/exa/api/validate";
constexpr wchar_t kApiAnnounce[]    = L"/exa/api/announcement";

constexpr wchar_t kAppDataFolder[]  = L"\\ExaV5";
constexpr wchar_t kTokenFile[]      = L"\\token.dat";
constexpr wchar_t kServerUrlToken[] = L"%%EXA_SERVER_URL%%";

constexpr int64_t kOfflineGraceMs = 0xF731400;

constexpr bool kDeveloperMode     = true;

constexpr bool kEnableAntiAnalysis = false;
constexpr char kDeveloperName[]   = "Developer";
constexpr char kDeveloperPrefix[] = "DEV";

struct Globals {
    std::string  hwid;
    std::string  srcMobo;
    std::string  srcCpuid;
    std::string  srcDisk;
    std::string  srcWinGuid;

    std::string  username;
    std::string  prefix;
    std::vector<std::string> versions;

    std::string  token;
    uint32_t     licenseExpiresAt = 0;
    int64_t      lastValidTime    = 0;

    std::atomic<bool> licensed{false};
    std::atomic<bool> offlineGraceUsed{false};
    std::atomic<int64_t> licenseValidUntilTick{0};

    std::string  serverUrl;
    int          currentMode = 1;
    int          tuningLevel = 0;

    std::mutex   mtxToken;
};

Globals& G();

void PushStatus(const std::string& status);

void LogLine(const std::string& line);

std::string Narrow(const std::wstring& text);

}
