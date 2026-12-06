#include "util/device_query.hpp"

#include <array>

namespace checker::util
{
    namespace
    {
        constexpr DWORD k_maxPropertyChars = 512;
    }

    CUniqueHandle OpenDeviceForQuery(const std::wstring &rPath)
    {
        return CUniqueHandle{CreateFileW(rPath.c_str(),
                                         0,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE,
                                         nullptr,
                                         OPEN_EXISTING,
                                         0,
                                         nullptr)};
    }

    std::optional<std::wstring> ReadDeviceProperty(HDEVINFO hSet, SP_DEVINFO_DATA &rDevice, DWORD uProperty)
    {
        std::array<wchar_t, k_maxPropertyChars> aBuffer = {};
        const DWORD uCapacity = static_cast<DWORD>((aBuffer.size() - 1) * sizeof(wchar_t));
        if (SetupDiGetDeviceRegistryPropertyW(hSet,
                                              &rDevice,
                                              uProperty,
                                              nullptr,
                                              reinterpret_cast<BYTE *>(aBuffer.data()),
                                              uCapacity,
                                              nullptr) == FALSE)
        {
            return std::nullopt;
        }

        return std::wstring{aBuffer.data()};
    }

    std::optional<std::wstring> ReadDeviceInstanceId(HDEVINFO hSet, SP_DEVINFO_DATA &rDevice)
    {
        std::array<wchar_t, k_maxPropertyChars> aBuffer = {};
        const DWORD uCapacity = static_cast<DWORD>(aBuffer.size());
        if (SetupDiGetDeviceInstanceIdW(hSet, &rDevice, aBuffer.data(), uCapacity, nullptr) == FALSE)
        {
            return std::nullopt;
        }

        return std::wstring{aBuffer.data()};
    }

    std::optional<CRegistryKey> OpenDeviceKey(HDEVINFO hSet, SP_DEVINFO_DATA &rDevice, DWORD uKeyType)
    {
        return CRegistryKey::Adopt(SetupDiOpenDevRegKey(hSet, &rDevice, DICS_FLAG_GLOBAL, 0, uKeyType, KEY_READ));
    }
}
