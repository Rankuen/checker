#pragma once
#ifndef CHECKER_SCAN_SERIALS_SERIAL_SECTIONS_HPP
#define CHECKER_SCAN_SERIALS_SERIAL_SECTIONS_HPP

#include "scan/c_report.hpp"
#include "scan/smbios/c_smbios_table.hpp"

namespace checker::scan
{
    inline constexpr const char *k_notAvailable = "—";

    [[nodiscard]] CSection CollectBoardSerials(const CSmbiosTable *pSmbios);
    [[nodiscard]] CSection CollectProcessorSerials(const CSmbiosTable *pSmbios);
    [[nodiscard]] CSection CollectWindowsSerials();
    [[nodiscard]] CSection CollectStorageSerials();
    [[nodiscard]] CSection CollectNetworkSerials();
    [[nodiscard]] CSection CollectDisplaySerials();

    [[nodiscard]] CEntry MakeSerial(std::string strKey, std::string strValue, std::string strDetail = {});
}

#endif
