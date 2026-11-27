#pragma once
#include "common.h"

namespace exa {

void HandleWebMessage(const std::wstring& text);

void SendJson(const json& j);

void PushStatus(const std::string& status);

void SendResult(const char* command, bool success, const std::string& message);

void SendError(const std::string& message);

void CmdGetStatus();
void CmdGetHwid();
void CmdNavigateTo(const json& msg);
void CmdGetUsername();
void CmdCheckLicense(const json& msg);
void CmdGetServerUrl();
void CmdChangeMode(const json& msg);
void CmdAntiStacked(bool on);
void CmdApplyTuning(const json& msg);
void CmdApplyBasic();
void CmdRevertBasic();
void CmdApplySettings();
void CmdApplyCustomSettings(const json& msg);

}
