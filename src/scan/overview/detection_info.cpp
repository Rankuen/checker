#include "scan/overview/detection_info.hpp"

#include <Windows.h>

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace checker::scan
{
    namespace
    {
        using CNames = std::array<std::wstring_view, 4>;

        struct CDetectionRule
        {
            std::string_view m_name;
            CNames m_services;
            CNames m_processes;
            CNames m_programs;
            std::wstring_view m_package;
            std::wstring_view m_file;
        };

        constexpr std::array k_antiCheats = {
            CDetectionRule{.m_name = "BattlEye",
                           .m_services = {L"BEService"},
                           .m_processes = {L"BEService.exe", L"BEService_x64.exe"}},
            CDetectionRule{.m_name = "Easy Anti-Cheat",
                           .m_services = {L"EasyAntiCheat", L"EasyAntiCheat_EOS"},
                           .m_processes = {L"EasyAntiCheat*"}},
            CDetectionRule{.m_name = "Riot Vanguard",
                           .m_services = {L"vgc", L"vgk"},
                           .m_processes = {L"vgtray.exe"},
                           .m_programs = {L"Riot Vanguard"}},
            CDetectionRule{.m_name = "FACEIT",
                           .m_services = {L"FACEIT"},
                           .m_processes = {L"faceit.exe", L"FACEITService.exe"},
                           .m_programs = {L"FACEIT"}},
            CDetectionRule{.m_name = "ESEA",
                           .m_services = {L"ESEADriver2"},
                           .m_processes = {L"ESEA*"},
                           .m_programs = {L"ESEA"}},
            CDetectionRule{.m_name = "EA Javelin",
                           .m_services = {L"EAAntiCheatService"},
                           .m_processes = {L"EAAntiCheat*"},
                           .m_programs = {L"EA AntiCheat", L"EA Anti Cheat"}},
            CDetectionRule{.m_name = "Tencent ACE",
                           .m_services = {L"ACE-BASE", L"ACE-GAME"},
                           .m_processes = {L"SGuard64.exe", L"SGuardSvc64.exe"}},
            CDetectionRule{.m_name = "HoYoProtect", .m_services = {L"HoYoKProtect", L"mhyprot3", L"mhyprot2"}},
            CDetectionRule{.m_name = "Denuvo Anti-Cheat", .m_services = {L"denuvo-anticheat"}},
            CDetectionRule{.m_name = "nProtect GameGuard",
                           .m_services = {L"npggsvc"},
                           .m_processes = {L"GameMon.des", L"GameMon64.des"}},
            CDetectionRule{.m_name = "XIGNCODE3", .m_services = {L"xhunter1"}, .m_processes = {L"xxd-0.xem"}},
            CDetectionRule{.m_name = "NetEase Protect", .m_services = {L"NeacSafe64"}},
            CDetectionRule{.m_name = "Ubisoft Anti-Cheat", .m_programs = {L"Ubisoft Anti-Cheat"}},
            CDetectionRule{.m_name = "PunkBuster",
                           .m_services = {L"PnkBstrA", L"PnkBstrB"},
                           .m_processes = {L"PnkBstrA.exe", L"PnkBstrB.exe"},
                           .m_programs = {L"PunkBuster"}},
        };

        constexpr std::array k_debuggers = {
            CDetectionRule{.m_name = "Cheat Engine",
                           .m_processes = {L"cheatengine*", L"Cheat Engine.exe"},
                           .m_programs = {L"Cheat Engine"}},
            CDetectionRule{.m_name = "Process Hacker",
                           .m_processes = {L"ProcessHacker.exe"},
                           .m_programs = {L"Process Hacker"}},
            CDetectionRule{.m_name = "System Informer",
                           .m_processes = {L"SystemInformer.exe"},
                           .m_programs = {L"System Informer"}},
            CDetectionRule{.m_name = "x64dbg",
                           .m_processes = {L"x64dbg.exe", L"x32dbg.exe", L"x96dbg.exe"},
                           .m_programs = {L"x64dbg"}},
            CDetectionRule{.m_name = "IDA",
                           .m_processes = {L"ida.exe", L"ida64.exe"},
                           .m_programs = {L"IDA Pro", L"IDA Freeware", L"IDA Home"}},
            CDetectionRule{.m_name = "Ghidra", .m_programs = {L"Ghidra"}},
            CDetectionRule{.m_name = "Binary Ninja",
                           .m_processes = {L"binaryninja.exe"},
                           .m_programs = {L"Binary Ninja"}},
            CDetectionRule{.m_name = "WinDbg",
                           .m_processes = {L"windbg.exe", L"DbgX.Shell.exe"},
                           .m_package = L"Microsoft.WinDbg",
                           .m_file = L"%ProgramFiles(x86)%\\Windows Kits\\10\\Debuggers\\x64\\windbg.exe"},
            CDetectionRule{.m_name = "OllyDbg", .m_processes = {L"ollydbg.exe"}, .m_programs = {L"OllyDbg"}},
            CDetectionRule{.m_name = "dnSpy", .m_processes = {L"dnSpy.exe", L"dnSpy-x86.exe"}},
            CDetectionRule{.m_name = "ReClass.NET", .m_processes = {L"ReClass.NET.exe", L"ReClass.NET_x86.exe"}},
            CDetectionRule{.m_name = "Process Monitor", .m_processes = {L"Procmon.exe", L"Procmon64.exe"}},
            CDetectionRule{.m_name = "Process Explorer", .m_processes = {L"procexp.exe", L"procexp64.exe"}},
            CDetectionRule{.m_name = "API Monitor",
                           .m_processes = {L"apimonitor-x64.exe", L"apimonitor-x86.exe"},
                           .m_programs = {L"API Monitor"}},
            CDetectionRule{.m_name = "HxD", .m_processes = {L"HxD.exe"}, .m_programs = {L"HxD"}},
            CDetectionRule{.m_name = "Wireshark", .m_processes = {L"Wireshark.exe"}, .m_programs = {L"Wireshark"}},
            CDetectionRule{.m_name = "Fiddler",
                           .m_processes = {L"Fiddler.exe", L"Fiddler Everywhere.exe"},
                           .m_programs = {L"Fiddler", L"Progress Telerik Fiddler"}},
            CDetectionRule{.m_name = "HTTP Debugger",
                           .m_processes = {L"HTTPDebuggerUI.exe", L"HTTPDebuggerSvc.exe"},
                           .m_programs = {L"HTTP Debugger"}},
            CDetectionRule{.m_name = "Charles Proxy", .m_processes = {L"Charles.exe"}, .m_programs = {L"Charles"}},
            CDetectionRule{.m_name = "mitmproxy",
                           .m_processes = {L"mitmproxy.exe", L"mitmdump.exe", L"mitmweb.exe"},
                           .m_programs = {L"mitmproxy"}},
        };

        bool FileExists(std::wstring_view path)
        {
            constexpr DWORD k_maxExpandedPath = 1024;

            std::array<wchar_t, k_maxExpandedPath> aExpanded = {};
            if (ExpandEnvironmentStringsW(std::wstring{path}.c_str(), aExpanded.data(), k_maxExpandedPath) == 0)
            {
                return false;
            }

            const DWORD uAttributes = GetFileAttributesW(aExpanded.data());
            return uAttributes != INVALID_FILE_ATTRIBUTES && (uAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
        }

        EStatus Detect(const CSoftwareInventory &rInventory, const CDetectionRule &rRule)
        {
            bool bInstalled = false;

            for (const std::wstring_view service : rRule.m_services)
            {
                if (service.empty())
                {
                    continue;
                }

                const EPresence ePresence = rInventory.FindService(service);
                if (ePresence == EPresence::Running)
                {
                    return EStatus::Running;
                }

                bInstalled = bInstalled || ePresence == EPresence::Installed;
            }

            for (const std::wstring_view process : rRule.m_processes)
            {
                if (!process.empty() && rInventory.IsProcessRunning(process))
                {
                    return EStatus::Running;
                }
            }

            for (const std::wstring_view program : rRule.m_programs)
            {
                bInstalled = bInstalled || (!program.empty() && rInventory.IsProgramInstalled(program));
            }

            bInstalled = bInstalled ||
                         (!rRule.m_package.empty() && rInventory.IsPackageInstalled(rRule.m_package)) ||
                         (!rRule.m_file.empty() && FileExists(rRule.m_file));

            return bInstalled ? EStatus::Installed : EStatus::NotDetected;
        }

        CSection Collect(std::string strId, const CSoftwareInventory &rInventory, std::span<const CDetectionRule> rules)
        {
            CSection section{std::move(strId), {}};
            for (const CDetectionRule &rRule : rules)
            {
                section.m_vEntries.push_back(MakeStatus(std::string{rRule.m_name}, Detect(rInventory, rRule)));
            }

            return section;
        }
    }

    CSection CollectAntiCheats(const CSoftwareInventory &rInventory)
    {
        return Collect("antiCheats", rInventory, k_antiCheats);
    }

    CSection CollectDebuggers(const CSoftwareInventory &rInventory)
    {
        return Collect("debuggers", rInventory, k_debuggers);
    }
}
