#include "Hwid.h"

#include <bcrypt.h>
#include <intrin.h>
#include <winioctl.h>
#include <ntddstor.h>
#include <comdef.h>
#include <wbemidl.h>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace exa {

Globals& G()
{
    static Globals g;
    return g;
}

std::string QueryBaseboardSerial()
{
    std::string result;

    const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool needUninit = (hrInit == S_OK || hrInit == S_FALSE);

    IWbemLocator* pLoc = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_IWbemLocator, (void**)&pLoc)) && pLoc)
    {
        IWbemServices* pSvc = nullptr;
        BSTR ns = SysAllocString(L"ROOT\\CIMV2");
        if (SUCCEEDED(pLoc->ConnectServer(ns, nullptr, nullptr, nullptr, 0,
                                          nullptr, nullptr, &pSvc)) && pSvc)
        {
            CoSetProxyBlanket(pSvc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                              RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                              nullptr, EOAC_NONE);

            IEnumWbemClassObject* pEnum = nullptr;
            BSTR wql   = SysAllocString(L"WQL");
            BSTR query = SysAllocString(L"SELECT SerialNumber FROM Win32_BaseBoard");
            if (SUCCEEDED(pSvc->ExecQuery(wql, query,
                                          WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                                          nullptr, &pEnum)) && pEnum)
            {
                IWbemClassObject* pObj = nullptr;
                ULONG returned = 0;
                if (pEnum->Next(WBEM_INFINITE, 1, &pObj, &returned) == S_OK &&
                    returned != 0 && pObj)
                {
                    VARIANT vt;
                    VariantInit(&vt);
                    if (SUCCEEDED(pObj->Get(L"SerialNumber", 0, &vt, nullptr, nullptr)) &&
                        vt.vt == VT_BSTR && vt.bstrVal)
                    {
                        _bstr_t b(vt.bstrVal, false);
                        result = (const char*)b;
                    }
                    VariantClear(&vt);
                    pObj->Release();
                }
                pEnum->Release();
            }
            SysFreeString(query);
            SysFreeString(wql);
            pSvc->Release();
        }
        SysFreeString(ns);
        pLoc->Release();
    }

    if (needUninit)
        CoUninitialize();

    if (result == "To be filled by O.E.M." ||
        result == "Default string" ||
        result == "None")
    {
        result.clear();
    }
    return result;
}

std::string QueryCpuSignature()
{
    int regs[4] = {};
    __cpuid(regs, 0);

    char vendor[13] = {};
    memcpy(vendor + 0, &regs[1], 4);
    memcpy(vendor + 4, &regs[3], 4);
    memcpy(vendor + 8, &regs[2], 4);

    int regs1[4] = {};
    __cpuid(regs1, 1);

    std::ostringstream oss;
    oss << vendor
        << std::uppercase << std::hex
        << std::setw(8) << std::setfill('0')
        << (unsigned int)regs1[0];
    return oss.str();
}

std::string QueryPhysicalDrive0Serial()
{
    std::string result;

    HANDLE hDrive = CreateFileW(L"\\\\.\\PhysicalDrive0", 0,
                                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (hDrive == INVALID_HANDLE_VALUE)
        return result;

    struct { DWORD PropertyId, QueryType, Additional; } query = { 0, 0, 0 };

    BYTE out[0x400] = {};
    DWORD ret = 0;
    if (DeviceIoControl(hDrive, 0x002D1400, &query, sizeof(query),
                        out, sizeof(out), &ret, nullptr) &&
        ret >= sizeof(STORAGE_DEVICE_DESCRIPTOR))
    {
        const STORAGE_DEVICE_DESCRIPTOR* d =
            reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(out);
        if (d->SerialNumberOffset != 0 && d->SerialNumberOffset < ret)
            result = reinterpret_cast<const char*>(out) + d->SerialNumberOffset;
    }
    CloseHandle(hDrive);
    return result;
}

std::string QueryMachineGuid()
{
    std::string result;
    HKEY hKey = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography",
                      0, KEY_READ | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS)
    {
        return result;
    }

    char  buf[256] = {};
    DWORD cb = 255;
    DWORD type = 0;
    if (RegQueryValueExA(hKey, "MachineGuid", nullptr, &type,
                         (LPBYTE)buf, &cb) == ERROR_SUCCESS &&
        type == REG_SZ)
    {
        result = buf;
    }
    RegCloseKey(hKey);
    return result;
}

HwidSources CollectHwidSources()
{
    HwidSources s;
    s.mobo    = QueryBaseboardSerial();
    s.cpuid   = QueryCpuSignature();
    s.disk    = QueryPhysicalDrive0Serial();
    s.winGuid = QueryMachineGuid();
    return s;
}

std::string Sha256Hex(const std::string& data)
{
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    BYTE digest[32] = {};

    if (BCryptOpenAlgorithmProvider(&hAlg, L"SHA256", nullptr, 0) < 0)
        return std::string();
    if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) < 0)
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    BCryptHashData(hHash, (PUCHAR)data.data(), (ULONG)data.size(), 0);
    BCryptFinishHash(hHash, digest, 32, 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);

    static const char* hex = "0123456789abcdef";
    std::string out;
    out.reserve(64);
    for (int i = 0; i < 32; ++i)
    {
        out.push_back(hex[digest[i] >> 4]);
        out.push_back(hex[digest[i] & 0xF]);
    }
    return out;
}

std::string HmacSha256Hex(const std::string& secret, const std::string& data)
{
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    BYTE digest[32] = {};

    if (BCryptOpenAlgorithmProvider(&hAlg, L"SHA256", nullptr,
                                    BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
        return std::string();
    if (BCryptCreateHash(hAlg, &hHash, nullptr, 0,
                         (PUCHAR)secret.data(), (ULONG)secret.size(), 0) < 0)
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    BCryptHashData(hHash, (PUCHAR)data.data(), (ULONG)data.size(), 0);
    BCryptFinishHash(hHash, digest, 32, 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);

    static const char* hex = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < 32; ++i)
    {
        out.push_back(hex[digest[i] >> 4]);
        out.push_back(hex[digest[i] & 0xF]);
    }
    return out;
}

std::string ComputeHwid(const std::string& sources)
{
    const std::string hex = Sha256Hex(sources + "|");
    if (hex.size() < 32)
        return hex;
    return hex.substr(0, 32);
}

std::string BuildJoinedSources(const HwidSources& s)
{
    return s.mobo + "|" + s.cpuid + "|" + s.disk + "|" + s.winGuid;
}

}
