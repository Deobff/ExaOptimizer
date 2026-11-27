#pragma once
#include "common.h"

namespace exa {

std::wstring QueryBaseboardSerial();

std::wstring QueryPhysicalDrive0Serial();

std::wstring QueryMachineGuid();

std::wstring QueryCpuSignature();

struct Fingerprint {
    std::wstring baseboard;
    std::wstring cpu;
    std::wstring disk;
    std::wstring machineGuid;
};

Fingerprint CollectFingerprint();

std::string Sha256UppercaseHexOfWideString(const std::wstring& text);

std::wstring ComputeHwid();

}
