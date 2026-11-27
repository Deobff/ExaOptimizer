#include "Shell.h"

namespace exa {

static void LaunchCmd(const std::string& cmd, bool timed, bool* okOut)
{
    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi = {};
    std::string full = "cmd.exe /C " + cmd + " >nul 2>&1";
    std::vector<char> buf(full.begin(), full.end());
    buf.push_back('\0');

    const BOOL created = CreateProcessA(
        nullptr, buf.data(), nullptr, nullptr, FALSE,
        CREATE_NO_WINDOW,
        nullptr, nullptr, &si, &pi);

    if (created)
    {

        const DWORD wait = WaitForSingleObject(pi.hProcess, timed ? 0x2710u : INFINITE);
        if (timed && wait == WAIT_TIMEOUT)
        {
            OutputDebugStringA(("[EXA] Command timed out: " + cmd).c_str());
            TerminateProcess(pi.hProcess, 1);
        }
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        if (okOut)
            *okOut = (wait == WAIT_OBJECT_0);
        return;
    }

    OutputDebugStringA(("[EXA] CreateProcess failed: " + cmd).c_str());
    if (okOut)
        *okOut = false;
}

void RunCommandSync(const std::string& cmd)
{
    bool ok = false;
    LaunchCmd(cmd, false, &ok);
}

bool RunCommandTimed(const std::string& cmd)
{
    bool ok = false;
    LaunchCmd(cmd, true, &ok);
    return ok;
}

void RunCommandList(const char* const* list, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        RunCommandSync(list[i]);
}

void RenewNetwork()
{
    RunCommandSync("ipconfig /release");
    RunCommandSync("ipconfig /renew");
    RunCommandSync(
        "powershell.exe -Command \"$adaptor = Get-WmiObject Win32_NetworkAdapter "
        "-Filter 'NetConnectionStatus = 2'; $adaptor.Disable(); $adaptor.Enable()\"");
    Sleep(2000);
}

}
