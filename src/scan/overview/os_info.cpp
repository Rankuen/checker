#include "scan/overview/os_info.hpp"

#include <Windows.h>

#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "util/c_registry_key.hpp"
#include "util/text.hpp"
#include "util/windows_info.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr int k_earliestPlausibleYear = 2000;

        // InstallTime is a FILETIME
        constexpr std::uint64_t k_filetimeTicksPerSecond = 10'000'000;
        constexpr std::uint64_t k_filetimeToUnixSeconds = 11'644'473'600;

        constexpr ULONGLONG k_millisecondsPerSecond = 1000;

        bool IsPlausibleDate(std::chrono::sys_days date)
        {
            const std::chrono::sys_days earliest = std::chrono::year{k_earliestPlausibleYear} / 1 / 1;
            const std::chrono::sys_days today = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now());
            return date >= earliest && date <= today;
        }

        std::optional<std::chrono::sys_days> ToPlausibleDate(std::uint64_t uUnixSeconds)
        {
            const std::chrono::sys_seconds instant{std::chrono::seconds{uUnixSeconds}};
            const std::chrono::sys_days date = std::chrono::floor<std::chrono::days>(instant);
            if (!IsPlausibleDate(date))
            {
                return std::nullopt;
            }

            return date;
        }

        // reset by every feature update
        std::optional<std::chrono::sys_days> ReadInstallDate(const util::CRegistryKey &rKey)
        {
            if (const std::optional<std::uint64_t> installTime = rKey.ReadQword(L"InstallTime"))
            {
                const std::uint64_t uSeconds = *installTime / k_filetimeTicksPerSecond;
                if (uSeconds > k_filetimeToUnixSeconds)
                {
                    const std::uint64_t uUnixSeconds = uSeconds - k_filetimeToUnixSeconds;
                    const std::optional<std::chrono::sys_days> date = ToPlausibleDate(uUnixSeconds);
                    if (date)
                    {
                        return date;
                    }
                }
            }

            if (const std::optional<DWORD> installDate = rKey.ReadDword(L"InstallDate"))
            {
                return ToPlausibleDate(*installDate);
            }

            return std::nullopt;
        }

        void AddVersion(std::vector<CEntry> &rEntries)
        {
            const std::optional<util::CRegistryKey> key = util::CRegistryKey::Open(HKEY_LOCAL_MACHINE,
                                                                                   util::k_currentVersionKey);
            if (!key)
            {
                return;
            }

            const std::string strBuild = util::ToUtf8(key->ReadString(L"CurrentBuild").value_or(L""));
            const int nBuild = util::ParseInt(strBuild).value_or(0);

            constexpr std::string_view k_windows10 = "Windows 10";
            std::string strProduct = util::ToUtf8(key->ReadString(L"ProductName").value_or(L"Windows"));
            // ProductName still says Windows 10 on 11
            if (nBuild >= util::k_windows11Build && strProduct.starts_with(k_windows10))
            {
                strProduct.replace(0, k_windows10.size(), "Windows 11");
            }

            std::optional<std::wstring> displayVersion = key->ReadString(L"DisplayVersion");
            if (!displayVersion)
            {
                displayVersion = key->ReadString(L"ReleaseId");
            }

            if (displayVersion)
            {
                strProduct = util::JoinWords(strProduct, util::ToUtf8(*displayVersion));
            }

            rEntries.push_back(MakeText("os", strProduct));

            if (!strBuild.empty())
            {
                const std::optional<DWORD> revision = key->ReadDword(L"UBR");
                rEntries.push_back(MakeText("build", revision ? std::format("{}.{}", strBuild, *revision) : strBuild));
            }

            if (const std::optional<std::chrono::sys_days> installed = ReadInstallDate(*key))
            {
                rEntries.push_back(MakeValue("installDate", std::format("{:%F}", *installed), EValueKind::Date));
            }
        }

        void AddArchitecture(std::vector<CEntry> &rEntries)
        {
            SYSTEM_INFO systemInfo = {};
            GetNativeSystemInfo(&systemInfo);

            switch (systemInfo.wProcessorArchitecture)
            {
            case PROCESSOR_ARCHITECTURE_AMD64:
                rEntries.push_back(MakeText("architecture", "x64"));
                break;
            case PROCESSOR_ARCHITECTURE_ARM64:
                rEntries.push_back(MakeText("architecture", "ARM64"));
                break;
            case PROCESSOR_ARCHITECTURE_INTEL:
                rEntries.push_back(MakeText("architecture", "x86"));
                break;
            default:
                break;
            }
        }

        void AddUptime(std::vector<CEntry> &rEntries)
        {
            const ULONGLONG uSeconds = GetTickCount64() / k_millisecondsPerSecond;
            rEntries.push_back(MakeValue("uptime", std::to_string(uSeconds), EValueKind::Duration));
        }
    }

    void CollectOperatingSystem(std::vector<CEntry> &rEntries)
    {
        AddVersion(rEntries);
        AddArchitecture(rEntries);
        AddUptime(rEntries);
    }
}
