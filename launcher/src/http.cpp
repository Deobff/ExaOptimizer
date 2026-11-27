#include "http.h"
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")

namespace exa {

std::wstring BuildApiUrl(const std::wstring& basePath, const std::wstring& hwid)
{
    if (hwid.empty())
        return basePath;
    return basePath + kHwidQuery + hwid;
}

bool HttpGet(const std::wstring& path, HttpResponse* out, bool reportProgress)
{
    out->status = 0;
    out->body.clear();
    out->contentLength = 0;

    HINTERNET hSession = WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_NO_PROXY,
                                     WINHTTP_NO_PROXY_NAME,
                                     WINHTTP_NO_PROXY_BYPASS, 0);
    if (hSession == nullptr)
        return false;

    HINTERNET hConnect = WinHttpConnect(hSession, kServerHost, kServerPort, 0);
    if (hConnect == nullptr)
    {
        WinHttpCloseHandle(hSession);
        return false;
    }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(),
                                            nullptr, WINHTTP_NO_REFERER,
                                            WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (hRequest == nullptr)
    {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    WinHttpSetTimeouts(hRequest, 10000, 10000, 15000, 30000);

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, nullptr))
    {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD status = 0;
    DWORD dwLen = sizeof(status);
    WinHttpQueryHeaders(hRequest, 0x20000013, WINHTTP_HEADER_NAME_BY_INDEX,
                        &status, &dwLen, WINHTTP_NO_HEADER_INDEX);
    out->status = status;

    DWORD contentLength = 0;
    DWORD dwLen2 = sizeof(contentLength);
    if (WinHttpQueryHeaders(hRequest, 0x20000005, WINHTTP_HEADER_NAME_BY_INDEX,
                            &contentLength, &dwLen2, WINHTTP_NO_HEADER_INDEX))
    {
        out->contentLength = contentLength;
        out->body.reserve(contentLength);
    }

    BYTE  chunk[8192];
    DWORD received = 0;
    DWORD total    = 0;
    for (;;)
    {
        DWORD dwRead = 0;
        if (!WinHttpReadData(hRequest, chunk, sizeof(chunk), &dwRead) || dwRead == 0)
            break;

        out->body.insert(out->body.end(), chunk, chunk + dwRead);
        total += dwRead;
        received++;

        if (reportProgress && out->contentLength != 0)
        {

            const int percent = static_cast<int>(
                100ull * total / static_cast<unsigned int>(out->contentLength));
            SetProgressPos(percent);
            PumpMessages();
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return true;
}

}
