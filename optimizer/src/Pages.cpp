#include "Pages.h"
#include "License.h"

namespace exa {

static std::wstring g_pagesDir;

struct PageRes { int id; const char* name; };

static const PageRes kPages[] = {
    { 101, "start.html" },
    { 102, "login.html" },
    { 103, "index.html" },
};

static bool LoadResourceBytes(int resId, std::string* out)
{
    HMODULE mod = GetModuleHandleW(nullptr);

    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!res)
        return false;

    HGLOBAL glob = LoadResource(mod, res);
    if (!glob)
        return false;

    const DWORD size = SizeofResource(mod, res);
    const void* data = LockResource(glob);
    if (!data || size == 0)
        return false;

    out->assign((const char*)data, size);
    return true;
}

static void WriteFileBytes(const std::wstring& path, const std::string& data)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    DWORD written = 0;
    WriteFile(h, data.data(), (DWORD)data.size(), &written, nullptr);
    CloseHandle(h);
}

bool PreparePages(std::wstring* outDir)
{
    wchar_t tmp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp);

    g_pagesDir = std::wstring(tmp);
    while (!g_pagesDir.empty() && g_pagesDir.back() == L'\\')
        g_pagesDir.pop_back();
    g_pagesDir += kAppDataFolder;

    CreateDirectoryW(g_pagesDir.c_str(), nullptr);

    for (const PageRes& page : kPages)
    {
        std::string bytes;
        if (!LoadResourceBytes(page.id, &bytes))
            return false;

        int wlen = MultiByteToWideChar(CP_ACP, 0, page.name, -1, nullptr, 0);
        std::wstring name((size_t)wlen, 0);
        MultiByteToWideChar(CP_ACP, 0, page.name, -1, &name[0], wlen);

        std::wstring path = g_pagesDir + L"\\" + name;

        if (strcmp(page.name, "index.html") == 0)
        {
            const std::string token = "%%EXA_SERVER_URL%%";
            const std::string url = GetServerUrl();
            size_t pos;
            while ((pos = bytes.find(token)) != std::string::npos)
                bytes.replace(pos, token.size(), url);
        }

        WriteFileBytes(path, bytes);
    }

    if (outDir)
        *outDir = g_pagesDir;
    return true;
}

std::wstring StartPagePath()
{
    return g_pagesDir + L"\\start.html";
}

}
