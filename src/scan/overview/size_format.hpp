#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_SIZE_FORMAT_HPP
#define CHECKER_SCAN_OVERVIEW_SIZE_FORMAT_HPP

#include <cstdint>
#include <string>

namespace checker::scan
{
    [[nodiscard]] std::string FormatMemorySize(std::uint64_t uBytes);
    [[nodiscard]] std::string FormatStorageSize(std::uint64_t uBytes);
}

#endif
