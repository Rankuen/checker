#include "scan/serials/serial_sections.hpp"

#include <Windows.h>
#include <bcrypt.h>
#include <ncrypt.h>
#include <wincrypt.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "scan/smbios/smbios_layout.hpp"
#include "util/c_registry_key.hpp"
#include "util/c_unique_resource.hpp"
#include "util/text.hpp"
#include "util/windows_info.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr std::uint8_t k_uuidLittleEndianMajor = 2;
        constexpr std::uint8_t k_uuidLittleEndianMinor = 6;
        constexpr ULONG k_sha256Length = 32;

        std::string FormatSmbiosUuid(const CSmbiosStructure &rSystem, bool bLittleEndianFields)
        {
            namespace layout = smbios::system;

            std::array<std::uint8_t, layout::k_uuidLength> aBytes = {};
            for (std::size_t nIndex = 0; nIndex < aBytes.size(); ++nIndex)
            {
                aBytes[nIndex] = rSystem.ReadByte(layout::k_uuid + nIndex);
            }

            const bool bUnset = std::ranges::all_of(aBytes, [](std::uint8_t uByte)
            {
                return uByte == 0x00;
            }) || std::ranges::all_of(aBytes, [](std::uint8_t uByte)
            {
                return uByte == 0xFF;
            });
            if (bUnset)
            {
                return {};
            }

            // SMBIOS 2.6+: first three fields are little-endian
            constexpr std::array<std::size_t, 5> k_fieldLengths = {4, 2, 2, 2, 6};
            constexpr std::size_t k_littleEndianFields = 3;

            std::string strUuid;
            std::size_t nOffset = 0;
            for (std::size_t nField = 0; nField < k_fieldLengths.size(); ++nField)
            {
                const std::span<std::uint8_t> field = std::span{aBytes}.subspan(nOffset, k_fieldLengths[nField]);
                if (bLittleEndianFields && nField < k_littleEndianFields)
                {
                    std::ranges::reverse(field);
                }

                strUuid += nField == 0 ? util::ToHex(field) : "-" + util::ToHex(field);
                nOffset += field.size();
            }

            return strUuid;
        }

        std::optional<std::vector<std::uint8_t>> ReadEndorsementKeyBlob()
        {
            NCRYPT_PROV_HANDLE hRawProvider = 0;
            if (FAILED(NCryptOpenStorageProvider(&hRawProvider, MS_PLATFORM_CRYPTO_PROVIDER, 0)))
            {
                return std::nullopt;
            }

            const util::CUniqueNcryptHandle hProvider{hRawProvider};

            DWORD uSize = 0;
            const SECURITY_STATUS nSized = NCryptGetProperty(hProvider.Get(),
                                                             NCRYPT_PCP_EKPUB_PROPERTY,
                                                             nullptr,
                                                             0,
                                                             &uSize,
                                                             0);
            if (FAILED(nSized) || uSize == 0)
            {
                return std::nullopt;
            }

            std::vector<std::uint8_t> vBlob(uSize);
            const SECURITY_STATUS nStatus = NCryptGetProperty(hProvider.Get(),
                                                              NCRYPT_PCP_EKPUB_PROPERTY,
                                                              vBlob.data(),
                                                              uSize,
                                                              &uSize,
                                                              0);
            if (FAILED(nStatus))
            {
                return std::nullopt;
            }

            vBlob.resize(uSize);
            return vBlob;
        }

        // hash the DER SubjectPublicKeyInfo, not the CNG blob
        std::optional<std::vector<std::uint8_t>> EncodeEndorsementKey(std::vector<std::uint8_t> &rBlob)
        {
            BCRYPT_KEY_HANDLE hKey = nullptr;
            if (!BCRYPT_SUCCESS(BCryptImportKeyPair(BCRYPT_RSA_ALG_HANDLE,
                                                    nullptr,
                                                    BCRYPT_RSAPUBLIC_BLOB,
                                                    &hKey,
                                                    rBlob.data(),
                                                    static_cast<ULONG>(rBlob.size()),
                                                    0)))
            {
                return std::nullopt;
            }

            DWORD uInfoSize = 0;
            std::vector<std::uint8_t> vInfo;
            const BOOL bSized = CryptExportPublicKeyInfoFromBCryptKeyHandle(hKey,
                                                                           X509_ASN_ENCODING,
                                                                           const_cast<LPSTR>(szOID_RSA_RSA),
                                                                           0,
                                                                           nullptr,
                                                                           nullptr,
                                                                           &uInfoSize);
            if (bSized != FALSE)
            {
                vInfo.resize(uInfoSize);
                if (CryptExportPublicKeyInfoFromBCryptKeyHandle(hKey,
                                                                X509_ASN_ENCODING,
                                                                const_cast<LPSTR>(szOID_RSA_RSA),
                                                                0,
                                                                nullptr,
                                                                reinterpret_cast<CERT_PUBLIC_KEY_INFO *>(vInfo.data()),
                                                                &uInfoSize) == FALSE)
                {
                    vInfo.clear();
                }
            }

            BCryptDestroyKey(hKey);
            if (vInfo.empty())
            {
                return std::nullopt;
            }

            DWORD uDerSize = 0;
            if (CryptEncodeObjectEx(X509_ASN_ENCODING,
                                    X509_PUBLIC_KEY_INFO,
                                    vInfo.data(),
                                    0,
                                    nullptr,
                                    nullptr,
                                    &uDerSize) == FALSE)
            {
                return std::nullopt;
            }

            std::vector<std::uint8_t> vDer(uDerSize);
            if (CryptEncodeObjectEx(X509_ASN_ENCODING,
                                    X509_PUBLIC_KEY_INFO,
                                    vInfo.data(),
                                    0,
                                    nullptr,
                                    vDer.data(),
                                    &uDerSize) == FALSE)
            {
                return std::nullopt;
            }

            vDer.resize(uDerSize);
            return vDer;
        }

        std::string ReadEndorsementKeyHash()
        {
            std::optional<std::vector<std::uint8_t>> blob = ReadEndorsementKeyBlob();
            if (!blob)
            {
                return {};
            }

            const std::optional<std::vector<std::uint8_t>> der = EncodeEndorsementKey(*blob);
            if (!der)
            {
                return {};
            }

            std::array<std::uint8_t, k_sha256Length> aHash = {};
            const NTSTATUS nStatus = BCryptHash(BCRYPT_SHA256_ALG_HANDLE,
                                                nullptr,
                                                0,
                                                const_cast<PUCHAR>(der->data()),
                                                static_cast<ULONG>(der->size()),
                                                aHash.data(),
                                                k_sha256Length);
            if (!BCRYPT_SUCCESS(nStatus))
            {
                return {};
            }

            return util::ToHex(aHash);
        }
    }

    CEntry MakeSerial(std::string strKey, std::string strValue, std::string strDetail)
    {
        if (strValue.empty())
        {
            strValue = k_notAvailable;
        }

        return MakeText(std::move(strKey), std::move(strValue), std::move(strDetail));
    }

    CSection CollectBoardSerials(const CSmbiosTable *pSmbios)
    {
        CSection section{"serialBoard", {}};
        if (pSmbios == nullptr)
        {
            return section;
        }

        if (const CSmbiosStructure *pSystem = pSmbios->Find(smbios::k_systemInformation))
        {
            namespace layout = smbios::system;

            const bool bLittleEndian = pSmbios->GetMajorVersion() > k_uuidLittleEndianMajor ||
                                       (pSmbios->GetMajorVersion() == k_uuidLittleEndianMajor &&
                                        pSmbios->GetMinorVersion() >= k_uuidLittleEndianMinor);

            section.m_vEntries.push_back(MakeSerial("systemManufacturer", pSystem->ReadString(layout::k_manufacturer)));
            section.m_vEntries.push_back(MakeSerial("systemProduct", pSystem->ReadString(layout::k_product)));
            section.m_vEntries.push_back(MakeSerial("systemSerial", pSystem->ReadString(layout::k_serial)));
            section.m_vEntries.push_back(MakeSerial("systemUuid", FormatSmbiosUuid(*pSystem, bLittleEndian)));
            section.m_vEntries.push_back(MakeSerial("systemSku", pSystem->ReadString(layout::k_sku)));
        }

        if (const CSmbiosStructure *pBoard = pSmbios->Find(smbios::k_baseboardInformation))
        {
            section.m_vEntries.push_back(MakeSerial("boardSerial", pBoard->ReadString(smbios::board::k_serial)));
            section.m_vEntries.push_back(MakeSerial("boardAssetTag", pBoard->ReadString(smbios::board::k_assetTag)));
        }

        if (const CSmbiosStructure *pChassis = pSmbios->Find(smbios::k_chassisInformation))
        {
            section.m_vEntries.push_back(MakeSerial("chassisSerial", pChassis->ReadString(smbios::chassis::k_serial)));
            section.m_vEntries.push_back(MakeSerial("chassisAssetTag",
                                                    pChassis->ReadString(smbios::chassis::k_assetTag)));
        }

        return section;
    }

    CSection CollectProcessorSerials(const CSmbiosTable *pSmbios)
    {
        CSection section{"serialCpu", {}};
        if (pSmbios == nullptr)
        {
            return section;
        }

        if (const CSmbiosStructure *pProcessor = pSmbios->Find(smbios::k_processorInformation))
        {
            // same order as WMI ProcessorId
            const std::uint32_t uSignature = pProcessor->ReadDword(smbios::processor::k_id);
            const std::uint32_t uFeatures = pProcessor->ReadDword(smbios::processor::k_id + sizeof(std::uint32_t));
            section.m_vEntries.push_back(MakeSerial("processorId", std::format("{:08X}{:08X}", uFeatures, uSignature)));
            section.m_vEntries.push_back(MakeSerial("processorSerial",
                                                    pProcessor->ReadString(smbios::processor::k_serial)));
        }

        for (const CSmbiosStructure *pModule : pSmbios->FindAll(smbios::k_memoryDevice))
        {
            namespace layout = smbios::memory;

            const std::uint16_t uSize = pModule->ReadWord(layout::k_size);
            if (uSize == 0 || uSize == layout::k_valueUnknown)
            {
                continue;
            }

            const std::string strSlot = pModule->ReadString(layout::k_locator);
            const std::string strBank = pModule->ReadString(layout::k_bankLocator);
            std::string strLocator = strBank.empty() ? strSlot :
                                     strSlot.empty() ? strBank :
                                     std::format("{} / {}", strBank, strSlot);
            if (strLocator.empty())
            {
                strLocator = "DIMM";
            }

            const std::string strModule = util::JoinWords(pModule->ReadString(layout::k_manufacturer),
                                                          pModule->ReadString(layout::k_partNumber));
            section.m_vEntries.push_back(MakeSerial(strLocator, pModule->ReadString(layout::k_serial), strModule));
        }

        return section;
    }

    CSection CollectWindowsSerials()
    {
        const auto readString = [](const wchar_t *szPath, const wchar_t *szName)
        {
            return util::ToUtf8(util::ReadRegistryString(HKEY_LOCAL_MACHINE, szPath, szName).value_or(L""));
        };

        CSection section{"serialWindows", {}};
        section.m_vEntries.push_back(MakeSerial("computerName", util::ToUtf8(util::ReadComputerName())));
        section.m_vEntries.push_back(MakeSerial("machineGuid",
                                                readString(L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid")));
        section.m_vEntries.push_back(MakeSerial("productId", readString(util::k_currentVersionKey, L"ProductId")));
        section.m_vEntries.push_back(MakeSerial("hwProfileGuid",
                                                readString(L"SYSTEM\\CurrentControlSet\\Control\\IDConfigDB"
                                                           L"\\Hardware Profiles\\0001",
                                                           L"HwProfileGuid")));
        section.m_vEntries.push_back(MakeSerial("sqmMachineId",
                                                readString(L"SOFTWARE\\Microsoft\\SQMClient", L"MachineId")));
        section.m_vEntries.push_back(MakeSerial("tpmEk", ReadEndorsementKeyHash()));
        return section;
    }
}
