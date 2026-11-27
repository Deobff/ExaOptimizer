#pragma once
#include "common.h"

namespace exa {

struct DebugReport {
    bool debuggerDetected = false;
    std::vector<std::string> suspiciousProcesses;
};

DebugReport CheckDebugger();

std::vector<std::string> ScanSuspiciousProcesses();

struct VmReport {
    bool detected = false;
    std::vector<std::string> reasons;
};

VmReport CheckVirtualMachine();

bool IsVirtualMachineBySmbios(std::string* outReason);

bool VerifyImageTextSection();

void SecurityWatchdogThread();

}
