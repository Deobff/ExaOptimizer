#pragma once
#include "common.h"

namespace exa {

struct LicenseResult {
    bool        valid = false;
    std::string message;
};

LicenseResult ValidateLicense();

std::string HttpPostJson(const std::string& body);

bool SaveToken();

bool LoadToken();

bool DpapiProtect(const std::string& plain, std::string* cipher);
bool DpapiUnprotect(const std::string& cipher, std::string* plain);

std::string GetServerUrl();

bool IsLicensedNow();

}
