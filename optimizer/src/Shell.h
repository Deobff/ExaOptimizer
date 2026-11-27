#pragma once
#include "common.h"

namespace exa {

void RunCommandSync(const std::string& cmd);

bool RunCommandTimed(const std::string& cmd);

void RunCommandList(const char* const* list, size_t count);

void RenewNetwork();

}
