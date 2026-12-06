#include "scan/overview/hardware_info.hpp"

#include <Windows.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "scan/overview/size_format.hpp"
#include "scan/smbios/smbios_layout.hpp"
#include "util/c_registry_key.hpp"
#include "util/text.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr const wchar_t *k_processorKey = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
        constexpr const wchar_t *k_biosKey = L"HARDWARE\\DESCRIPTION\\System\\BIOS";

        constexpr std::uint64_t k_bytesPerKilobyte = 1024;
        constexpr std::uint64_t k_bytesPerMegabyte = 1024 * k_bytesPerKilobyte;

        struct CVendorAlias
        {
            std::string_view m_prefix;
            std::string_view m_name;
        };

        constexpr std::array k_vendorAliases = {
            CVendorAlias{"micro-star", "MSI"},
            CVendorAlias{"asustek", "ASUS"},
            CVendorAlias{"gigabyte", "Gigabyte"},
            CVendorAlias{"asrock", "ASRock"},
            CVendorAlias{"american megatrends", "American Megatrends"},
            CVendorAlias{"insyde", "Insyde"},
            CVendorAlias{"phoenix", "Phoenix"},
            CVendorAlias{"dell", "Dell"},
            CVendorAlias{"lenovo", "Lenovo"},
            CVendorAlias{"hewlett-packard", "HP"},
        };

        constexpr std::array<std::string_view, 18> k_placeholderStrings = {
            "default string",
            "to be filled by o.e.m.",
            "to be filled by oem",
            "system product name",
            "system manufacturer",
            "system version",
            "base board product name",
            "base board manufacturer",
            "not applicable",
            "not specified",
            "not available",
            "n/a",
            "none",
            "oem",
            "o.e.m.",
            "unknown",
            "invalid",
            "0",
        };

        struct CMemoryTypeName
        {
            std::uint8_t m_uType;
            std::string_view m_name;
        };

        // DSP0134 7.18.2, memory device type
        constexpr std::array k_memoryTypes = {
            CMemoryTypeName{0x12, "DDR"},
            CMemoryTypeName{0x13, "DDR2"},
            CMemoryTypeName{0x18, "DDR3"},
            CMemoryTypeName{0x1A, "DDR4"},
            CMemoryTypeName{0x1B, "LPDDR"},
            CMemoryTypeName{0x1C, "LPDDR2"},
            CMemoryTypeName{0x1D, "LPDDR3"},
            CMemoryTypeName{0x1E, "LPDDR4"},
            CMemoryTypeName{0x22, "DDR5"},
            CMemoryTypeName{0x23, "LPDDR5"},
        };

        std::string ShortVendor(std::string_view vendor)
        {
            const std::string strLower = util::ToLowerAscii(vendor);
            for (const CVendorAlias &rAlias : k_vendorAliases)
            {
                if (strLower.starts_with(rAlias.m_prefix))
                {
                    return std::string{rAlias.m_name};
                }
            }

            return std::string{vendor};
        }

        std::string WithoutPlaceholder(std::string strValue)
        {
            const std::string strLower = util::ToLowerAscii(strValue);
            const bool bPlaceholder = std::ranges::find(k_placeholderStrings, strLower) != k_placeholderStrings.end() ||
                                      strLower.starts_with("type1 -") ||
                                      strLower.starts_with("type2 -");
            return bPlaceholder ? std::string{} : strValue;
        }

        void EraseAll(std::string &rText, std::string_view needle)
        {
            const std::string strLowerNeedle = util::ToLowerAscii(needle);
            for (std::size_t nFound = util::ToLowerAscii(rText).find(strLowerNeedle);
                 nFound != std::string::npos;
                 nFound = util::ToLowerAscii(rText).find(strLowerNeedle))
            {
                rText.erase(nFound, needle.size());
            }
        }

        std::string CleanProcessorName(std::string_view raw)
        {
            std::string strName{raw};
            EraseAll(strName, "(R)");
            EraseAll(strName, "(TM)");

            if (const std::size_t nClock = strName.find('@'); nClock != std::string::npos)
            {
                strName.erase(nClock);
            }

            strName = util::CollapseSpaces(strName);

            constexpr std::string_view k_coreSuffix = "-Core Processor";
            if (strName.ends_with(k_coreSuffix))
            {
                const std::size_t nWord = strName.rfind(' ', strName.size() - k_coreSuffix.size());
                strName.erase(nWord == std::string::npos ? 0 : nWord);
            }

            constexpr std::string_view k_cpuWord = " CPU";
            if (strName.ends_with(k_cpuWord))
            {
                strName.erase(strName.size() - k_cpuWord.size());
            }
            else if (const std::size_t nWord = strName.find(" CPU "); nWord != std::string::npos)
            {
                strName.erase(nWord, k_cpuWord.size());
            }

            return util::CollapseSpaces(strName);
        }

        void AddProcessor(std::vector<CEntry> &rEntries)
        {
            const std::optional<std::wstring> name = util::ReadRegistryString(HKEY_LOCAL_MACHINE,
                                                                              k_processorKey,
                                                                              L"ProcessorNameString");
            if (name)
            {
                rEntries.push_back(MakeText("cpu", CleanProcessorName(util::ToUtf8(*name))));
            }

            DWORD uBytes = 0;
            GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &uBytes);
            std::vector<std::byte> vBuffer(uBytes);

            auto *pFirst = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(vBuffer.data());
            if (uBytes == 0 || GetLogicalProcessorInformationEx(RelationProcessorCore, pFirst, &uBytes) == FALSE)
            {
                return;
            }

            int nCores = 0;
            for (DWORD uOffset = 0; uOffset < uBytes;)
            {
                const std::byte *pRecord = vBuffer.data() + uOffset;
                const auto *pInfo = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(pRecord);
                ++nCores;
                uOffset += pInfo->Size;
            }

            const DWORD uThreads = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            rEntries.push_back(MakeValue("cores", std::format("{}/{}", nCores, uThreads), EValueKind::CoreCount));
        }

        std::string_view MemoryTypeName(std::uint8_t uType)
        {
            const auto itMatch = std::ranges::find(k_memoryTypes, uType, &CMemoryTypeName::m_uType);
            return itMatch != k_memoryTypes.end() ? itMatch->m_name : std::string_view{};
        }

        std::uint64_t ReadModuleBytes(const CSmbiosStructure &rModule)
        {
            namespace layout = smbios::memory;

            const std::uint16_t uSize = rModule.ReadWord(layout::k_size);
            if (uSize == 0 || uSize == layout::k_valueUnknown)
            {
                return 0;
            }

            if (uSize == layout::k_sizeExtended)
            {
                const std::uint64_t uMegabytes = rModule.ReadDword(layout::k_extendedSize) & layout::k_extendedSizeMask;
                return uMegabytes * k_bytesPerMegabyte;
            }

            if ((uSize & layout::k_sizeInKilobytes) != 0)
            {
                return static_cast<std::uint64_t>(uSize & ~layout::k_sizeInKilobytes) * k_bytesPerKilobyte;
            }

            return static_cast<std::uint64_t>(uSize) * k_bytesPerMegabyte;
        }

        std::uint32_t ReadSpeedField(const CSmbiosStructure &rModule, std::size_t nWordOffset, std::size_t nDwordOffset)
        {
            if (rModule.GetLength() < nWordOffset + sizeof(std::uint16_t))
            {
                return 0;
            }

            const std::uint16_t uSpeed = rModule.ReadWord(nWordOffset);
            // SMBIOS 3.3: FFFFh moves the value to the 32-bit extended field
            if (uSpeed == smbios::memory::k_valueUnknown)
            {
                const bool bHasExtended = rModule.GetLength() >= nDwordOffset + sizeof(std::uint32_t);
                return bHasExtended ? rModule.ReadDword(nDwordOffset) : 0;
            }

            return uSpeed;
        }

        std::uint32_t ReadModuleSpeed(const CSmbiosStructure &rModule)
        {
            namespace layout = smbios::memory;

            const std::uint32_t uConfigured = ReadSpeedField(rModule,
                                                             layout::k_configuredSpeed,
                                                             layout::k_extendedConfiguredSpeed);
            if (uConfigured != 0)
            {
                return uConfigured;
            }

            return ReadSpeedField(rModule, layout::k_speed, layout::k_extendedSpeed);
        }

        void AddMemory(std::vector<CEntry> &rEntries, const CSmbiosTable *pSmbios)
        {
            std::vector<const CSmbiosStructure *> vModules;
            if (pSmbios != nullptr)
            {
                for (const CSmbiosStructure *pModule : pSmbios->FindAll(smbios::k_memoryDevice))
                {
                    if (ReadModuleBytes(*pModule) != 0)
                    {
                        vModules.push_back(pModule);
                    }
                }
            }

            std::uint64_t uBytes = 0;
            ULONGLONG uInstalledKilobytes = 0;
            if (GetPhysicallyInstalledSystemMemory(&uInstalledKilobytes) != FALSE)
            {
                uBytes = uInstalledKilobytes * k_bytesPerKilobyte;
            }
            else if (!vModules.empty())
            {
                for (const CSmbiosStructure *pModule : vModules)
                {
                    uBytes += ReadModuleBytes(*pModule);
                }
            }
            else
            {
                // misses hardware reserved memory
                MEMORYSTATUSEX status = {};
                status.dwLength = sizeof(status);
                GlobalMemoryStatusEx(&status);
                uBytes = status.ullTotalPhys;
            }

            std::string strValue = FormatMemorySize(uBytes);

            if (!vModules.empty())
            {
                const CSmbiosStructure &rFirst = *vModules.front();

                const std::string_view type = MemoryTypeName(rFirst.ReadByte(smbios::memory::k_type));
                if (!type.empty())
                {
                    strValue += std::format(" · {}", type);
                }

                if (const std::uint32_t uSpeed = ReadModuleSpeed(rFirst); uSpeed != 0)
                {
                    strValue += std::format(" · {} MT/s", uSpeed);
                }
            }

            rEntries.push_back(MakeText("memory", strValue));
        }

        std::string ReadBoardFromRegistry()
        {
            const auto readValue = [](const wchar_t *szName)
            {
                return WithoutPlaceholder(util::ToUtf8(
                    util::ReadRegistryString(HKEY_LOCAL_MACHINE, k_biosKey, szName).value_or(L"")));
            };

            return util::JoinWords(ShortVendor(readValue(L"BaseBoardManufacturer")), readValue(L"BaseBoardProduct"));
        }

        std::optional<std::string> ParseSmbiosDate(std::string_view text)
        {
            // mm/dd/yyyy, mm/dd/yy before SMBIOS 2.3
            constexpr std::size_t k_longLength = 10;
            constexpr std::size_t k_shortLength = 8;
            constexpr int k_twoDigitPivot = 80;
            constexpr int k_twentiethCentury = 1900;
            constexpr int k_twentyFirstCentury = 2000;

            if ((text.size() != k_longLength && text.size() != k_shortLength) || text[2] != '/' || text[5] != '/')
            {
                return std::nullopt;
            }

            const std::optional<int> month = util::ParseInt(text.substr(0, 2));
            const std::optional<int> day = util::ParseInt(text.substr(3, 2));
            std::optional<int> year = util::ParseInt(text.substr(6));
            if (!month || !day || !year)
            {
                return std::nullopt;
            }

            if (text.size() == k_shortLength)
            {
                *year += *year < k_twoDigitPivot ? k_twentyFirstCentury : k_twentiethCentury;
            }

            const std::chrono::year_month_day date{std::chrono::year{*year},
                                                   std::chrono::month{static_cast<unsigned>(*month)},
                                                   std::chrono::day{static_cast<unsigned>(*day)}};
            const std::chrono::sys_days today = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now());
            if (!date.ok() || std::chrono::sys_days{date} > today)
            {
                return std::nullopt;
            }

            return std::format("{:%F}", std::chrono::sys_days{date});
        }

        void AddFirmware(std::vector<CEntry> &rEntries, const CSmbiosTable *pSmbios)
        {
            const auto readField = [](const CSmbiosStructure *pStructure, std::size_t nOffset)
            {
                return pStructure != nullptr ? WithoutPlaceholder(pStructure->ReadString(nOffset)) : std::string{};
            };

            const CSmbiosStructure *pBoard = pSmbios != nullptr ? pSmbios->Find(smbios::k_baseboardInformation) :
                                                                  nullptr;
            const CSmbiosStructure *pBios = pSmbios != nullptr ? pSmbios->Find(smbios::k_biosInformation) : nullptr;

            std::string strBoard = util::JoinWords(ShortVendor(readField(pBoard, smbios::board::k_manufacturer)),
                                                   readField(pBoard, smbios::board::k_product));

            if (strBoard.empty())
            {
                strBoard = ReadBoardFromRegistry();
            }

            if (!strBoard.empty())
            {
                rEntries.push_back(MakeText("motherboard", std::move(strBoard)));
            }

            if (pBios != nullptr)
            {
                const std::string strBios = util::JoinWords(ShortVendor(readField(pBios, smbios::bios::k_vendor)),
                                                            readField(pBios, smbios::bios::k_version));
                if (!strBios.empty())
                {
                    rEntries.push_back(MakeText("bios", strBios));
                }

                const std::optional<std::string> date = ParseSmbiosDate(pBios->ReadString(smbios::bios::k_releaseDate));
                if (date)
                {
                    rEntries.push_back(MakeValue("biosDate", *date, EValueKind::Date));
                }
            }

            FIRMWARE_TYPE eFirmware = FirmwareTypeUnknown;
            if (GetFirmwareType(&eFirmware) == FALSE)
            {
                return;
            }

            if (eFirmware == FirmwareTypeUefi)
            {
                rEntries.push_back(MakeText("firmware", "UEFI"));
            }
            else if (eFirmware == FirmwareTypeBios)
            {
                rEntries.push_back(MakeText("firmware", "Legacy BIOS"));
            }
        }
    }

    void CollectHardware(std::vector<CEntry> &rEntries, const CSmbiosTable *pSmbios)
    {
        AddProcessor(rEntries);
        AddMemory(rEntries, pSmbios);
        AddFirmware(rEntries, pSmbios);
    }
}
