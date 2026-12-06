#pragma once
#ifndef CHECKER_UTIL_DEVICE_QUERY_HPP
#define CHECKER_UTIL_DEVICE_QUERY_HPP

#include <Windows.h>
#include <SetupAPI.h>

#include <concepts>
#include <optional>
#include <string>

#include "util/c_registry_key.hpp"
#include "util/c_unique_resource.hpp"

namespace checker::util
{
    // zero access is enough for property queries
    [[nodiscard]] CUniqueHandle OpenDeviceForQuery(const std::wstring &rPath);

    [[nodiscard]] std::optional<std::wstring> ReadDeviceProperty(HDEVINFO hSet,
                                                                 SP_DEVINFO_DATA &rDevice,
                                                                 DWORD uProperty);

    [[nodiscard]] std::optional<std::wstring> ReadDeviceInstanceId(HDEVINFO hSet, SP_DEVINFO_DATA &rDevice);

    [[nodiscard]] std::optional<CRegistryKey> OpenDeviceKey(HDEVINFO hSet, SP_DEVINFO_DATA &rDevice, DWORD uKeyType);

    template<std::invocable<HDEVINFO, SP_DEVINFO_DATA &> Visitor>
    void ForEachPresentDevice(const GUID &rClass, Visitor &&rVisitor)
    {
        const CUniqueDeviceInfoSet hDevices{SetupDiGetClassDevsW(&rClass, nullptr, nullptr, DIGCF_PRESENT)};
        if (!hDevices.IsValid())
        {
            return;
        }

        SP_DEVINFO_DATA device = {};
        device.cbSize = sizeof(device);

        for (DWORD uIndex = 0; SetupDiEnumDeviceInfo(hDevices.Get(), uIndex, &device) != FALSE; ++uIndex)
        {
            rVisitor(hDevices.Get(), device);
        }
    }
}

#endif
