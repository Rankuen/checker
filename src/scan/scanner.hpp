#pragma once
#ifndef CHECKER_SCAN_SCANNER_HPP
#define CHECKER_SCAN_SCANNER_HPP

#include <string>

#include "scan/c_report.hpp"

namespace checker::scan
{
    [[nodiscard]] CReport RunScan();
    [[nodiscard]] std::string SerializeReport(const CReport &rReport);
}

#endif
