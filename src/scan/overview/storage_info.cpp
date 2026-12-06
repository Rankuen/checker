#include "scan/overview/storage_info.hpp"

#include <Windows.h>
#include <winioctl.h>

#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "scan/overview/size_format.hpp"
#include "util/storage_device.hpp"
#include "util/windows_info.hpp"

namespace checker::scan
{
    namespace
    {
        std::string DescribeBus(HANDLE hDisk)
        {
            const std::optional<util::CStorageDescriptor> descriptor = util::QueryStorageDescriptor(hDisk);
            if (!descriptor)
            {
                return {};
            }

            const std::optional<bool> seekPenalty = util::QueryIncursSeekPenalty(hDisk);
            const std::string_view media = !seekPenalty ? "" : *seekPenalty ? "HDD" : "SSD";

            switch (descriptor->m_eBusType)
            {
            case BusTypeNvme:
                return "NVMe";
            case BusTypeSata:
                return media.empty() ? "SATA" : std::format("SATA {}", media);
            case BusTypeUsb:
                return media.empty() ? "USB" : std::format("USB {}", media);
            case BusTypeRAID:
                return "RAID";
            case BusTypeSpaces:
                return "Storage Spaces";
            case BusTypeVirtual:
                [[fallthrough]];
            case BusTypeFileBackedVirtual:
                return "Virtual";
            default:
                return std::string{media};
            }
        }
    }

    void CollectSystemDisk(std::vector<CEntry> &rEntries)
    {
        const std::wstring wstrRoot = util::GetSystemDriveRoot();
        if (wstrRoot.empty())
        {
            return;
        }

        ULARGE_INTEGER total = {};
        ULARGE_INTEGER available = {};
        if (GetDiskFreeSpaceExW(wstrRoot.c_str(), &available, &total, nullptr) == FALSE)
        {
            return;
        }

        std::string strBus;
        if (const std::optional<DWORD> diskNumber = util::FindDiskNumber(wstrRoot.front()))
        {
            const util::CUniqueHandle hDisk = util::OpenPhysicalDrive(*diskNumber);
            if (hDisk.IsValid())
            {
                strBus = DescribeBus(hDisk.Get());
            }
        }

        const std::string strValue = std::format("{}|{}|{}",
                                                 strBus,
                                                 FormatStorageSize(total.QuadPart),
                                                 FormatStorageSize(available.QuadPart));
        rEntries.push_back(MakeValue("systemDisk", strValue, EValueKind::Disk));
    }
}
