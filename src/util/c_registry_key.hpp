#pragma once
#ifndef CHECKER_UTIL_C_REGISTRY_KEY_HPP
#define CHECKER_UTIL_C_REGISTRY_KEY_HPP

#include <Windows.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace checker::util
{
    class CRegistryKey
    {
    public:
        CRegistryKey(const CRegistryKey &) = delete;
        CRegistryKey &operator=(const CRegistryKey &) = delete;
        CRegistryKey(CRegistryKey &&rOther) noexcept;
        CRegistryKey &operator=(CRegistryKey &&rOther) noexcept;
        ~CRegistryKey();

        [[nodiscard]] static std::optional<CRegistryKey> Open(HKEY hRoot, const wchar_t *szPath);
        [[nodiscard]] static std::optional<CRegistryKey> Adopt(HKEY hKey);

        [[nodiscard]] std::optional<CRegistryKey> OpenSubkey(const wchar_t *szName) const;
        [[nodiscard]] std::optional<std::wstring> ReadString(const wchar_t *szName) const;
        [[nodiscard]] std::optional<DWORD> ReadDword(const wchar_t *szName) const;
        [[nodiscard]] std::optional<std::uint64_t> ReadQword(const wchar_t *szName) const;
        [[nodiscard]] std::optional<std::vector<std::uint8_t>> ReadBinary(const wchar_t *szName) const;
        [[nodiscard]] std::vector<std::wstring> EnumerateSubkeys() const;

    private:
        explicit CRegistryKey(HKEY hKey) noexcept;

        HKEY m_hKey = nullptr;
    };

    [[nodiscard]] std::optional<std::wstring> ReadRegistryString(HKEY hRoot,
                                                                 const wchar_t *szPath,
                                                                 const wchar_t *szName);

    [[nodiscard]] std::optional<DWORD> ReadRegistryDword(HKEY hRoot, const wchar_t *szPath, const wchar_t *szName);
}

#endif
