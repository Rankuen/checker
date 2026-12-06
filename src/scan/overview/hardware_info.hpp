#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_HARDWARE_INFO_HPP
#define CHECKER_SCAN_OVERVIEW_HARDWARE_INFO_HPP

#include <vector>

#include "scan/c_report.hpp"
#include "scan/smbios/c_smbios_table.hpp"

namespace checker::scan
{
    void CollectHardware(std::vector<CEntry> &rEntries, const CSmbiosTable *pSmbios);
}

#endif
