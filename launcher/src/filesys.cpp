#include "filesys.h"
#include <shlobj.h>

#pragma comment(lib, "shell32.lib")

namespace exa {

bool GetAppDataPath(std::wstring* outPath)
{
    wchar_t buffer[MAX_PATH] = {};

    if (SHGetFolderPathW(nullptr, 26, nullptr, 0, buffer) < 0)
        return false;
    *outPath = buffer;
    return true;
}

std::wstring JoinPath(const std::wstring& dir, const std::wstring& name)
{
    return dir + name;
}

std::wstring ReadSmallTextFile(const std::wstring& path)
{
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE)
        return std::wstring();

    char  buffer[256] = {};
    DWORD bytesRead = 0;
    ReadFile(hFile, buffer, 0xFF, &bytesRead, nullptr);
    CloseHandle(hFile);

    if (bytesRead >= 0x100)
        return std::wstring();

    buffer[bytesRead] = 0;

    for (int i = static_cast<int>(strlen(buffer)); i > 0; --i)
    {
        const unsigned char ch = static_cast<unsigned char>(buffer[i - 1]);
        if (ch > 0x20)
            break;
        if (ch != ' ' && ch != '\n' && ch != '\r')
            break;
        buffer[i - 1] = 0;
    }

    const int cch = MultiByteToWideChar(CP_UTF8, 0, buffer, -1, nullptr, 0);
    if (cch <= 1)
        return std::wstring();

    std::wstring result(static_cast<size_t>(cch - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, buffer, -1, &result[0], cch);
    return result;
}

bool WriteTextFileUtf8(const std::wstring& path, const std::wstring& text)
{
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    const int cb = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1,
                                       nullptr, 0, nullptr, nullptr);
    if (cb > 0)
    {
        std::vector<char> narrow(static_cast<size_t>(cb));
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1,
                            narrow.data(), cb, nullptr, nullptr);
        DWORD written = 0;

        WriteFile(hFile, narrow.data(), static_cast<DWORD>(cb - 1), &written, nullptr);
    }

    CloseHandle(hFile);
    return true;
}

}
