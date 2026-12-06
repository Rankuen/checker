#include "scan/overview/c_software_inventory.hpp"

#include <TlHelp32.h>

#include <algorithm>
#include <cstdint>

#include "util/c_registry_key.hpp"
#include "util/c_unique_resource.hpp"
#include "util/text.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr const wchar_t *k_uninstallKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
        constexpr const wchar_t *k_uninstallKeyWow64 =
            L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
        constexpr const wchar_t *k_packageRepositoryKey =
            L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion"
            L"\\AppModel\\Repository\\Packages";

        std::unordered_map<std::wstring, bool> CaptureServices()
        {
            std::unordered_map<std::wstring, bool> mServices;

            const util::CUniqueServiceHandle hManager{OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE)};
            if (!hManager.IsValid())
            {
                return mServices;
            }

            // some anti-cheats only register a kernel driver
            constexpr DWORD k_serviceTypes = SERVICE_WIN32 | SERVICE_DRIVER;

            DWORD uNeeded = 0;
            DWORD uCount = 0;
            EnumServicesStatusExW(hManager.Get(),
                                  SC_ENUM_PROCESS_INFO,
                                  k_serviceTypes,
                                  SERVICE_STATE_ALL,
                                  nullptr,
                                  0,
                                  &uNeeded,
                                  &uCount,
                                  nullptr,
                                  nullptr);

            std::vector<std::uint8_t> vBuffer(uNeeded);
            const BOOL bOk = EnumServicesStatusExW(hManager.Get(),
                                                   SC_ENUM_PROCESS_INFO,
                                                   k_serviceTypes,
                                                   SERVICE_STATE_ALL,
                                                   vBuffer.data(),
                                                   static_cast<DWORD>(vBuffer.size()),
                                                   &uNeeded,
                                                   &uCount,
                                                   nullptr,
                                                   nullptr);
            if (bOk == FALSE)
            {
                return mServices;
            }

            const auto *pServices = reinterpret_cast<const ENUM_SERVICE_STATUS_PROCESSW *>(vBuffer.data());
            for (DWORD uIndex = 0; uIndex < uCount; ++uIndex)
            {
                const ENUM_SERVICE_STATUS_PROCESSW &rService = pServices[uIndex];
                const bool bRunning = rService.ServiceStatusProcess.dwCurrentState == SERVICE_RUNNING;
                mServices.emplace(util::ToLower(rService.lpServiceName), bRunning);
            }

            return mServices;
        }

        void AppendPrograms(std::vector<std::wstring> &rPrograms, HKEY hRoot, const wchar_t *szPath)
        {
            const std::optional<util::CRegistryKey> uninstall = util::CRegistryKey::Open(hRoot, szPath);
            if (!uninstall)
            {
                return;
            }

            for (const std::wstring &rSubkey : uninstall->EnumerateSubkeys())
            {
                const std::optional<util::CRegistryKey> program = uninstall->OpenSubkey(rSubkey.c_str());
                if (!program)
                {
                    continue;
                }

                if (const std::optional<std::wstring> name = program->ReadString(L"DisplayName"))
                {
                    rPrograms.push_back(util::ToLower(*name));
                }
            }
        }

        bool StartsWithLower(const std::vector<std::wstring> &rItems, std::wstring_view prefix)
        {
            const std::wstring wstrPrefix = util::ToLower(prefix);
            return std::ranges::any_of(rItems, [&wstrPrefix](const std::wstring &rItem)
            {
                return rItem.starts_with(wstrPrefix);
            });
        }
    }

    CSoftwareInventory CSoftwareInventory::Capture()
    {
        CSoftwareInventory inventory;
        inventory.m_mServices = CaptureServices();

        const util::CUniqueHandle hSnapshot{CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)};
        if (hSnapshot.IsValid())
        {
            PROCESSENTRY32W entry = {};
            entry.dwSize = sizeof(entry);

            for (BOOL bMore = Process32FirstW(hSnapshot.Get(), &entry);
                 bMore != FALSE;
                 bMore = Process32NextW(hSnapshot.Get(), &entry))
            {
                inventory.m_vProcesses.push_back({util::ToLower(entry.szExeFile), entry.th32ProcessID});
            }
        }

        AppendPrograms(inventory.m_vPrograms, HKEY_LOCAL_MACHINE, k_uninstallKey);
        AppendPrograms(inventory.m_vPrograms, HKEY_LOCAL_MACHINE, k_uninstallKeyWow64);
        AppendPrograms(inventory.m_vPrograms, HKEY_CURRENT_USER, k_uninstallKey);

        if (const std::optional<util::CRegistryKey> repository = util::CRegistryKey::Open(HKEY_CURRENT_USER,
                                                                                          k_packageRepositoryKey))
        {
            for (const std::wstring &rPackage : repository->EnumerateSubkeys())
            {
                inventory.m_vPackages.push_back(util::ToLower(rPackage));
            }
        }

        return inventory;
    }

    EPresence CSoftwareInventory::FindService(std::wstring_view name) const
    {
        const auto it = m_mServices.find(util::ToLower(name));
        if (it == m_mServices.end())
        {
            return EPresence::Missing;
        }

        return it->second ? EPresence::Running : EPresence::Installed;
    }

    bool CSoftwareInventory::IsProcessRunning(std::wstring_view pattern) const
    {
        const std::wstring wstrPattern = util::ToLower(pattern);
        const bool bPrefix = wstrPattern.ends_with(L'*');
        const std::wstring_view needle = bPrefix ? std::wstring_view{wstrPattern}.substr(0, wstrPattern.size() - 1) :
                                                   std::wstring_view{wstrPattern};

        return std::ranges::any_of(m_vProcesses, [needle, bPrefix](const CProcess &rProcess)
        {
            return bPrefix ? rProcess.m_wstrName.starts_with(needle) : rProcess.m_wstrName == needle;
        });
    }

    std::optional<DWORD> CSoftwareInventory::FindProcessId(std::wstring_view name) const
    {
        const std::wstring wstrName = util::ToLower(name);
        const auto it = std::ranges::find(m_vProcesses, wstrName, &CProcess::m_wstrName);
        if (it == m_vProcesses.end())
        {
            return std::nullopt;
        }

        return it->m_uId;
    }

    bool CSoftwareInventory::IsProgramInstalled(std::wstring_view prefix) const
    {
        return StartsWithLower(m_vPrograms, prefix);
    }

    bool CSoftwareInventory::IsPackageInstalled(std::wstring_view prefix) const
    {
        return StartsWithLower(m_vPackages, prefix);
    }
}
