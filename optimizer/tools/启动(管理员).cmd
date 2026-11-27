@echo off
chcp 65001 >nul
setlocal EnableExtensions
cd /d "%~dp0"

set "GUID={F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"
set "SETUP=%~dp0MicrosoftEdgeWebview2Setup.exe"
set "LOG=%TEMP%\ExaV5\exa.log"
set "WV2VER="
set "MODE=%~1"

call :DetectWebView2

if /i "%MODE%"=="/check" goto :CheckOnly
if /i "%MODE%"=="/reset" goto :ResetAll

net session >nul 2>&1
if errorlevel 1 (
    echo [EXA] 需要管理员权限，正在重新以管理员身份启动...
    set "SELF=%~f0"
    powershell -NoProfile -Command "Start-Process -FilePath $env:SELF -Verb RunAs"
    exit /b
)

if defined WV2VER goto :Prepare

echo [EXA] 未检测到 WebView2 Runtime，准备安装...
if exist "%SETUP%" goto :Install

echo [EXA] 正在下载 WebView2 Runtime 安装包...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$ProgressPreference='SilentlyContinue'; try { Invoke-WebRequest -Uri 'https://go.microsoft.com/fwlink/p/?LinkId=2124703' -OutFile '%SETUP%' -UseBasicParsing } catch { exit 1 }"
if not exist "%SETUP%" goto :Manual
set "DOWNLOADED=1"

:Install
echo [EXA] 正在静默安装 WebView2 Runtime...
"%SETUP%" /silent /install
set /a TRY=0
:WaitLoop
ping -n 3 127.0.0.1 >nul
set "WV2VER="
call :DetectWebView2
if defined WV2VER goto :Installed
set /a TRY+=1
if %TRY% lss 20 goto :WaitLoop
echo [EXA] 安装未完成
goto :Manual

:Installed
echo [EXA] WebView2 Runtime 安装完成: %WV2VER%
if defined DOWNLOADED del /q "%SETUP%" >nul 2>&1

:Prepare
echo [EXA] 准备启动（每次使用独立的 WebView2 数据目录）...
if exist "%~dp0ExaV5.exe.WebView2" rmdir /s /q "%~dp0ExaV5.exe.WebView2" >nul 2>&1
if exist "%LOG%" del /q "%LOG%" >nul 2>&1

echo [EXA] 启动 EXA V5 ...（关闭程序窗口后这里会显示加载结果）
start "" /wait "%~dp0ExaV5.exe"

if not exist "%LOG%" (
    echo [EXA] 未产生日志，程序可能未能启动。
    pause
    exit /b 1
)
findstr /c:"completed ok=1" "%LOG%" >nul 2>&1
if errorlevel 1 (
    echo.
    echo [EXA] 页面未能正常加载，完整日志如下：
    echo ------------------------------------------------------------
    type "%LOG%"
    echo ------------------------------------------------------------
    pause
    exit /b 1
)
echo [EXA] 正常退出，页面加载成功。
echo       日志文件: %LOG%
exit /b 0

:ResetAll
if exist "%LOCALAPPDATA%\ExaV5" rmdir /s /q "%LOCALAPPDATA%\ExaV5" >nul 2>&1
echo [EXA] 已清空 %LOCALAPPDATA%\ExaV5
exit /b 0

:CheckOnly
if defined WV2VER (
    echo [CHECK] WebView2 Runtime 已安装: %WV2VER%
) else (
    echo [CHECK] WebView2 Runtime 未安装
)
exit /b 0

:Manual
echo.
echo 自动安装失败，请手动安装 WebView2 Runtime：
echo     https://developer.microsoft.com/microsoft-edge/webview2/
echo.
pause
exit /b 1

:DetectWebView2
set "WV2VER="
for /f "tokens=3" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\%GUID%" /v pv 2^>nul') do if not "%%A"=="" set "WV2VER=%%A"
if not defined WV2VER for /f "tokens=3" %%A in ('reg query "HKCU\Software\Microsoft\EdgeUpdate\Clients\%GUID%" /v pv 2^>nul') do if not "%%A"=="" set "WV2VER=%%A"
exit /b 0