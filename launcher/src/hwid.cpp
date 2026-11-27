#include "hwid.h"

#include <bcrypt.h>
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

std::wstring QueryBaseboardSerial()
{
    std::wstring serial;

    const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    const bool needUninit = (hrInit == S_OK || hrInit == S_FALSE);

    IWbemLocator* pLoc = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WbemLocator, nullptr,
                                   CLSCTX_INPROC_SERVER, IID_IWbemLocator,
                                   reinterpret_cast<void**>(&pLoc))) && pLoc)
    {
        IWbemServices* pSvc = nullptr;
        BSTR ns = SysAllocString(L"ROOT\\CIMV2");

        HRESULT hr = pLoc->ConnectServer(ns, nullptr, nullptr, nullptr, 0,
                                         nullptr, nullptr, &pSvc);
        SysFreeString(ns);

        if (SUCCEEDED(hr) && pSvc)
        {

            CoSetProxyBlanket(pSvc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                              RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                              nullptr, EOAC_NONE);

            IEnumWbemClassObject* pEnum = nullptr;
            BSTR wql  = SysAllocString(L"WQL");
            BSTR query = SysAllocString(L"SELECT SerialNumber FROM Win32_BaseBoard");

            hr = pSvc->ExecQuery(wql, query,
                                 WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                                 nullptr, &pEnum);
            SysFreeString(query);
            SysFreeString(wql);

            if (SUCCEEDED(hr) && pEnum)
            {
                IWbemClassObject* pObj = nullptr;
                ULONG returned = 0;
                if (pEnum->Next(WBEM_INFINITE, 1, &pObj, &returned) == S_OK &&
                    returned != 0 && pObj)
                {
                    VARIANT vt;
                    VariantInit(&vt);
                    if (SUCCEEDED(pObj->Get(L"SerialNumber", 0, &vt, nullptr, nullptr)) &&
                        vt.vt == VT_BSTR)
                    {
                        serial = vt.bstrVal ? vt.bstrVal : L"";
                    }
                    VariantClear(&vt);
                    pObj->Release();
                }
                pEnum->Release();
            }
            pSvc->Release();
        }
        pLoc->Release();
    }

    if (needUninit)
        CoUninitialize();

    if (serial == L"To be filled by O.E.M." ||
        serial == L"Default string" ||
        serial == L"None")
    {
        serial.clear();
    }
    return serial;
}

std::wstring QueryPhysicalDrive0Serial()
{
    std::wstring serial;

    HANDLE hDrive = CreateFileW(L"\\\\.\\PhysicalDrive0",
                                0,
                                FILE_SHARE_READ | FILE_SHARE_WRITE,
                                nullptr,
                                OPEN_EXISTING,
                                0,
                                nullptr);
    if (hDrive == INVALID_HANDLE_VALUE)
        return serial;

    struct {
        DWORD PropertyId;
        DWORD QueryType;
        DWORD Additional;
    } query = { 0, 0, 0 };

    BYTE  outBuffer[0x400] = {};
    DWORD bytesReturned = 0;

    if (DeviceIoControl(hDrive, 0x002D1400, &query, sizeof(query),
                        outBuffer, sizeof(outBuffer), &bytesReturned, nullptr) &&
        bytesReturned >= sizeof(STORAGE_DEVICE_DESCRIPTOR))
    {
        const STORAGE_DEVICE_DESCRIPTOR* desc =
            reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(outBuffer);

        if (desc->SerialNumberOffset != 0 &&
            desc->SerialNumberOffset < bytesReturned)
        {
            const char* s = reinterpret_cast<const char*>(outBuffer) +
                            desc->SerialNumberOffset;
            const int len = static_cast<int>(strlen(s));
            if (len > 0)
            {

                int cch = MultiByteToWideChar(CP_UTF8, 0, s, len, nullptr, 0);
                serial.resize(cch);
                MultiByteToWideChar(CP_UTF8, 0, s, len, &serial[0], cch);
            }
        }
    }

    CloseHandle(hDrive);
    return serial;
}

std::wstring QueryMachineGuid()
{
    std::wstring guid;

    HKEY hKey = nullptr;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography",
                      0, KEY_READ | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS)
    {
        return guid;
    }

    char  data[256] = {};
    DWORD cbData = 255;
    DWORD type   = 0;
    const LONG rc = RegQueryValueExA(hKey, "MachineGuid", nullptr, &type,
                                     reinterpret_cast<LPBYTE>(data), &cbData);
    RegCloseKey(hKey);

    if (rc != ERROR_SUCCESS || type != REG_SZ)
        return guid;

    const int len = static_cast<int>(strlen(data));
    if (len > 0)
    {
        int cch = MultiByteToWideChar(CP_UTF8, 0, data, len, nullptr, 0);
        guid.resize(cch);
        MultiByteToWideChar(CP_UTF8, 0, data, len, &guid[0], cch);
    }
    return guid;
}

std::wstring QueryCpuSignature()
{
    int regs[4] = {};

    __cpuid(regs, 0);

    char vendor[13] = {};
    memcpy(vendor + 0, &regs[1], 4);
    memcpy(vendor + 4, &regs[3], 4);
    memcpy(vendor + 8, &regs[2], 4);

    int regs1[4] = {};
    __cpuid(regs1, 1);
    const unsigned int signature = static_cast<unsigned int>(regs1[0]);

    std::ostringstream oss;

    oss << vendor;
    oss << std::uppercase << std::hex
        << std::setw(8) << std::setfill('0') << signature;

    std::string narrow = oss.str();
    int cch = MultiByteToWideChar(CP_ACP, 0, narrow.c_str(), -1, nullptr, 0);
    std::wstring wide(cch > 0 ? cch - 1 : 0, L'\0');
    if (cch > 0)
        MultiByteToWideChar(CP_ACP, 0, narrow.c_str(), -1, &wide[0], cch);
    return wide;
}

Fingerprint CollectFingerprint()
{
    Fingerprint fp;
    fp.baseboard   = QueryBaseboardSerial();
    fp.cpu         = QueryCpuSignature();
    fp.disk        = QueryPhysicalDrive0Serial();
    fp.machineGuid = QueryMachineGuid();
    return fp;
}

std::string Sha256UppercaseHexOfWideString(const std::wstring& text)
{

    const PUCHAR  data = reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(text.data()));
    const ULONG   cb   = static_cast<ULONG>(text.size());

    BCRYPT_ALG_HANDLE hAlg  = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    BYTE digest[32] = {};

    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
        return std::string();

    if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) != 0)
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return std::string();
    }

    BCryptHashData(hHash, data, cb, 0);
    BCryptFinishHash(hHash, digest, sizeof(digest), 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);

    std::ostringstream oss;
    for (int i = 0; i < 32; ++i)
    {
        oss << std::uppercase << std::hex << std::setw(2)
            << std::setfill('0') << static_cast<unsigned int>(digest[i]);
    }
    return oss.str();
}

std::wstring ComputeHwid()
{
    const Fingerprint fp = CollectFingerprint();

    std::wstring joined;
    joined += fp.baseboard;   joined += L"|";
    joined += fp.cpu;         joined += L"|";
    joined += fp.disk;        joined += L"|";
    joined += fp.machineGuid;

    const std::string hex = Sha256UppercaseHexOfWideString(joined);
    const std::string part = hex.substr(0, hex.size() < 32 ? hex.size() : 32);

    if (part.empty())
        return std::wstring();

    int cch = MultiByteToWideChar(CP_UTF8, 0, part.c_str(), -1, nullptr, 0);
    std::wstring wide(cch > 0 ? cch - 1 : 0, L'\0');
    if (cch > 0)
        MultiByteToWideChar(CP_UTF8, 0, part.c_str(), -1, &wide[0], cch);
    return wide;
}

}
