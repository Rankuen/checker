#pragma once
#ifndef CHECKER_UTIL_C_WMI_SESSION_HPP
#define CHECKER_UTIL_C_WMI_SESSION_HPP

#include <Windows.h>
#include <WbemIdl.h>
#include <wrl/client.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace checker::util
{
    class CWmiObject
    {
    public:
        explicit CWmiObject(Microsoft::WRL::ComPtr<IWbemClassObject> cpObject) noexcept;

        [[nodiscard]] std::optional<std::int32_t> GetInt(const wchar_t *szName) const;
        [[nodiscard]] std::vector<std::int32_t> GetIntArray(const wchar_t *szName) const;

    private:
        Microsoft::WRL::ComPtr<IWbemClassObject> m_cpObject;
    };

    class CWmiSession
    {
    public:
        [[nodiscard]] static std::optional<CWmiSession> Connect(const wchar_t *szNamespace);

        [[nodiscard]] std::optional<std::vector<CWmiObject>> Query(const wchar_t *szQuery) const;

    private:
        explicit CWmiSession(Microsoft::WRL::ComPtr<IWbemServices> cpServices) noexcept;

        Microsoft::WRL::ComPtr<IWbemServices> m_cpServices;
    };
}

#endif
