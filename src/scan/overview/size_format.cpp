#include "scan/overview/size_format.hpp"

#include <cmath>
#include <format>

namespace checker::scan
{
    namespace
    {
        constexpr double k_bytesPerMegabyte = 1024.0 * 1024.0;
        constexpr double k_bytesPerGigabyte = 1024.0 * k_bytesPerMegabyte;
        constexpr double k_bytesPerTerabyte = 1024.0 * k_bytesPerGigabyte;

        constexpr double k_wholeGigabyteThreshold = 2.0;
        constexpr double k_wholeGigabyteTolerance = 0.05;
    }

    std::string FormatMemorySize(std::uint64_t uBytes)
    {
        const double fBytes = static_cast<double>(uBytes);
        if (fBytes < k_bytesPerGigabyte)
        {
            return std::format("{} MB", std::lround(fBytes / k_bytesPerMegabyte));
        }

        // a 12 GB card reports ~11.7 GB
        const double fGigabytes = fBytes / k_bytesPerGigabyte;
        const bool bWhole = fGigabytes >= k_wholeGigabyteThreshold ||
                            std::abs(fGigabytes - std::round(fGigabytes)) < k_wholeGigabyteTolerance;
        if (bWhole)
        {
            return std::format("{} GB", std::lround(fGigabytes));
        }

        return std::format("{:.1f} GB", fGigabytes);
    }

    std::string FormatStorageSize(std::uint64_t uBytes)
    {
        const double fBytes = static_cast<double>(uBytes);
        if (fBytes >= k_bytesPerTerabyte)
        {
            return std::format("{:.1f} TB", fBytes / k_bytesPerTerabyte);
        }

        return std::format("{} GB", std::lround(fBytes / k_bytesPerGigabyte));
    }
}
