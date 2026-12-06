#include "util/c_registry_key.hpp"

#include <array>
#include <utility>

namespace checker::util
{
    CRegistryKey::CRegistryKey(HKEY hKey) noexcept :
        m_hKey{hKey}
    {
    }

    CRegistryKey::CRegistryKey(CRegistryKey &&rOther) noexcept :
        m_hKey{std::exchange(rOther.m_hKey, nullptr)}
    {
    }

    CRegistryKey &CRegistryKey::operator=(CRegistryKey &&rOther) noexcept
    {
        if (this != &rOther)
        {
            if (m_hKey != nullptr)
            {
                RegCloseKey(m_hKey);
            }

            m_hKey = std::exchange(rOther.m_hKey, nullptr);
        }

        return *this;
    }

    CRegistryKey::~CRegistryKey()
    {
        if (m_hKey != nullptr)
        {
            RegCloseKey(m_hKey);
        }
    }

    std::optional<CRegistryKey> CRegistryKey::Open(HKEY hRoot, const wchar_t *szPath)
    {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(hRoot, szPath, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        {
            return std::nullopt;
        }

        return CRegistryKey{hKey};
    }

    std::optional<CRegistryKey> CRegistryKey::Adopt(HKEY hKey)
    {
        // SetupDiOpenDevRegKey fails with INVALID_HANDLE_VALUE
        if (hKey == nullptr || hKey == INVALID_HANDLE_VALUE)
        {
            return std::nullopt;
        }

        return CRegistryKey{hKey};
    }

    std::optional<CRegistryKey> CRegistryKey::OpenSubkey(const wchar_t *szName) const
    {
        return Open(m_hKey, szName);
    }

    std::optional<std::wstring> CRegistryKey::ReadString(const wchar_t *szName) const
    {
        constexpr DWORD k_flags = RRF_RT_REG_SZ;

        DWORD uBytes = 0;
        if (RegGetValueW(m_hKey, nullptr, szName, k_flags, nullptr, nullptr, &uBytes) != ERROR_SUCCESS)
        {
            return std::nullopt;
        }

        std::wstring wstrValue(uBytes / sizeof(wchar_t), L'\0');
        if (RegGetValueW(m_hKey, nullptr, szName, k_flags, nullptr, wstrValue.data(), &uBytes) != ERROR_SUCCESS)
        {
            return std::nullopt;
        }

        wstrValue.resize(wcsnlen(wstrValue.c_str(), wstrValue.size()));
        return wstrValue;
    }

    std::optional<DWORD> CRegistryKey::ReadDword(const wchar_t *szName) const
    {
        DWORD uValue = 0;
        DWORD uBytes = sizeof(uValue);
        if (RegGetValueW(m_hKey, nullptr, szName, RRF_RT_REG_DWORD, nullptr, &uValue, &uBytes) != ERROR_SUCCESS)
        {
            return std::nullopt;
        }

        return uValue;
    }

    std::optional<std::uint64_t> CRegistryKey::ReadQword(const wchar_t *szName) const
    {
        std::uint64_t uValue = 0;
        DWORD uBytes = sizeof(uValue);
        if (RegGetValueW(m_hKey, nullptr, szName, RRF_RT_REG_QWORD, nullptr, &uValue, &uBytes) != ERROR_SUCCESS)
        {
            return std::nullopt;
        }

        return uValue;
    }

    std::optional<std::vector<std::uint8_t>> CRegistryKey::ReadBinary(const wchar_t *szName) const
    {
        DWORD uBytes = 0;
        if (RegGetValueW(m_hKey, nullptr, szName, RRF_RT_REG_BINARY, nullptr, nullptr, &uBytes) != ERROR_SUCCESS)
        {
            return std::nullopt;
        }

        std::vector<std::uint8_t> vValue(uBytes);
        if (RegGetValueW(m_hKey, nullptr, szName, RRF_RT_REG_BINARY, nullptr, vValue.data(), &uBytes) != ERROR_SUCCESS)
        {
            return std::nullopt;
        }

        vValue.resize(uBytes);
        return vValue;
    }

    std::vector<std::wstring> CRegistryKey::EnumerateSubkeys() const
    {
        constexpr DWORD k_maxKeyName = 256;

        std::vector<std::wstring> vNames;
        std::array<wchar_t, k_maxKeyName> aName = {};

        for (DWORD uIndex = 0;; ++uIndex)
        {
            DWORD uLength = k_maxKeyName;
            const LSTATUS nStatus = RegEnumKeyExW(m_hKey,
                                                  uIndex,
                                                  aName.data(),
                                                  &uLength,
                                                  nullptr,
                                                  nullptr,
                                                  nullptr,
                                                  nullptr);
            if (nStatus != ERROR_SUCCESS)
            {
                break;
            }

            vNames.emplace_back(aName.data(), uLength);
        }

        return vNames;
    }

    std::optional<std::wstring> ReadRegistryString(HKEY hRoot, const wchar_t *szPath, const wchar_t *szName)
    {
        const std::optional<CRegistryKey> key = CRegistryKey::Open(hRoot, szPath);
        if (!key)
        {
            return std::nullopt;
        }

        return key->ReadString(szName);
    }

    std::optional<DWORD> ReadRegistryDword(HKEY hRoot, const wchar_t *szPath, const wchar_t *szName)
    {
        const std::optional<CRegistryKey> key = CRegistryKey::Open(hRoot, szPath);
        if (!key)
        {
            return std::nullopt;
        }

        return key->ReadDword(szName);
    }
}
