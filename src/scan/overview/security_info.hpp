#pragma once
#ifndef CHECKER_SCAN_OVERVIEW_SECURITY_INFO_HPP
#define CHECKER_SCAN_OVERVIEW_SECURITY_INFO_HPP

#include "scan/c_report.hpp"
#include "scan/overview/c_software_inventory.hpp"

namespace checker::scan
{
    [[nodiscard]] CSection CollectSecurity(const CSoftwareInventory &rInventory);
}

#endif
