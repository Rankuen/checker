#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_STORAGE_INFO_HPP
#define CHECKER_SCAN_OVERVIEW_STORAGE_INFO_HPP

#include <vector>

#include "scan/c_report.hpp"

namespace checker::scan
{
    void CollectSystemDisk(std::vector<CEntry> &rEntries);
}

#endif
