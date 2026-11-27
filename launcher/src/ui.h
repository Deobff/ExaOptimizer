#pragma once

#include "common.h"

namespace exa {

bool CreateLauncherWindow(HINSTANCE hInstance);

LRESULT CALLBACK LauncherWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

}
