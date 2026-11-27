#include "shellzip.h"
#include "filesys.h"

#include <shlobj.h>
#include <shldisp.h>
#include <exdisp.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace exa {

static const LONG kCopyHereOptions = 0x414;

bool ExtractZipWithShell(const std::wstring& zipPath, const std::wstring& destDir)
{
    const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool needUninit = (hrInit == S_OK || hrInit == S_FALSE);

    bool extracted = false;

    IShellDispatch* pShell = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_Shell, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellDispatch,
                                  reinterpret_cast<void**>(&pShell));
    if (SUCCEEDED(hr) && pShell)
    {
        Folder* pZipFolder = nullptr;
        VARIANT vZip;
        VariantInit(&vZip);
        vZip.vt      = VT_BSTR;
        vZip.bstrVal = SysAllocString(zipPath.c_str());

        hr = pShell->NameSpace(vZip, &pZipFolder);
        if (SUCCEEDED(hr) && pZipFolder)
        {
            Folder* pDestFolder = nullptr;
            VARIANT vDest;
            VariantInit(&vDest);
            vDest.vt      = VT_BSTR;
            vDest.bstrVal = SysAllocString(destDir.c_str());

            if (SUCCEEDED(pShell->NameSpace(vDest, &pDestFolder)) && pDestFolder)
            {
                FolderItems* pItems = nullptr;

                if (SUCCEEDED(pZipFolder->Items(&pItems)) && pItems)
                {
                    VARIANT vItem;
                    VariantInit(&vItem);
                    vItem.vt      = VT_DISPATCH;
                    vItem.pdispVal = pItems;

                    VARIANT vOptions;
                    VariantInit(&vOptions);
                    vOptions.vt   = VT_I4;
                    vOptions.lVal = kCopyHereOptions;

                    extracted = SUCCEEDED(pDestFolder->CopyHere(vItem, vOptions));

                    VariantClear(&vItem);
                    VariantClear(&vOptions);
                    pItems->Release();
                }
                pDestFolder->Release();
            }
            VariantClear(&vDest);
            SysFreeString(vDest.bstrVal);
            pZipFolder->Release();
        }
        VariantClear(&vZip);
        SysFreeString(vZip.bstrVal);
        pShell->Release();

        if (extracted)
        {
            const std::wstring exePath = JoinPath(destDir, kExeFileName);
            for (int i = 0; i < 60; ++i)
            {
                if (GetFileAttributesW(exePath.c_str()) != INVALID_FILE_ATTRIBUTES)
                    break;
                Sleep(500);
                PumpMessages();
            }
        }
    }

    if (needUninit)
        CoUninitialize();
    return extracted;
}

}
