#pragma once
#include "common.h"

namespace exa {

void ApplyBasicOptimization();

void RevertBasicOptimization();

void ApplySettings();

void ApplyMode(int mode);

void ApplyAdvancedProfile();

void RevertAdvancedProfile();

void EnableAntiStacked();
void DisableAntiStacked();

void ApplyTuning(const std::string& level);

void ApplyCustomSettings(const json& msg);

}
