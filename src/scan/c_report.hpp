#pragma once
#ifndef CHECKER_SCAN_C_REPORT_HPP
#define CHECKER_SCAN_C_REPORT_HPP

#include <string>
#include <string_view>
#include <vector>

namespace checker::scan
{
    enum class EValueKind
    {
        Text,
        Date,
        Duration,
        CoreCount,
        Status,
        Disk,
    };

    enum class EStatus
    {
        On,
        Off,
        Unsupported,
        Unknown,
        Evaluation,
        NotRunning,
        Encrypting,
        Decrypting,
        Suspended,
        Waiting,
        Expired,
        NoPrompt,
        Running,
        Installed,
        NotDetected,
    };

    struct CEntry
    {
        std::string m_strKey;
        std::string m_strValue;
        EValueKind m_eKind = EValueKind::Text;
        std::string m_strDetail;
    };

    struct CSection
    {
        std::string m_strId;
        std::vector<CEntry> m_vEntries;
    };

    struct CReport
    {
        std::vector<CSection> m_vSections;
        double m_fElapsedMs = 0.0;
    };

    [[nodiscard]] std::string_view KindName(EValueKind eKind);
    [[nodiscard]] std::string_view StatusName(EStatus eStatus);
    [[nodiscard]] EStatus OnOff(bool bEnabled);

    [[nodiscard]] CEntry MakeText(std::string strKey, std::string strValue, std::string strDetail = {});
    [[nodiscard]] CEntry MakeValue(std::string strKey, std::string strValue, EValueKind eKind);
    [[nodiscard]] CEntry MakeStatus(std::string strKey, EStatus eStatus, std::string strDetail = {});
}

#endif
