#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_OS_INFO_HPP
#define CHECKER_SCAN_OVERVIEW_OS_INFO_HPP

#include <vector>

#include "scan/c_report.hpp"

namespace checker::scan
{
    void CollectOperatingSystem(std::vector<CEntry> &rEntries);
}

#endif
