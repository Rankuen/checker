#include "util/windows_info.hpp"

#include <Windows.h>

#include <array>

#include "util/c_registry_key.hpp"
#include "util/text.hpp"

namespace checker::util
{
    int GetWindowsBuild()
    {
        const std::wstring wstrBuild = ReadRegistryString(HKEY_LOCAL_MACHINE, k_currentVersionKey, L"CurrentBuild")
                                           .value_or(L"0");
        return ParseInt(ToUtf8(wstrBuild)).value_or(0);
    }

    std::wstring GetSystemDriveRoot()
    {
        constexpr std::size_t k_rootLength = 3;

        std::array<wchar_t, MAX_PATH> aWindows = {};
        if (GetSystemWindowsDirectoryW(aWindows.data(), MAX_PATH) < k_rootLength)
        {
            return {};
        }

        return std::wstring{aWindows.data(), k_rootLength};
    }

    std::wstring ReadComputerName()
    {
        constexpr DWORD k_maxComputerName = 256;

        std::array<wchar_t, k_maxComputerName> aName = {};
        DWORD uLength = k_maxComputerName;
        if (GetComputerNameExW(ComputerNamePhysicalDnsHostname, aName.data(), &uLength) == FALSE)
        {
            return {};
        }

        return std::wstring{aName.data(), uLength};
    }
}
