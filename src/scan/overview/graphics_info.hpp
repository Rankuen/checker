#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_GRAPHICS_INFO_HPP
#define CHECKER_SCAN_OVERVIEW_GRAPHICS_INFO_HPP

#include <vector>

#include "scan/c_report.hpp"

namespace checker::scan
{
    void CollectGraphics(std::vector<CEntry> &rEntries);
}

#endif
