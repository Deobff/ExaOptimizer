#include "Optimizer.h"
#include "Shell.h"
#include "License.h"

namespace exa {

static const char* kBasicApply[] = {
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\PriorityControl\" /v Win32PrioritySeparation /t REG_DWORD /d 22 /f",
    "powershell -Command New-NetQosPolicy -Name \"MCPolicy1\" -AppPathNameMatchCondition \"javaw.exe\" -DSCPAction 46 -IPProtocolMatchCondition TCP",
    "powershell -Command New-NetQosPolicy -Name \"MCPolicy2\" -AppPathNameMatchCondition \"java.exe\" -DSCPAction 46 -IPProtocolMatchCondition TCP",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DefaultTTL /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\LanmanWorkstation\\Parameters\" /v DisableBandwidthThrottling /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\MSMQ\\Parameters\" /v TCPNoDelay /t REG_DWORD /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Microsoft\\Windows\\Psched\" /v NonBestEffortLimit /t REG_DWORD /d 100 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\QoS\" /v \"Do not use NLA\" /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\" /v NetworkThrottlingIndex /t REG_DWORD /d 4294967295 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\" /v SystemResponsiveness /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v TcpTimedWaitDelay /t REG_DWORD /d 1 /f",
    "reg add \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v TCPNoDelay /t REG_DWORD /d 1 /f",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -ScalingHeuristics Disabled}\"",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -AutoTuningLevelLocal HighlyRestricted}\"",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Disabled}\"",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -ReceiveSideScaling Enabled}\"",
    "powershell -Command \"& {Disable-NetAdapterLso -Name *}\"",
    "powershell -Command \"& {Disable-NetAdapterChecksumOffload -Name *}\"",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -EcnCapability Disabled}\"",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -Chimney Disabled}\"",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -Timestamps Disabled}\"",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -MaxSynRetransmissions 2}\"",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -NonSackRttResiliency Disabled}\"",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -InitialRto 1000}\"",
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -MinRto 300}\"",
};

static const char* kBasicRevert[] = {
    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -ScalingHeuristics Enabled -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -AutoTuningLevelLocal Normal -ErrorAction SilentlyContinue;"
    "Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Enabled -ErrorAction SilentlyContinue;"
    "Enable-NetAdapterLso -Name * -ErrorAction SilentlyContinue;"
    "Enable-NetAdapterChecksumOffload -Name * -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -EcnCapability Disabled -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -Timestamps Disabled -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -CongestionProvider Default -ErrorAction SilentlyContinue}\"",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\MSMQ\\Parameters\" /v TCPNoDelay /f",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Microsoft\\Windows\\Psched\" /v NonBestEffortLimit /f",
    "powershell -Command \"& {Remove-NetQosPolicy -Name 'MCPolicy1' -Confirm:$false -ErrorAction SilentlyContinue;"
    "Remove-NetQosPolicy -Name 'MCPolicy2' -Confirm:$false -ErrorAction SilentlyContinue}\"",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\PriorityControl\" /v Win32PrioritySeparation /t REG_DWORD /d 2 /f",
};

static const char* kAdvancedApply[] = {

    "powershell -Command \"& {$sizes = @(1500,1492,1480,1472,1464,1452,1400,1350,1300);$mtu = 1500;"
    "foreach ($s in $sizes) {  $r = ping -n 1 -f -l $s 8.8.4.4 2>&1;  if ($LASTEXITCODE -eq 0) { $mtu = $s + 28; break }};"
    "netsh interface ipv4 set subinterface Ethernet mtu=$mtu store=persistent}\"",

    "powershell -Command \"& {$g = (1..10 | ForEach-Object { (Test-Connection 8.8.4.4 -Count 1 -ErrorAction SilentlyContinue).ResponseTime } | Measure-Object -Average).Average;"
    "$c = (1..10 | ForEach-Object { (Test-Connection 1.0.0.1 -Count 1 -ErrorAction SilentlyContinue).ResponseTime } | Measure-Object -Average).Average;"
    "if ($g -eq $null) { $g = 9999 };if ($c -eq $null) { $c = 9999 };"
    "$dns = if ($g -le $c) { '8.8.4.4' } else { '1.0.0.1' };"
    "netsh interface ipv4 set dns 'Ethernet' static $dns;netsh interface ipv4 set dns 'Wi-Fi' static $dns}\"",

    "powershell -Command \"& {Set-NetTCPSetting -SettingName internet -ScalingHeuristics Disabled -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -AutoTuningLevelLocal HighlyRestricted -ErrorAction SilentlyContinue;"
    "Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Disabled -ErrorAction SilentlyContinue;"
    "Set-NetOffloadGlobalSetting -ReceiveSideScaling Enabled -ErrorAction SilentlyContinue;"
    "Disable-NetAdapterLso -Name * -ErrorAction SilentlyContinue;"
    "Disable-NetAdapterChecksumOffload -Name * -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -EcnCapability Disabled -ErrorAction SilentlyContinue;"
    "Set-NetOffloadGlobalSetting -Chimney Disabled -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -Timestamps Disabled -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -MaxSynRetransmissions 2 -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -NonSackRttResiliency Disabled -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -InitialRto 1000 -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -MinRto 300 -ErrorAction SilentlyContinue;"
    "Set-NetTCPSetting -SettingName internet -CongestionProvider CTCP -ErrorAction SilentlyContinue;"
    "ipconfig /flushdns}\"",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\LanmanWorkstation\\Parameters\" /v DisableBandwidthThrottling /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\MSMQ\\Parameters\" /v TCPNoDelay /t REG_DWORD /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Microsoft\\Windows\\Psched\" /v NonBestEffortLimit /t REG_DWORD /d 100 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\QoS\" /v \"Do not use NLA\" /t REG_DWORD /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\ServiceProvider\" /v LocalPriority /t REG_DWORD /d 4 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\ServiceProvider\" /v HostsPriority /t REG_DWORD /d 5 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\ServiceProvider\" /v DnsPriority /t REG_DWORD /d 6 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\ServiceProvider\" /v NetbtPriority /t REG_DWORD /d 7 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\" /v NetworkThrottlingIndex /t REG_DWORD /d 4294967295 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\" /v SystemResponsiveness /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters\" /v Size /t REG_DWORD /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters\" /v IRPStackSize /t REG_DWORD /d 50 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters\" /v SizReqBuf /t REG_DWORD /d 95268 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v TcpTimedWaitDelay /t REG_DWORD /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DisableTaskOffload /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DeadGWDetectDefault /t REG_DWORD /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v EnablePMTUBHDetect /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v EnablePMTUDiscovery /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v EnableICMPRedirect /t REG_DWORD /d 1 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v Tcp1323Opts /t REG_DWORD /d 0 /f",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v IPEnableRouter /t REG_DWORD /d 1 /f",

    "powershell -Command \"& {$cards = Get-ChildItem 'HKLM:\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards' -ErrorAction SilentlyContinue;"
    "foreach ($card in $cards) {  $guid = (Get-ItemProperty $card.PSPath).ServiceName;  if ($guid) {    "
    "$path = 'HKLM:\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\' + $guid;    "
    "New-ItemProperty -Path $path -Name TCPNoDelay -Value 1 -PropertyType DWORD -Force -ErrorAction SilentlyContinue | Out-Null;    "
    "New-ItemProperty -Path $path -Name TcpAckFrequency -Value 1 -PropertyType DWORD -Force -ErrorAction SilentlyContinue | Out-Null;    "
    "New-ItemProperty -Path $path -Name TcpDelAckTicks -Value 0 -PropertyType DWORD -Force -ErrorAction SilentlyContinue | Out-Null  }}}\"",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DefaultTTL /f",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization\" /v DownloadMode /f",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization\" /v DODownloadMode /f",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Microsoft\\Windows NT\\DNSClient\" /v EnableMulticast /f",

    "powershell -Command \"& {Remove-NetQosPolicy -Name 'MCPolicy1' -Confirm:$false -ErrorAction SilentlyContinue;"
    "Remove-NetQosPolicy -Name 'MCPolicy2' -Confirm:$false -ErrorAction SilentlyContinue;"
    "New-NetQosPolicy -Name 'MCPolicy1' -AppPathNameMatchCondition 'javaw.exe' -DSCPAction 46 -IPProtocolMatchCondition TCP -ErrorAction SilentlyContinue;"
    "New-NetQosPolicy -Name 'MCPolicy2' -AppPathNameMatchCondition 'java.exe' -DSCPAction 46 -IPProtocolMatchCondition TCP -ErrorAction SilentlyContinue}\"",
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\PriorityControl\" /v Win32PrioritySeparation /t REG_DWORD /d 22 /f",
};

static const char* kMode1[] = {
    "netsh interface tcp set global autotuninglevel=restricted",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DefaultTTL /f",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Enabled}\"",
};
static const char* kMode2[] = {
    "netsh interface tcp set global autotuninglevel=experimental",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DefaultTTL /f",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Enabled}\"",
};
static const char* kMode3[] = {
    "netsh interface tcp set global autotuninglevel=highlyrestricted",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DefaultTTL /f",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Disabled}\"",
};
static const char* kMode4[] = {
    "netsh interface tcp set global autotuninglevel=restricted",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DefaultTTL /f",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Disabled}\"",
};
static const char* kMode5[] = {
    "netsh interface tcp set global autotuninglevel=disabled",
    "netsh interface ip set global taskoffload=disabled",
    "REG DELETE \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DefaultTTL /f",
    "powershell -Command \"& {Set-NetOffloadGlobalSetting -ReceiveSegmentCoalescing Disabled}\"",
};

static const char* kAntiStackedOn[] = {
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DeadGWDetectDefault /t REG_DWORD /d 0 /f",
};
static const char* kAntiStackedOff[] = {
    "REG ADD \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\" /v DeadGWDetectDefault /t REG_DWORD /d 1 /f",
};

void ApplyBasicOptimization()
{
    PushStatus("Processing");
    RunCommandList(kBasicApply, _countof(kBasicApply));
    PushStatus("Completed");
}

void RevertBasicOptimization()
{
    PushStatus("Processing");
    RunCommandList(kBasicRevert, _countof(kBasicRevert));
    PushStatus("Completed");
}

void ApplySettings()
{
    PushStatus("Renewing Network");
    RenewNetwork();
    PushStatus("Completed");
}

void ApplyAdvancedProfile()
{
    RunCommandList(kAdvancedApply, _countof(kAdvancedApply));
}

void RevertAdvancedProfile()
{
    RunCommandList(kBasicRevert, _countof(kBasicRevert));
}

void ApplyMode(int mode)
{
    switch (mode)
    {
    case 1: RunCommandList(kMode1, _countof(kMode1)); break;
    case 2: RunCommandList(kMode2, _countof(kMode2)); break;
    case 3: RunCommandList(kMode3, _countof(kMode3)); break;
    case 4: RunCommandList(kMode4, _countof(kMode4)); break;
    case 5: RunCommandList(kMode5, _countof(kMode5)); break;
    default: break;
    }
}

void EnableAntiStacked()
{
    RunCommandList(kAntiStackedOn, _countof(kAntiStackedOn));
}

void DisableAntiStacked()
{
    RunCommandList(kAntiStackedOff, _countof(kAntiStackedOff));
}

void ApplyTuning(const std::string& level)
{
    static const char* kLevels[] = {
        "disabled", "restricted", "highlyrestricted", "experimental"
    };

    bool known = false;
    for (const char* l : kLevels)
        if (level == l) { known = true; break; }

    if (!known)
        throw std::runtime_error("Invalid tuning level: " + level);

    PushStatus("Applying Tuning");
    RunCommandSync(std::string("netsh interface tcp set global autotuninglevel=") + level);
    PushStatus("Completed");
}

void ApplyCustomSettings(const json& msg)
{
    const bool antiStacked  = msg.value("antiStacked", false);
    const bool ioDelay      = msg.value("ioDelay", false);
    const bool ghostImpulse = msg.value("ghostImpulse", false);
    (void)msg.value("rss", false);
    (void)msg.value("qos", false);
    (void)msg.value("pso", false);

    if (antiStacked)
        EnableAntiStacked();
    else
        DisableAntiStacked();

    if (ioDelay || ghostImpulse)
        ApplyAdvancedProfile();
    else
        RevertAdvancedProfile();

    PushStatus("Renewing Network");
    RenewNetwork();
    PushStatus("Completed");
}

}
