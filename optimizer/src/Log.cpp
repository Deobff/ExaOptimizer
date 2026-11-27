#include "common.h"

namespace exa {

std::string Narrow(const std::wstring& text)
{
    if (text.empty())
        return std::string();

    const int len = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1)
        return std::string();

    std::string out(static_cast<size_t>(len - 1), 0);
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &out[0], len, nullptr, nullptr);
    return out;
}

void LogLine(const std::string& line)
{
    static std::mutex mtx;
    std::lock_guard<std::mutex> lock(mtx);

    wchar_t tmp[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tmp) == 0)
        return;

    const std::wstring dir = std::wstring(tmp) + L"ExaV5";
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring path = dir + L"\\exa.log";

    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA,
                           FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;

    SYSTEMTIME st = {};
    GetLocalTime(&st);

    char head[48] = {};
    sprintf_s(head, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

    const std::string out = std::string(head) + line + "\r\n";
    DWORD written = 0;
    WriteFile(h, out.data(), static_cast<DWORD>(out.size()), &written, nullptr);
    CloseHandle(h);
}

}
