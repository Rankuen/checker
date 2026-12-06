#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_DETECTION_INFO_HPP
#define CHECKER_SCAN_OVERVIEW_DETECTION_INFO_HPP

#include "scan/c_report.hpp"
#include "scan/overview/c_software_inventory.hpp"

namespace checker::scan
{
    [[nodiscard]] CSection CollectAntiCheats(const CSoftwareInventory &rInventory);
    [[nodiscard]] CSection CollectDebuggers(const CSoftwareInventory &rInventory);
}

#endif
