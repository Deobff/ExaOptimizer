#pragma once
#include "common.h"

namespace exa {

bool GetAppDataPath(std::wstring* outPath);

std::wstring JoinPath(const std::wstring& dir, const std::wstring& name);

std::wstring ReadSmallTextFile(const std::wstring& path);

bool WriteTextFileUtf8(const std::wstring& path, const std::wstring& text);

}
