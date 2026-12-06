#include "scan/serials/serial_sections.hpp"

#include <winsock2.h>
#include <ws2ipdef.h>
#include <Windows.h>
#include <devguid.h>
#include <iphlpapi.h>
#include <SetupAPI.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "util/device_query.hpp"
#include "util/storage_device.hpp"
#include "util/text.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr DWORD k_maxPhysicalDrives = 32;
        constexpr std::size_t k_macLength = 6;

        // EDID 1.4 display descriptors
        constexpr std::size_t k_edidMinimumSize = 128;
        constexpr std::size_t k_edidSerialNumber = 0x0C;
        constexpr std::array<std::size_t, 4> k_edidDescriptors = {0x36, 0x48, 0x5A, 0x6C};
        constexpr std::size_t k_edidTagOffset = 3;
        constexpr std::size_t k_edidTextOffset = 5;
        constexpr std::size_t k_edidTextLength = 13;
        constexpr std::uint8_t k_edidTagSerial = 0xFF;
        constexpr std::uint8_t k_edidTagName = 0xFC;

        constexpr int k_volumeSerialHighShift = 16;
        constexpr DWORD k_volumeSerialLowMask = 0xFFFF;

        std::string ReadDiskSerial(HANDLE hDisk, const util::CStorageDescriptor &rDescriptor)
        {
            // stornvme reports the namespace EUI-64 as the serial
            if (rDescriptor.m_eBusType == BusTypeNvme)
            {
                if (std::optional<std::string> serial = util::QueryNvmeSerial(hDisk))
                {
                    return std::move(*serial);
                }
            }

            std::string strSerial = rDescriptor.m_strSerial;
            if (strSerial.ends_with('.'))
            {
                strSerial.pop_back();
            }

            return strSerial;
        }

        void AddPhysicalDisks(CSection &rSection)
        {
            for (DWORD uDrive = 0; uDrive < k_maxPhysicalDrives; ++uDrive)
            {
                const util::CUniqueHandle hDisk = util::OpenPhysicalDrive(uDrive);
                if (!hDisk.IsValid())
                {
                    continue;
                }

                const std::optional<util::CStorageDescriptor> descriptor = util::QueryStorageDescriptor(hDisk.Get());
                if (!descriptor)
                {
                    continue;
                }

                const std::string strDisk = std::format("Disk {}", uDrive);
                const std::string strModel = descriptor->m_strModel.empty() ? strDisk : descriptor->m_strModel;
                rSection.m_vEntries.push_back(MakeSerial(strModel, ReadDiskSerial(hDisk.Get(), *descriptor), strDisk));
            }
        }

        void AddVolumeSerials(CSection &rSection)
        {
            const DWORD uDrives = GetLogicalDrives();
            for (wchar_t cLetter = L'A'; cLetter <= L'Z'; ++cLetter)
            {
                if ((uDrives & (1u << (cLetter - L'A'))) == 0)
                {
                    continue;
                }

                const std::wstring wstrRoot = std::format(L"{}:\\", cLetter);
                if (GetDriveTypeW(wstrRoot.c_str()) != DRIVE_FIXED)
                {
                    continue;
                }

                DWORD uSerial = 0;
                const BOOL bOk = GetVolumeInformationW(wstrRoot.c_str(),
                                                       nullptr,
                                                       0,
                                                       &uSerial,
                                                       nullptr,
                                                       nullptr,
                                                       nullptr,
                                                       0);
                if (bOk == FALSE)
                {
                    continue;
                }

                const std::string strSerial = std::format("{:04X}-{:04X}",
                                                          uSerial >> k_volumeSerialHighShift,
                                                          uSerial & k_volumeSerialLowMask);
                const std::string strVolume = std::format("Volume {}:", static_cast<char>(cLetter));
                rSection.m_vEntries.push_back(MakeSerial(strVolume, strSerial));
            }
        }

        std::string ReadEdidText(std::span<const std::uint8_t> edid, std::uint8_t uTag)
        {
            for (const std::size_t nOffset : k_edidDescriptors)
            {
                const bool bDisplayDescriptor = edid[nOffset] == 0 && edid[nOffset + 1] == 0 && edid[nOffset + 2] == 0;
                if (!bDisplayDescriptor || edid[nOffset + k_edidTagOffset] != uTag)
                {
                    continue;
                }

                const char *szText = reinterpret_cast<const char *>(edid.data() + nOffset + k_edidTextOffset);
                const std::string_view text{szText, k_edidTextLength};
                return util::Trim(text.substr(0, text.find('\n')));
            }

            return {};
        }

        void AddMonitors(CSection &rSection)
        {
            util::ForEachPresentDevice(GUID_DEVCLASS_MONITOR, [&rSection](HDEVINFO hSet, SP_DEVINFO_DATA &rDevice)
            {
                const std::optional<util::CRegistryKey> parameters = util::OpenDeviceKey(hSet, rDevice, DIREG_DEV);
                const std::optional<std::vector<std::uint8_t>> edid = parameters ? parameters->ReadBinary(L"EDID") :
                                                                                   std::nullopt;
                if (!edid || edid->size() < k_edidMinimumSize)
                {
                    return;
                }

                std::string strName = ReadEdidText(*edid, k_edidTagName);
                if (strName.empty())
                {
                    strName = "Monitor";
                }

                std::string strSerial = ReadEdidText(*edid, k_edidTagSerial);
                if (strSerial.empty())
                {
                    std::uint32_t uSerial = 0;
                    std::memcpy(&uSerial, edid->data() + k_edidSerialNumber, sizeof(uSerial));
                    strSerial = uSerial != 0 ? std::to_string(uSerial) : "";
                }

                rSection.m_vEntries.push_back(MakeSerial(strName, strSerial));
            });
        }

        void AddGraphicsDevices(CSection &rSection)
        {
            util::ForEachPresentDevice(GUID_DEVCLASS_DISPLAY, [&rSection](HDEVINFO hSet, SP_DEVINFO_DATA &rDevice)
            {
                const std::optional<std::wstring> instance = util::ReadDeviceInstanceId(hSet, rDevice);
                if (!instance)
                {
                    return;
                }

                const std::optional<std::wstring> name = util::ReadDeviceProperty(hSet, rDevice, SPDRP_DEVICEDESC);
                const std::wstring wstrName = name.value_or(L"GPU");
                rSection.m_vEntries.push_back(MakeSerial(util::ToUtf8(wstrName), util::ToUtf8(*instance)));
            });
        }
    }

    CSection CollectStorageSerials()
    {
        CSection section{"serialStorage", {}};
        AddPhysicalDisks(section);
        AddVolumeSerials(section);
        return section;
    }

    CSection CollectNetworkSerials()
    {
        CSection section{"serialNetwork", {}};

        constexpr ULONG k_flags = GAA_FLAG_SKIP_UNICAST |
                                  GAA_FLAG_SKIP_ANYCAST |
                                  GAA_FLAG_SKIP_MULTICAST |
                                  GAA_FLAG_SKIP_DNS_SERVER;
        ULONG uSize = 0;
        GetAdaptersAddresses(AF_UNSPEC, k_flags, nullptr, nullptr, &uSize);
        if (uSize == 0)
        {
            return section;
        }

        std::vector<std::uint8_t> vBuffer(uSize);
        auto *pFirst = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(vBuffer.data());
        if (GetAdaptersAddresses(AF_UNSPEC, k_flags, nullptr, pFirst, &uSize) != NO_ERROR)
        {
            return section;
        }

        for (const IP_ADAPTER_ADDRESSES *pAdapter = pFirst; pAdapter != nullptr; pAdapter = pAdapter->Next)
        {
            if (pAdapter->PhysicalAddressLength != k_macLength)
            {
                continue;
            }

            // same filter as Get-NetAdapter -Physical
            MIB_IF_ROW2 row = {};
            row.InterfaceLuid = pAdapter->Luid;
            if (GetIfEntry2(&row) != NO_ERROR || row.InterfaceAndOperStatusFlags.HardwareInterface == FALSE)
            {
                continue;
            }

            const std::string strCurrent = util::ToHex({pAdapter->PhysicalAddress, k_macLength}, ":");
            const std::string strPermanent = util::ToHex({row.PermanentPhysicalAddress, k_macLength}, ":");
            const bool bChanged = strPermanent != strCurrent && strPermanent != "00:00:00:00:00:00";
            const std::string strDetail = bChanged ? strPermanent : std::string{};
            section.m_vEntries.push_back(MakeSerial(util::ToUtf8(pAdapter->FriendlyName), strCurrent, strDetail));
        }

        return section;
    }

    CSection CollectDisplaySerials()
    {
        CSection section{"serialDisplay", {}};
        AddMonitors(section);
        AddGraphicsDevices(section);
        return section;
    }
}
