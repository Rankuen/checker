#include "scan/c_report.hpp"

#include <utility>

namespace checker::scan
{
    std::string_view KindName(EValueKind eKind)
    {
        switch (eKind)
        {
        case EValueKind::Text:
            return "text";
        case EValueKind::Date:
            return "date";
        case EValueKind::Duration:
            return "duration";
        case EValueKind::CoreCount:
            return "cores";
        case EValueKind::Status:
            return "status";
        case EValueKind::Disk:
            return "disk";
        default:
            std::unreachable();
        }
    }

    std::string_view StatusName(EStatus eStatus)
    {
        switch (eStatus)
        {
        case EStatus::On:
            return "on";
        case EStatus::Off:
            return "off";
        case EStatus::Unsupported:
            return "unsupported";
        case EStatus::Unknown:
            return "unknown";
        case EStatus::Evaluation:
            return "evaluation";
        case EStatus::NotRunning:
            return "notRunning";
        case EStatus::Encrypting:
            return "encrypting";
        case EStatus::Decrypting:
            return "decrypting";
        case EStatus::Suspended:
            return "suspended";
        case EStatus::Waiting:
            return "waiting";
        case EStatus::Expired:
            return "expired";
        case EStatus::NoPrompt:
            return "noPrompt";
        case EStatus::Running:
            return "running";
        case EStatus::Installed:
            return "installed";
        case EStatus::NotDetected:
            return "notDetected";
        default:
            std::unreachable();
        }
    }

    EStatus OnOff(bool bEnabled)
    {
        return bEnabled ? EStatus::On : EStatus::Off;
    }

    CEntry MakeText(std::string strKey, std::string strValue, std::string strDetail)
    {
        return {std::move(strKey), std::move(strValue), EValueKind::Text, std::move(strDetail)};
    }

    CEntry MakeValue(std::string strKey, std::string strValue, EValueKind eKind)
    {
        return {std::move(strKey), std::move(strValue), eKind, {}};
    }

    CEntry MakeStatus(std::string strKey, EStatus eStatus, std::string strDetail)
    {
        return {std::move(strKey), std::string{StatusName(eStatus)}, EValueKind::Status, std::move(strDetail)};
    }
}
