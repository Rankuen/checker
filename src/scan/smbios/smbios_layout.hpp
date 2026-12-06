#pragma once
#ifndef CHECKER_SCAN_SMBIOS_SMBIOS_LAYOUT_HPP
#define CHECKER_SCAN_SMBIOS_SMBIOS_LAYOUT_HPP

#include <cstddef>
#include <cstdint>

// DSP0134
namespace checker::scan::smbios
{
    inline constexpr std::uint8_t k_biosInformation = 0;
    inline constexpr std::uint8_t k_systemInformation = 1;
    inline constexpr std::uint8_t k_baseboardInformation = 2;
    inline constexpr std::uint8_t k_chassisInformation = 3;
    inline constexpr std::uint8_t k_processorInformation = 4;
    inline constexpr std::uint8_t k_memoryDevice = 17;

    namespace bios
    {
        inline constexpr std::size_t k_vendor = 0x04;
        inline constexpr std::size_t k_version = 0x05;
        inline constexpr std::size_t k_releaseDate = 0x08;
    }

    namespace system
    {
        inline constexpr std::size_t k_manufacturer = 0x04;
        inline constexpr std::size_t k_product = 0x05;
        inline constexpr std::size_t k_serial = 0x07;
        inline constexpr std::size_t k_uuid = 0x08;
        inline constexpr std::size_t k_uuidLength = 16;
        inline constexpr std::size_t k_sku = 0x19;
    }

    namespace board
    {
        inline constexpr std::size_t k_manufacturer = 0x04;
        inline constexpr std::size_t k_product = 0x05;
        inline constexpr std::size_t k_serial = 0x07;
        inline constexpr std::size_t k_assetTag = 0x08;
    }

    namespace chassis
    {
        inline constexpr std::size_t k_serial = 0x07;
        inline constexpr std::size_t k_assetTag = 0x08;
    }

    namespace processor
    {
        inline constexpr std::size_t k_id = 0x08;
        inline constexpr std::size_t k_serial = 0x20;
    }

    namespace memory
    {
        inline constexpr std::size_t k_size = 0x0C;
        inline constexpr std::size_t k_locator = 0x10;
        inline constexpr std::size_t k_bankLocator = 0x11;
        inline constexpr std::size_t k_type = 0x12;
        inline constexpr std::size_t k_speed = 0x15;
        inline constexpr std::size_t k_manufacturer = 0x17;
        inline constexpr std::size_t k_serial = 0x18;
        inline constexpr std::size_t k_partNumber = 0x1A;
        inline constexpr std::size_t k_extendedSize = 0x1C;
        inline constexpr std::size_t k_configuredSpeed = 0x20;
        inline constexpr std::size_t k_extendedSpeed = 0x54;
        inline constexpr std::size_t k_extendedConfiguredSpeed = 0x58;

        inline constexpr std::uint16_t k_valueUnknown = 0xFFFF;
        inline constexpr std::uint16_t k_sizeExtended = 0x7FFF;
        inline constexpr std::uint16_t k_sizeInKilobytes = 0x8000;
        inline constexpr std::uint32_t k_extendedSizeMask = 0x7FFFFFFF;
    }
}

#endif
