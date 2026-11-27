# EXA V5 Network Optimizer

| File | Purpose |
|---|---|
| `main.cpp` | WinMain: admin check → fingerprints → license → pages → window → message loop |
| `common.h` | Constants, global state, log/convert declarations, json alias |
| `Hwid.h/.cpp` | Four fingerprint sources (WMI / CPUID / disk / MachineGuid) + SHA256 + HMAC + HWID |
| `Security.h/.cpp` | Anti-debug, anti-VM, suspicious process scan, `.text` CRC self-check (disabled in shipped builds) |
| `Shell.h/.cpp` | `cmd.exe /C` runner (sync + 10 s timeout) + network reset |
| `License.h/.cpp` | POST `/exa/api/validate`, token.dat (DPAPI), license gate |
| `Optimizer.h/.cpp` | Four command tables (basic 25 / revert 5 / advanced 31 / modes 5) + profiles |
| `Pages.h/.cpp` | Extract embedded pages to `%TEMP%\ExaV5`, replace `%%EXA_SERVER_URL%%` |
| `WebView2Host.h/.cpp` | Window + WebView2 host, navigation whitelist, IPC bridge, watchdog retry |
| `Ipc.h/.cpp` | 14 IPC command handlers and responses |
| `Log.cpp` | Writes `%TEMP%\ExaV5\exa.log` |
| `app.rc` | Embeds start / login / index HTML (RCDATA 101/102/103) |
| `web/*.html` | Front-end page sources |
| `tools/启动(管理员).cmd` | Product launcher (elevation, Runtime install, post-run self-check) |
| `CMakeLists.txt` | Build script |
