#include "util/text.hpp"

#include <Windows.h>

#include <algorithm>
#include <charconv>
#include <format>

namespace checker::util
{
    std::string ToUtf8(std::wstring_view text)
    {
        if (text.empty())
        {
            return {};
        }

        const int nSource = static_cast<int>(text.size());
        const int nLength = WideCharToMultiByte(CP_UTF8, 0, text.data(), nSource, nullptr, 0, nullptr, nullptr);

        std::string strResult(static_cast<std::size_t>(nLength), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.data(), nSource, strResult.data(), nLength, nullptr, nullptr);
        return strResult;
    }

    std::wstring ToWide(std::string_view text)
    {
        if (text.empty())
        {
            return {};
        }

        const int nSource = static_cast<int>(text.size());
        const int nLength = MultiByteToWideChar(CP_UTF8, 0, text.data(), nSource, nullptr, 0);

        std::wstring wstrResult(static_cast<std::size_t>(nLength), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), nSource, wstrResult.data(), nLength);
        return wstrResult;
    }

    std::wstring ToLower(std::wstring_view text)
    {
        if (text.empty())
        {
            return {};
        }

        // towlower only folds ASCII in the C locale
        const int nSource = static_cast<int>(text.size());
        std::wstring wstrResult(text.size(), L'\0');
        LCMapStringEx(LOCALE_NAME_INVARIANT,
                      LCMAP_LOWERCASE,
                      text.data(),
                      nSource,
                      wstrResult.data(),
                      nSource,
                      nullptr,
                      nullptr,
                      0);
        return wstrResult;
    }

    std::string ToLowerAscii(std::string_view text)
    {
        std::string strResult{text};
        std::ranges::transform(strResult, strResult.begin(), [](char cChar)
        {
            return cChar >= 'A' && cChar <= 'Z' ? static_cast<char>(cChar - 'A' + 'a') : cChar;
        });
        return strResult;
    }

    std::string Trim(std::string_view text)
    {
        constexpr std::string_view k_blank{" \t\r\n\0", 5};

        const std::size_t nFirst = text.find_first_not_of(k_blank);
        if (nFirst == std::string_view::npos)
        {
            return {};
        }

        const std::size_t nLast = text.find_last_not_of(k_blank);
        return std::string{text.substr(nFirst, nLast - nFirst + 1)};
    }

    std::string CollapseSpaces(std::string_view text)
    {
        std::string strResult;
        for (const char cChar : Trim(text))
        {
            if (cChar == ' ' && !strResult.empty() && strResult.back() == ' ')
            {
                continue;
            }

            strResult += cChar;
        }

        return strResult;
    }

    std::string JoinWords(std::string_view first, std::string_view second)
    {
        return CollapseSpaces(std::format("{} {}", first, second));
    }

    std::optional<int> ParseInt(std::string_view text)
    {
        int nValue = 0;
        const char *pEnd = text.data() + text.size();
        const auto [pStop, eError] = std::from_chars(text.data(), pEnd, nValue);
        if (eError != std::errc{} || pStop != pEnd)
        {
            return std::nullopt;
        }

        return nValue;
    }

    std::string ToHex(std::span<const std::uint8_t> bytes, std::string_view separator)
    {
        std::string strResult;
        for (std::size_t nIndex = 0; nIndex < bytes.size(); ++nIndex)
        {
            if (nIndex > 0)
            {
                strResult += separator;
            }

            strResult += std::format("{:02X}", bytes[nIndex]);
        }

        return strResult;
    }
}
