#pragma once
#ifndef CHECKER_UTIL_STORAGE_DEVICE_HPP
#define CHECKER_UTIL_STORAGE_DEVICE_HPP

#include <Windows.h>
#include <winioctl.h>

#include <optional>
#include <string>

#include "util/c_unique_resource.hpp"

namespace checker::util
{
    struct CStorageDescriptor
    {
        std::string m_strModel;
        std::string m_strSerial;
        STORAGE_BUS_TYPE m_eBusType = BusTypeUnknown;
    };

    [[nodiscard]] CUniqueHandle OpenPhysicalDrive(DWORD uIndex);
    [[nodiscard]] std::optional<DWORD> FindDiskNumber(wchar_t cDrive);

    [[nodiscard]] std::optional<CStorageDescriptor> QueryStorageDescriptor(HANDLE hDisk);
    [[nodiscard]] std::optional<std::string> QueryNvmeSerial(HANDLE hDisk);
    [[nodiscard]] std::optional<bool> QueryIncursSeekPenalty(HANDLE hDisk);
}

#endif
