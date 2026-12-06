#include "scan/smbios/c_smbios_table.hpp"

#include <Windows.h>

#include <algorithm>
#include <cstring>
#include <type_traits>

#include "util/text.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr DWORD k_rawSmbiosProvider = ('R' << 24) | ('S' << 16) | ('M' << 8) | 'B';

        // RawSMBIOSData header
        constexpr std::size_t k_rawHeaderSize = 8;
        constexpr std::size_t k_rawMajorVersion = 1;
        constexpr std::size_t k_rawMinorVersion = 2;
        constexpr std::size_t k_structureHeaderSize = 4;
        constexpr std::uint8_t k_endOfTable = 127;

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        T ReadUnaligned(std::span<const std::uint8_t> bytes, std::size_t nOffset) noexcept
        {
            if (nOffset + sizeof(T) > bytes.size())
            {
                return T{};
            }

            T value{};
            std::memcpy(&value, bytes.data() + nOffset, sizeof(T));
            return value;
        }
    }

    CSmbiosStructure::CSmbiosStructure(std::span<const std::uint8_t> formatted,
                                       std::vector<std::string_view> vStrings) :
        m_formatted{formatted},
        m_vStrings{std::move(vStrings)}
    {
    }

    std::uint8_t CSmbiosStructure::GetType() const noexcept
    {
        return m_formatted[0];
    }

    std::size_t CSmbiosStructure::GetLength() const noexcept
    {
        return m_formatted.size();
    }

    std::uint8_t CSmbiosStructure::ReadByte(std::size_t nOffset) const noexcept
    {
        return ReadUnaligned<std::uint8_t>(m_formatted, nOffset);
    }

    std::uint16_t CSmbiosStructure::ReadWord(std::size_t nOffset) const noexcept
    {
        return ReadUnaligned<std::uint16_t>(m_formatted, nOffset);
    }

    std::uint32_t CSmbiosStructure::ReadDword(std::size_t nOffset) const noexcept
    {
        return ReadUnaligned<std::uint32_t>(m_formatted, nOffset);
    }

    std::string CSmbiosStructure::ReadString(std::size_t nOffset) const
    {
        const std::uint8_t uIndex = ReadByte(nOffset);
        if (uIndex == 0 || uIndex > m_vStrings.size())
        {
            return {};
        }

        return util::Trim(m_vStrings[uIndex - 1]);
    }

    CSmbiosTable::CSmbiosTable(std::vector<std::uint8_t> vData) :
        m_vData{std::move(vData)}
    {
        const std::span<const std::uint8_t> table = std::span{m_vData}.subspan(k_rawHeaderSize);
        std::size_t nPosition = 0;

        while (nPosition + k_structureHeaderSize <= table.size())
        {
            const std::uint8_t uType = table[nPosition];
            const std::size_t nLength = table[nPosition + 1];
            if (nLength < k_structureHeaderSize || nPosition + nLength > table.size())
            {
                break;
            }

            std::vector<std::string_view> vStrings;
            std::size_t nCursor = nPosition + nLength;

            while (nCursor < table.size() && table[nCursor] != 0)
            {
                const char *szString = reinterpret_cast<const char *>(table.data() + nCursor);
                const std::size_t nStringLength = strnlen(szString, table.size() - nCursor);
                vStrings.emplace_back(szString, nStringLength);
                nCursor += nStringLength + 1;
            }

            // an empty string set is still double null terminated
            nCursor = vStrings.empty() ? nCursor + 2 : nCursor + 1;

            m_vStructures.emplace_back(table.subspan(nPosition, nLength), std::move(vStrings));

            if (uType == k_endOfTable)
            {
                break;
            }

            nPosition = nCursor;
        }
    }

    std::optional<CSmbiosTable> CSmbiosTable::Load()
    {
        const UINT uSize = GetSystemFirmwareTable(k_rawSmbiosProvider, 0, nullptr, 0);
        if (uSize <= k_rawHeaderSize)
        {
            return std::nullopt;
        }

        std::vector<std::uint8_t> vData(uSize);
        if (GetSystemFirmwareTable(k_rawSmbiosProvider, 0, vData.data(), uSize) != uSize)
        {
            return std::nullopt;
        }

        return CSmbiosTable{std::move(vData)};
    }

    std::uint8_t CSmbiosTable::GetMajorVersion() const noexcept
    {
        return m_vData[k_rawMajorVersion];
    }

    std::uint8_t CSmbiosTable::GetMinorVersion() const noexcept
    {
        return m_vData[k_rawMinorVersion];
    }

    const CSmbiosStructure *CSmbiosTable::Find(std::uint8_t uType) const
    {
        const auto it = std::ranges::find_if(m_vStructures, [uType](const CSmbiosStructure &rStructure)
        {
            return rStructure.GetType() == uType;
        });

        return it != m_vStructures.end() ? &*it : nullptr;
    }

    std::vector<const CSmbiosStructure *> CSmbiosTable::FindAll(std::uint8_t uType) const
    {
        std::vector<const CSmbiosStructure *> vMatches;
        for (const CSmbiosStructure &rStructure : m_vStructures)
        {
            if (rStructure.GetType() == uType)
            {
                vMatches.push_back(&rStructure);
            }
        }

        return vMatches;
    }
}
