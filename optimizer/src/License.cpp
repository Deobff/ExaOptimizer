#include "License.h"
#include "Shell.h"
#include "Security.h"
#include "Hwid.h"

#include <winhttp.h>
#include <dpapi.h>
#include <shlobj.h>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shell32.lib")

namespace exa {

bool DpapiProtect(const std::string& plain, std::string* cipher)
{
    DATA_BLOB in{};
    in.pbData = (BYTE*)plain.data();
    in.cbData = (DWORD)plain.size();

    DATA_BLOB out{};
    if (!CryptProtectData(&in, nullptr, nullptr, nullptr, nullptr, 0, &out))
        return false;

    cipher->assign((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

bool DpapiUnprotect(const std::string& cipher, std::string* plain)
{
    DATA_BLOB in{};
    in.pbData = (BYTE*)cipher.data();
    in.cbData = (DWORD)cipher.size();

    DATA_BLOB out{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, 0, &out))
        return false;

    plain->assign((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

static bool GetTokenPath(std::wstring* path)
{
    wchar_t appdata[MAX_PATH] = {};
    if (SHGetFolderPathW(nullptr, 26 , nullptr, 0, appdata) < 0)
        return false;
    const std::wstring dir = std::wstring(appdata) + kAppDataFolder;
    CreateDirectoryW(dir.c_str(), nullptr);
    *path = dir + kTokenFile;
    return true;
}

bool SaveToken()
{
    std::wstring path;
    if (!GetTokenPath(&path))
        return false;

    std::lock_guard<std::mutex> lock(G().mtxToken);

    json j;
    j["token"]      = G().token;
    j["expires_at"] = G().licenseExpiresAt;
    j["last_valid"] = (long long)G().lastValidTime;
    j["username"]   = G().username;
    j["prefix"]     = G().prefix;
    j["versions"]   = G().versions;
    const std::string plain = j.dump();

    std::string cipher;
    if (!DpapiProtect(plain, &cipher))
        return false;

    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    DWORD written = 0;
    WriteFile(h, cipher.data(), (DWORD)cipher.size(), &written, nullptr);
    CloseHandle(h);
    return true;
}

bool LoadToken()
{
    std::wstring path;
    if (!GetTokenPath(&path))
        return false;

    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    LARGE_INTEGER size{};
    GetFileSizeEx(h, &size);
    if (size.QuadPart <= 0 || size.QuadPart > 0x3FFF)
    {
        CloseHandle(h);
        return false;
    }

    std::string cipher((size_t)size.QuadPart, 0);
    DWORD read = 0;
    ReadFile(h, &cipher[0], (DWORD)cipher.size(), &read, nullptr);
    CloseHandle(h);

    std::string plain;
    if (!DpapiUnprotect(cipher, &plain))
        return false;

    json j = json::parse(plain, nullptr, false);
    if (j.is_discarded())
        return false;

    std::lock_guard<std::mutex> lock(G().mtxToken);
    G().token            = j.value("token", std::string());
    G().licenseExpiresAt = j.value("expires_at", 0u);
    G().lastValidTime    = j.value("last_valid", (long long)0);
    G().username         = j.value("username", std::string());
    G().prefix           = j.value("prefix", std::string());
    G().versions.clear();
    if (j.contains("versions") && j["versions"].is_array())
    {
        for (auto& v : j["versions"])
            if (v.is_string())
                G().versions.push_back(v.get<std::string>());
    }

    return !G().token.empty();
}

std::string HttpPostJson(const std::string& body)
{
    std::string result;

    HINTERNET session = WinHttpOpen(L"ExaV5/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        return result;

    WinHttpSetTimeouts(session, 5000, 10000, 10000, 15000);

    HINTERNET conn = WinHttpConnect(session, kServerHost, kServerPort, 0);
    if (!conn) { WinHttpCloseHandle(session); return result; }

    HINTERNET req = WinHttpOpenRequest(conn, L"POST", kApiValidate, nullptr,
                                       WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!req) { WinHttpCloseHandle(conn); WinHttpCloseHandle(session); return result; }

    LPCWSTR headers = L"Content-Type: application/json\r\n";
    if (WinHttpSendRequest(req, headers, (DWORD)-1,
                           (LPVOID)body.data(), (DWORD)body.size(),
                           (DWORD)body.size(), 0) &&
        WinHttpReceiveResponse(req, nullptr))
    {
        for (;;)
        {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0)
                break;

            std::vector<char> chunk(avail, 0);
            DWORD read = 0;
            if (!WinHttpReadData(req, chunk.data(), avail, &read) || read == 0)
                break;
            result.append(chunk.data(), read);
        }
    }

    WinHttpCloseHandle(req);
    WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return result;
}

LicenseResult ValidateLicense()
{
    LicenseResult lr;

    if (kDeveloperMode)
    {
        G().username = kDeveloperName;
        G().prefix   = kDeveloperPrefix;
        G().licensed = true;
        lr.valid     = true;
        return lr;
    }

    const VmReport     vm  = CheckVirtualMachine();
    const DebugReport  dbg = CheckDebugger();

    HwidSources sources;
    sources.mobo    = G().srcMobo;
    sources.cpuid   = G().srcCpuid;
    sources.disk    = G().srcDisk;
    sources.winGuid = G().srcWinGuid;

    const int64_t ticks = (int64_t)(GetTickCount64());

    char nonce[33] = {};
    for (int i = 0; i < 8; ++i)
        sprintf_s(nonce + i * 4, 5, "%04X", rand() & 0xFFFF);

    const std::string joined = BuildJoinedSources(sources);
    const std::string signPayload = ComputeHwid(G().srcMobo) + "|" + joined + "|" + nonce;

    static const std::string kSignKey = "EXA-V5-SIGN-KEY";
    const std::string sig = HmacSha256Hex(kSignKey, signPayload);

    json body;
    body["hwid_sources"]["mobo"]     = sources.mobo;
    body["hwid_sources"]["cpuid"]    = sources.cpuid;
    body["hwid_sources"]["disk"]     = sources.disk;
    body["hwid_sources"]["win_guid"] = sources.winGuid;
    body["version"]   = "V5";
    body["timestamp"] = ticks;
    body["nonce"]     = nonce;
    body["sig"]       = sig;
    body["flags"]["vm_detected"]          = vm.detected;
    body["flags"]["debugger_detected"]    = dbg.debuggerDetected;
    body["flags"]["suspicious_processes"] = dbg.suspiciousProcesses;

    const std::string raw = HttpPostJson(body.dump());
    if (raw.empty())
        return lr;

    json resp = json::parse(raw, nullptr, false);
    if (resp.is_discarded())
        return lr;

    if (resp.value("status", std::string()) == "BANNED")
    {
        lr.valid   = false;
        lr.message = "BANNED";
        G().licensed = false;
        return lr;
    }

    lr.valid = resp.value("valid", false);

    G().token            = resp.value("token", std::string());
    G().licenseExpiresAt = resp.value("expires_at", 0u);
    G().lastValidTime    = resp.value("last_valid", (long long)0);
    G().username         = resp.value("username", std::string());
    G().prefix           = resp.value("prefix", std::string());
    G().versions.clear();
    if (resp.contains("versions") && resp["versions"].is_array())
    {
        for (auto& v : resp["versions"])
            if (v.is_string())
                G().versions.push_back(v.get<std::string>());
    }

    if (lr.valid)
    {
        G().licensed = true;
        G().offlineGraceUsed = false;
        G().licenseValidUntilTick = (int64_t)GetTickCount64() +
                                    (int64_t)(G().licenseExpiresAt) * 1000;
        SaveToken();
    }
    else
    {
        G().licensed = false;
        lr.message = resp.value("message", std::string("License not valid"));
    }

    return lr;
}

std::string GetServerUrl()
{
    if (kDeveloperMode)
        return std::string();

    static const std::string kUrl =
        std::string("http://") + "112.126.62.145" + ":" + std::to_string(kServerPort);
    return kUrl;
}

bool IsLicensedNow()
{
    if (kDeveloperMode)
        return true;

    if (!G().licensed.load())
        return false;
    if (!G().offlineGraceUsed.load())
        return true;

    const int64_t nowTick = (int64_t)GetTickCount64();
    return nowTick < G().licenseValidUntilTick.load();
}

}
