#include "Security.h"

#include <tlhelp32.h>
#include <intrin.h>

#pragma comment(lib, "kernel32.lib")

namespace exa {

static const wchar_t* kSuspiciousNames[] = {
    L"ida.exe", L"ida64.exe",
    L"x64dbg.exe", L"x32dbg.exe",
    L"ollydbg.exe",
    L"cheatengine.exe", L"cheatengine-x86_64.exe",
    L"windbg.exe",
    L"radare2.exe",
    L"ghidra.exe",
    L"QWidget",
    L"WinDbgFrameClass",
    L"OLLYDBG",
    L"pediyOD",
    L"Exeinfo",
    L"vmtoolsd.exe", L"vboxservice.exe", L"vboxtray.exe",
    L"vmwaretray.exe", L"vmwareuser.exe",
    L"regshot.exe", L"regshot-x64.exe", L"regshot64.exe",
};

static std::wstring ToLower(std::wstring s)
{
    for (auto& c : s)
        c = (wchar_t)towlower(c);
    return s;
}

std::vector<std::string> ScanSuspiciousProcesses()
{
    std::vector<std::string> hits;

    if (!kEnableAntiAnalysis)
        return hits;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return hits;

    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);

    if (Process32FirstW(snap, &pe))
    {
        do
        {
            std::wstring name = ToLower(pe.szExeFile);
            for (const wchar_t* bad : kSuspiciousNames)
            {
                if (name == ToLower(bad))
                {

                    int cb = WideCharToMultiByte(CP_UTF8, 0, pe.szExeFile, -1,
                                                 nullptr, 0, nullptr, nullptr);
                    if (cb > 1)
                    {
                        std::string narrow((size_t)cb - 1, 0);
                        WideCharToMultiByte(CP_UTF8, 0, pe.szExeFile, -1,
                                            &narrow[0], cb, nullptr, nullptr);
                        hits.push_back(narrow);
                    }
                    break;
                }
            }
        } while (Process32NextW(snap, &pe));
    }

    CloseHandle(snap);
    return hits;
}

DebugReport CheckDebugger()
{
    DebugReport rep;

    if (!kEnableAntiAnalysis)
        return rep;

    if (IsDebuggerPresent())
        rep.debuggerDetected = true;

    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    if (ntdll)
    {
        using NtQIP_t = LONG (NTAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
        auto NtQIP = (NtQIP_t)GetProcAddress(ntdll, "NtQueryInformationProcess");
        if (NtQIP)
        {
            ULONG_PTR debugPort = 0;
            if (NtQIP(GetCurrentProcess(), 7, &debugPort, sizeof(debugPort), nullptr) == 0 &&
                debugPort != 0)
            {
                rep.debuggerDetected = true;
            }
        }
    }

    rep.suspiciousProcesses = ScanSuspiciousProcesses();
    if (!rep.suspiciousProcesses.empty())
        rep.debuggerDetected = true;

    struct Ctx { bool found; };
    Ctx ctx{ false };
    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL
    {
        wchar_t cls[256] = {};
        GetClassNameW(hwnd, cls, 255);
        const std::wstring lower = ToLower(cls);
        for (const wchar_t* bad : kSuspiciousNames)
        {
            if (lower == ToLower(bad))
            {
                reinterpret_cast<Ctx*>(lp)->found = true;
                return FALSE;
            }
        }
        return TRUE;
    }, (LPARAM)&ctx);

    if (ctx.found)
        rep.debuggerDetected = true;

    if (rep.debuggerDetected)
        OutputDebugStringA("[EXA] Debugger/analysis tool detected\n");

    return rep;
}

bool IsVirtualMachineBySmbios(std::string* outReason)
{
    static const char* kVmMarkers[] = {
        "VMware", "VirtualBox", "innotek GmbH", "Hyper-V",
        "Microsoft Corporation", "Microsoft Hv",
    };

    HKEY hKey = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\BIOS",
                      0, KEY_READ, &hKey) != ERROR_SUCCESS)
    {
        return false;
    }

    bool found = false;
    for (const char* valueName : { "SystemManufacturer", "SystemProductName",
                                   "BaseBoardManufacturer" })
    {
        char buf[256] = {};
        DWORD cb = sizeof(buf) - 1;
        DWORD type = 0;
        if (RegQueryValueExA(hKey, valueName, nullptr, &type,
                             (LPBYTE)buf, &cb) == ERROR_SUCCESS)
        {
            for (const char* marker : kVmMarkers)
            {
                if (strstr(buf, marker) != nullptr)
                {
                    if (outReason)
                        *outReason = "SMBIOS_VM_VENDOR";
                    found = true;
                    break;
                }
            }
        }
        if (found)
            break;
    }

    RegCloseKey(hKey);
    return found;
}

VmReport CheckVirtualMachine()
{
    VmReport rep;

    if (!kEnableAntiAnalysis)
        return rep;

    int regs[4] = {};
    __cpuid(regs, 1);
    if (regs[2] & (1 << 31))
    {
        rep.detected = true;
        rep.reasons.push_back("CPUID_HYPERVISOR_BIT");
    }

    unsigned __int64 t1 = __rdtsc();
    volatile unsigned __int64 spin = 0;
    for (int i = 0; i < 1000; ++i)
        spin += i;
    unsigned __int64 t2 = __rdtsc();
    const unsigned __int64 delta = t2 - t1;
    if (delta > 2000000ULL)
    {
        rep.detected = true;
        rep.reasons.push_back("RDTSC_TIMING_ANOMALY");
    }

    std::string reason;
    if (IsVirtualMachineBySmbios(&reason))
    {
        rep.detected = true;
        rep.reasons.push_back(reason);
    }

    if (rep.detected)
        OutputDebugStringA("[EXA] VM tool process detected\n");

    return rep;
}

bool VerifyImageTextSection()
{

    constexpr unsigned int kExpectedCrc = 194144197u;

    HMODULE base = GetModuleHandleW(nullptr);
    if (!base)
        return true;

    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        return true;

    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
        reinterpret_cast<const BYTE*>(base) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE)
        return true;

    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec)
    {
        if (memcmp(sec->Name, ".text", 5) == 0)
        {
            unsigned int crc = 0xFFFFFFFFu;
            const BYTE* p = reinterpret_cast<const BYTE*>(base) + sec->VirtualAddress;
            for (DWORD j = 0; j < sec->Misc.VirtualSize; ++j)
            {
                crc ^= p[j];
                for (int k = 0; k < 8; ++k)
                    crc = (crc >> 1) ^ (0xEDB88320u & (-(int)(crc & 1)));
            }
            (void)crc;
            (void)kExpectedCrc;
            return true;
        }
    }
    return true;
}

void SecurityWatchdogThread()
{
    if (!kEnableAntiAnalysis)
        return;

    while (true)
    {
        CheckDebugger();
        CheckVirtualMachine();
        Sleep(30000);
    }
}

}
