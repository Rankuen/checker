#pragma once
#ifndef CHECKER_SCAN_SMBIOS_C_SMBIOS_TABLE_HPP
#define CHECKER_SCAN_SMBIOS_C_SMBIOS_TABLE_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace checker::scan
{
    class CSmbiosStructure
    {
    public:
        CSmbiosStructure(std::span<const std::uint8_t> formatted, std::vector<std::string_view> vStrings);

        [[nodiscard]] std::uint8_t GetType() const noexcept;
        [[nodiscard]] std::size_t GetLength() const noexcept;
        [[nodiscard]] std::uint8_t ReadByte(std::size_t nOffset) const noexcept;
        [[nodiscard]] std::uint16_t ReadWord(std::size_t nOffset) const noexcept;
        [[nodiscard]] std::uint32_t ReadDword(std::size_t nOffset) const noexcept;
        [[nodiscard]] std::string ReadString(std::size_t nOffset) const;

    private:
        std::span<const std::uint8_t> m_formatted;
        std::vector<std::string_view> m_vStrings;
    };

    class CSmbiosTable
    {
    public:
        CSmbiosTable(const CSmbiosTable &) = delete;
        CSmbiosTable &operator=(const CSmbiosTable &) = delete;
        CSmbiosTable(CSmbiosTable &&) noexcept = default;
        CSmbiosTable &operator=(CSmbiosTable &&) noexcept = default;
        ~CSmbiosTable() = default;

        [[nodiscard]] static std::optional<CSmbiosTable> Load();

        [[nodiscard]] std::uint8_t GetMajorVersion() const noexcept;
        [[nodiscard]] std::uint8_t GetMinorVersion() const noexcept;

        [[nodiscard]] const CSmbiosStructure *Find(std::uint8_t uType) const;
        [[nodiscard]] std::vector<const CSmbiosStructure *> FindAll(std::uint8_t uType) const;

    private:
        explicit CSmbiosTable(std::vector<std::uint8_t> vData);

        std::vector<std::uint8_t> m_vData;
        std::vector<CSmbiosStructure> m_vStructures;
    };
}

#endif
