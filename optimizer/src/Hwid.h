#pragma once
#include "common.h"

namespace exa {

std::string QueryBaseboardSerial();

std::string QueryCpuSignature();

std::string QueryPhysicalDrive0Serial();

std::string QueryMachineGuid();

struct HwidSources {
    std::string mobo;
    std::string cpuid;
    std::string disk;
    std::string winGuid;
};

HwidSources CollectHwidSources();

std::string Sha256Hex(const std::string& data);

std::string HmacSha256Hex(const std::string& secret, const std::string& data);

std::string ComputeHwid(const std::string& sources);

std::string BuildJoinedSources(const HwidSources& s);

}
