# -*- coding: utf-8 -*-
"""EXA V5 启动器：自提权 -> 检测/安装 WebView2 Runtime -> 启动 -> 自检"""

import ctypes
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request
import winreg

GUID = "{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"
HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, "ExaV5.exe")
SETUP = os.path.join(HERE, "MicrosoftEdgeWebview2Setup.exe")
TEMP = os.environ.get("TEMP") or tempfile.gettempdir()
LOG = os.path.join(TEMP, "ExaV5", "exa.log")
DOWNLOAD_URL = "https://go.microsoft.com/fwlink/p/?LinkId=2124703"

HKLM_KEY = r"SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients" + "\\" + GUID
HKCU_KEY = r"Software\Microsoft\EdgeUpdate\Clients" + "\\" + GUID


def setup_console():
    try:
        ctypes.windll.kernel32.SetConsoleOutputCP(65001)
    except Exception:
        pass
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(encoding="utf-8", errors="replace")
        except Exception:
            pass


def is_admin():
    try:
        return bool(ctypes.windll.shell32.IsUserAnAdmin())
    except Exception:
        return False


def relaunch_as_admin():
    params = " ".join('"%s"' % arg for arg in sys.argv)
    try:
        rc = ctypes.windll.shell32.ShellExecuteW(None, "runas", sys.executable, params, HERE, 1)
        return int(rc) > 32
    except Exception:
        return False


def find_runtime():
    for hive, path in ((winreg.HKEY_LOCAL_MACHINE, HKLM_KEY), (winreg.HKEY_CURRENT_USER, HKCU_KEY)):
        try:
            with winreg.OpenKey(hive, path) as key:
                value, _ = winreg.QueryValueEx(key, "pv")
                if value:
                    return str(value)
        except OSError:
            continue
    return None


def download_setup():
    print("[EXA] 正在下载 WebView2 Runtime 安装包...")
    try:
        request = urllib.request.Request(DOWNLOAD_URL, headers={"User-Agent": "ExaV5Launcher"})
        with urllib.request.urlopen(request, timeout=120) as response, open(SETUP, "wb") as fp:
            while True:
                chunk = response.read(65536)
                if not chunk:
                    break
                fp.write(chunk)
    except Exception as exc:
        print("[EXA] 下载失败: %s" % exc)
        return False
    return os.path.exists(SETUP) and os.path.getsize(SETUP) > 0


def install_runtime():
    print("[EXA] 正在静默安装 WebView2 Runtime...")
    try:
        subprocess.run([SETUP, "/silent", "/install"], check=False)
    except Exception as exc:
        print("[EXA] 安装调用失败: %s" % exc)

    for _ in range(20):
        time.sleep(3)
        version = find_runtime()
        if version:
            return version
    return None


def manual_install():
    print("")
    print("自动安装失败，请手动安装 WebView2 Runtime：")
    print("    https://developer.microsoft.com/microsoft-edge/webview2/")
    print("")
    return 1


def prepare():
    legacy = os.path.join(HERE, "ExaV5.exe.WebView2")
    if os.path.isdir(legacy):
        shutil.rmtree(legacy, ignore_errors=True)
    try:
        os.remove(LOG)
    except OSError:
        pass


def run_app():
    if not os.path.exists(EXE):
        print("[EXA] 找不到 ExaV5.exe")
        return 1

    print("[EXA] 启动 EXA V5 ...（关闭程序窗口后这里会显示加载结果）")
    try:
        process = subprocess.Popen([EXE], cwd=HERE)
    except OSError as exc:
        print("[EXA] 启动失败: %s" % exc)
        return 1

    process.wait()

    if not os.path.exists(LOG):
        print("[EXA] 未产生日志，程序可能未能启动。")
        return 1

    try:
        with open(LOG, "r", encoding="utf-8", errors="replace") as fp:
            text = fp.read()
    except OSError:
        text = ""

    if "completed ok=1" in text:
        print("[EXA] 正常退出，页面加载成功。")
        print("       日志文件: %s" % LOG)
        return 0

    print("")
    print("[EXA] 页面未能正常加载，完整日志如下：")
    print("-" * 60)
    print(text)
    print("-" * 60)
    return 1


def main():
    setup_console()
    args = [arg.lower() for arg in sys.argv[1:]]

    if "--check" in args:
        version = find_runtime()
        if version:
            print("[CHECK] WebView2 Runtime 已安装: %s" % version)
        else:
            print("[CHECK] WebView2 Runtime 未安装")
        return 0

    if "--reset" in args:
        root = os.path.join(os.environ.get("LOCALAPPDATA", ""), "ExaV5")
        shutil.rmtree(root, ignore_errors=True)
        print("[EXA] 已清空 %s" % root)
        return 0

    if not is_admin():
        print("[EXA] 需要管理员权限，正在请求提升...")
        if not relaunch_as_admin():
            print("[EXA] 提权被取消。")
            return 1
        return 0

    version = find_runtime()
    if not version:
        print("[EXA] 未检测到 WebView2 Runtime，准备安装...")
        downloaded = False
        if not os.path.exists(SETUP):
            downloaded = download_setup()
            if not downloaded:
                return manual_install()
        version = install_runtime()
        if not version:
            print("[EXA] 安装未完成")
            return manual_install()
        print("[EXA] WebView2 Runtime 安装完成: %s" % version)
        if downloaded:
            try:
                os.remove(SETUP)
            except OSError:
                pass

    prepare()
    return run_app()


if __name__ == "__main__":
    exit_code = main()
    if exit_code != 0:
        try:
            if sys.stdin and sys.stdin.isatty():
                input("按回车键退出...")
        except (EOFError, KeyboardInterrupt):
            pass
    sys.exit(exit_code)
