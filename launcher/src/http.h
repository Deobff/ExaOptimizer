#pragma once
#include "common.h"

namespace exa {

struct HttpResponse {
    DWORD status = 0;
    std::vector<BYTE> body;
    DWORD contentLength = 0;
};

bool HttpGet(const std::wstring& path, HttpResponse* out, bool reportProgress);

std::wstring BuildApiUrl(const std::wstring& basePath, const std::wstring& hwid);

}
