#include "util/storage_device.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string_view>
#include <vector>

#include "util/device_query.hpp"
#include "util/text.hpp"

namespace checker::util
{
    namespace
    {
        constexpr DWORD k_descriptorBufferSize = 1024;

        // NVMe 1.4, identify controller: SN is bytes 4..23
        constexpr DWORD k_nvmeIdentifyController = 1;
        constexpr DWORD k_nvmeIdentifySize = 4096;
        constexpr std::size_t k_nvmeSerialOffset = 4;
        constexpr std::size_t k_nvmeSerialLength = 20;

        bool QueryProperty(HANDLE hDisk,
                           STORAGE_PROPERTY_ID eProperty,
                           void *pOutput,
                           DWORD uOutputSize,
                           DWORD &rReturned)
        {
            STORAGE_PROPERTY_QUERY query = {};
            query.PropertyId = eProperty;
            query.QueryType = PropertyStandardQuery;

            return DeviceIoControl(hDisk,
                                   IOCTL_STORAGE_QUERY_PROPERTY,
                                   &query,
                                   sizeof(query),
                                   pOutput,
                                   uOutputSize,
                                   &rReturned,
                                   nullptr) != FALSE;
        }

        std::string ReadDescriptorString(std::span<const std::uint8_t> descriptor, DWORD uOffset)
        {
            if (uOffset == 0 || uOffset >= descriptor.size())
            {
                return {};
            }

            const char *szText = reinterpret_cast<const char *>(descriptor.data() + uOffset);
            return Trim({szText, strnlen(szText, descriptor.size() - uOffset)});
        }
    }

    CUniqueHandle OpenPhysicalDrive(DWORD uIndex)
    {
        return OpenDeviceForQuery(std::format(L"\\\\.\\PhysicalDrive{}", uIndex));
    }

    std::optional<DWORD> FindDiskNumber(wchar_t cDrive)
    {
        const CUniqueHandle hVolume = OpenDeviceForQuery(std::format(L"\\\\.\\{}:", cDrive));
        if (!hVolume.IsValid())
        {
            return std::nullopt;
        }

        VOLUME_DISK_EXTENTS extents = {};
        DWORD uReturned = 0;
        const BOOL bOk = DeviceIoControl(hVolume.Get(),
                                         IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,
                                         nullptr,
                                         0,
                                         &extents,
                                         sizeof(extents),
                                         &uReturned,
                                         nullptr);
        if (bOk == FALSE || extents.NumberOfDiskExtents == 0)
        {
            return std::nullopt;
        }

        return extents.Extents[0].DiskNumber;
    }

    std::optional<CStorageDescriptor> QueryStorageDescriptor(HANDLE hDisk)
    {
        std::vector<std::uint8_t> vBuffer(k_descriptorBufferSize);
        DWORD uReturned = 0;
        if (!QueryProperty(hDisk, StorageDeviceProperty, vBuffer.data(), k_descriptorBufferSize, uReturned))
        {
            return std::nullopt;
        }

        const auto *pDescriptor = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR *>(vBuffer.data());
        const std::span<const std::uint8_t> descriptor{vBuffer.data(), uReturned};

        const std::string strVendor = ReadDescriptorString(descriptor, pDescriptor->VendorIdOffset);
        const std::string strProduct = ReadDescriptorString(descriptor, pDescriptor->ProductIdOffset);

        CStorageDescriptor result;
        result.m_strModel = strVendor.empty() || strProduct.starts_with(strVendor) ? strProduct :
                                                                                     JoinWords(strVendor, strProduct);
        result.m_strSerial = ReadDescriptorString(descriptor, pDescriptor->SerialNumberOffset);
        result.m_eBusType = pDescriptor->BusType;
        return result;
    }

    std::optional<std::string> QueryNvmeSerial(HANDLE hDisk)
    {
        constexpr std::size_t k_queryHeader = offsetof(STORAGE_PROPERTY_QUERY, AdditionalParameters);
        constexpr std::size_t k_requestSize = sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA);
        constexpr std::size_t k_bufferSize = k_queryHeader + k_requestSize + k_nvmeIdentifySize;
        std::vector<std::uint8_t> vBuffer(k_bufferSize);

        auto *pQuery = reinterpret_cast<STORAGE_PROPERTY_QUERY *>(vBuffer.data());
        pQuery->PropertyId = StorageAdapterProtocolSpecificProperty;
        pQuery->QueryType = PropertyStandardQuery;

        auto *pRequest = reinterpret_cast<STORAGE_PROTOCOL_SPECIFIC_DATA *>(pQuery->AdditionalParameters);
        pRequest->ProtocolType = ProtocolTypeNvme;
        pRequest->DataType = NVMeDataTypeIdentify;
        pRequest->ProtocolDataRequestValue = k_nvmeIdentifyController;
        pRequest->ProtocolDataOffset = sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA);
        pRequest->ProtocolDataLength = k_nvmeIdentifySize;

        DWORD uReturned = 0;
        const BOOL bOk = DeviceIoControl(hDisk,
                                         IOCTL_STORAGE_QUERY_PROPERTY,
                                         vBuffer.data(),
                                         static_cast<DWORD>(vBuffer.size()),
                                         vBuffer.data(),
                                         static_cast<DWORD>(vBuffer.size()),
                                         &uReturned,
                                         nullptr);
        if (bOk == FALSE)
        {
            return std::nullopt;
        }

        const auto *pDescriptor = reinterpret_cast<const STORAGE_PROTOCOL_DATA_DESCRIPTOR *>(vBuffer.data());
        const STORAGE_PROTOCOL_SPECIFIC_DATA &rData = pDescriptor->ProtocolSpecificData;
        const std::size_t nSerialStart = offsetof(STORAGE_PROTOCOL_DATA_DESCRIPTOR, ProtocolSpecificData) +
                                         rData.ProtocolDataOffset +
                                         k_nvmeSerialOffset;
        if (rData.ProtocolDataLength < k_nvmeSerialOffset + k_nvmeSerialLength ||
            nSerialStart + k_nvmeSerialLength > vBuffer.size())
        {
            return std::nullopt;
        }

        const char *szSerial = reinterpret_cast<const char *>(vBuffer.data() + nSerialStart);
        std::string strSerial = Trim({szSerial, k_nvmeSerialLength});
        if (strSerial.empty())
        {
            return std::nullopt;
        }

        return strSerial;
    }

    std::optional<bool> QueryIncursSeekPenalty(HANDLE hDisk)
    {
        DEVICE_SEEK_PENALTY_DESCRIPTOR seekPenalty = {};
        DWORD uReturned = 0;
        if (!QueryProperty(hDisk, StorageDeviceSeekPenaltyProperty, &seekPenalty, sizeof(seekPenalty), uReturned))
        {
            return std::nullopt;
        }

        return seekPenalty.IncursSeekPenalty != FALSE;
    }
}
