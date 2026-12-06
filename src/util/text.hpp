#pragma once
#ifndef CHECKER_UTIL_TEXT_HPP
#define CHECKER_UTIL_TEXT_HPP

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace checker::util
{
    [[nodiscard]] std::string ToUtf8(std::wstring_view text);
    [[nodiscard]] std::wstring ToWide(std::string_view text);
    [[nodiscard]] std::wstring ToLower(std::wstring_view text);
    [[nodiscard]] std::string ToLowerAscii(std::string_view text);
    [[nodiscard]] std::string Trim(std::string_view text);
    [[nodiscard]] std::string CollapseSpaces(std::string_view text);
    [[nodiscard]] std::string JoinWords(std::string_view first, std::string_view second);
    [[nodiscard]] std::optional<int> ParseInt(std::string_view text);
    [[nodiscard]] std::string ToHex(std::span<const std::uint8_t> bytes, std::string_view separator = {});
}

#endif
