# ExaV5Launcher

| File | Purpose |
|---|---|
| `main.cpp` | wWinMain: appdata dir → version check → download → extract → launch |
| `ui.h/.cpp` | Window, controls, window procedure, message pump |
| `common.h/.cpp` | Constants, global handles, message pump, UTF-8/UTF-16 conversion |
| `hwid.h/.cpp` | Four hardware sources + SHA256 + HWID |
| `http.h/.cpp` | WinHTTP GET (timeouts 10s/10s/15s/30s, 8 KB chunks, progress callback) |
| `jsonlite.h/.cpp` | Minimal JSON value lookup (`"key"` → `:` → `"..."`) |
| `filesys.h/.cpp` | AppData path, small file read/write, path join |
| `shellzip.h/.cpp` | Shell.Application `CopyHere` extraction + wait for exe to appear |
| `CMakeLists.txt` | Build script |
