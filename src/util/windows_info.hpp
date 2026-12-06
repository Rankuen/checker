#pragma once
#ifndef CHECKER_UTIL_WINDOWS_INFO_HPP
#define CHECKER_UTIL_WINDOWS_INFO_HPP

#include <string>

namespace checker::util
{
    inline constexpr const wchar_t *k_currentVersionKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";

    inline constexpr int k_windows11Build = 22000;
    inline constexpr int k_windows11Version22H2Build = 22621;

    [[nodiscard]] int GetWindowsBuild();
    [[nodiscard]] std::wstring GetSystemDriveRoot();
    [[nodiscard]] std::wstring ReadComputerName();
}

#endif
