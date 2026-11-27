#include "Ipc.h"
#include "Optimizer.h"
#include "Shell.h"
#include "License.h"
#include "WebView2Host.h"

#include <thread>

namespace exa {

void SendJson(const json& j)
{
    Window().PostMessageJson(j.dump());
}

void PushStatus(const std::string& status)
{
    json j;
    j["command"] = "statusUpdate";
    j["status"]  = status;
    SendJson(j);
}

void SendResult(const char* command, bool success, const std::string& message)
{
    json j;
    j["command"] = command;
    j["success"] = success;
    if (!message.empty())
        j["message"] = message;
    SendJson(j);
}

void SendError(const std::string& message)
{
    json j;
    j["command"] = "error";
    j["message"] = message;
    SendJson(j);
}

void CmdGetStatus()
{
    json j;
    j["command"]  = "status";
    j["ready"]    = IsLicensedNow();
    j["status"]   = IsLicensedNow() ? "Ready" : "License not valid";
    j["username"] = G().username;
    SendJson(j);
}

void CmdGetHwid()
{
    json j;
    j["command"] = "hwidResponse";
    j["hwid"]    = G().hwid;
    j["success"] = true;
    SendJson(j);
}

void CmdNavigateTo(const json& msg)
{
    const std::string page = msg.value("page", std::string());
    if (page != "index.html" && page != "login.html" && page != "start.html")
    {
        OutputDebugStringA("Navigation blocked: page not in whitelist\n");
        return;
    }

    if (msg.contains("username") && msg["username"].is_string())
        G().username = msg["username"].get<std::string>();

    int len = MultiByteToWideChar(CP_UTF8, 0, page.c_str(), -1, nullptr, 0);
    std::wstring wide((size_t)len, 0);
    MultiByteToWideChar(CP_UTF8, 0, page.c_str(), -1, &wide[0], len);

    Window().Navigate(wide);
}

void CmdGetUsername()
{
    json j;
    j["command"]  = "usernameResponse";
    j["username"] = G().username;
    j["prefix"]   = G().prefix;
    j["versions"] = G().versions;
    j["success"]  = true;
    SendJson(j);
}

void CmdCheckLicense(const json& msg)
{
    if (msg.contains("username") && msg["username"].is_string())
        G().username = msg["username"].get<std::string>();

    const LicenseResult r = ValidateLicense();

    json j;
    j["command"]  = "licenseResponse";
    j["valid"]    = r.valid;
    j["username"] = G().username;
    j["prefix"]   = G().prefix;
    j["versions"] = G().versions;
    if (!r.valid)
        j["message"] = r.message.empty() ? "License not valid" : r.message;
    SendJson(j);
}

void CmdGetServerUrl()
{
    json j;
    j["command"] = "serverUrlResponse";
    j["url"]     = GetServerUrl();
    SendJson(j);
}

void CmdChangeMode(const json& msg)
{
    if (!IsLicensedNow())
    {
        SendResult("changeMode", false, "License not valid");
        return;
    }

    const int mode = msg.value("mode", 1);
    G().currentMode = mode;

    PushStatus("Processing");
    ApplyMode(mode);

    json j;
    j["command"] = "modeChanged";
    j["success"] = true;
    j["mode"]    = mode;
    SendJson(j);

    PushStatus("Ready");
}

void CmdAntiStacked(bool on)
{
    if (!IsLicensedNow())
    {
        SendResult("antiStacked", false, "License not valid");
        return;
    }

    if (on)
    {
        EnableAntiStacked();
        SendResult("antiStacked", true, "Anti-Stacked enabled");
    }
    else
    {
        DisableAntiStacked();
        SendResult("antiStacked", true, "Anti-Stacked disabled");
    }
}

void CmdApplyTuning(const json& msg)
{
    if (!IsLicensedNow())
    {
        SendResult("applyTuning", false, "License not valid");
        return;
    }

    try
    {
        const std::string level = msg.value("level", std::string());
        ApplyTuning(level);
        SendResult("applyTuning", true, "Tuning level set to " + level);
        PushStatus("Ready");
    }
    catch (const std::exception& e)
    {
        SendResult("applyTuning", false, e.what());
        PushStatus("Error");
    }
}

void CmdApplyBasic()
{
    if (!IsLicensedNow())
    {
        SendResult("applyBasicOptimization", false, "License not valid");
        return;
    }

    PushStatus("Processing");
    std::thread([] {
        ApplyBasicOptimization();
        SendResult("applyBasicOptimization", true,
                   "Basic optimization applied successfully");
    }).detach();
}

void CmdRevertBasic()
{
    PushStatus("Processing");
    std::thread([] {
        RevertBasicOptimization();
        SendResult("revertBasicOptimization", true,
                   "Basic optimization reverted successfully");
    }).detach();
}

void CmdApplySettings()
{
    PushStatus("Renewing Network");
    RenewNetwork();
    SendResult("applySettings", true, "Network settings applied successfully");
    PushStatus("Ready");
}

void CmdApplyCustomSettings(const json& msg)
{
    if (!IsLicensedNow())
    {
        SendResult("applyCustomSettings", false, "License not valid");
        return;
    }

    ApplyCustomSettings(msg);
    SendResult("applyCustomSettings", true, "Custom settings applied");
    PushStatus("Completed");
}

void HandleWebMessage(const std::wstring& text)
{

    int len = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string narrow((size_t)(len > 0 ? len - 1 : 0), 0);
    if (len > 0)
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &narrow[0], len, nullptr, nullptr);

    std::string command;

    try
    {
        json msg = json::parse(narrow);
        if (!msg.contains("command") || !msg["command"].is_string())
            throw std::runtime_error("type must be string, but is " +
                                     std::string(msg.contains("command")
                                                 ? msg["command"].type_name()
                                                 : "null"));

        command = msg["command"].get<std::string>();

        if (command == "applyBasicOptimization")      CmdApplyBasic();
        else if (command == "revertBasicOptimization") CmdRevertBasic();
        else if (command == "changeMode")              CmdChangeMode(msg);
        else if (command == "antiStackedOn")           CmdAntiStacked(true);
        else if (command == "antiStackedOff")          CmdAntiStacked(false);
        else if (command == "applySettings")           CmdApplySettings();
        else if (command == "applyTuning")             CmdApplyTuning(msg);
        else if (command == "getStatus")               CmdGetStatus();
        else if (command == "getHWID")                 CmdGetHwid();
        else if (command == "navigateTo")              CmdNavigateTo(msg);
        else if (command == "getUsername")             CmdGetUsername();
        else if (command == "checkLicense")            CmdCheckLicense(msg);
        else if (command == "getServerUrl")            CmdGetServerUrl();
        else if (command == "applyCustomSettings")     CmdApplyCustomSettings(msg);
        else
            SendError("Unknown command: " + command);
    }
    catch (const std::exception& e)
    {
        SendError(std::string("Error parsing message: ") + e.what());
    }
}

}
