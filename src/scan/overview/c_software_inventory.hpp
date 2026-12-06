#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_C_SOFTWARE_INVENTORY_HPP
#define CHECKER_SCAN_OVERVIEW_C_SOFTWARE_INVENTORY_HPP

#include <Windows.h>

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace checker::scan
{
    enum class EPresence
    {
        Missing,
        Installed,
        Running,
    };

    class CSoftwareInventory
    {
    public:
        [[nodiscard]] static CSoftwareInventory Capture();

        [[nodiscard]] EPresence FindService(std::wstring_view name) const;
        [[nodiscard]] bool IsProcessRunning(std::wstring_view pattern) const;
        [[nodiscard]] std::optional<DWORD> FindProcessId(std::wstring_view name) const;
        [[nodiscard]] bool IsProgramInstalled(std::wstring_view prefix) const;
        [[nodiscard]] bool IsPackageInstalled(std::wstring_view prefix) const;

    private:
        struct CProcess
        {
            std::wstring m_wstrName;
            DWORD m_uId = 0;
        };

        CSoftwareInventory() = default;

        std::unordered_map<std::wstring, bool> m_mServices;
        std::vector<CProcess> m_vProcesses;
        std::vector<std::wstring> m_vPrograms;
        std::vector<std::wstring> m_vPackages;
    };
}

#endif
