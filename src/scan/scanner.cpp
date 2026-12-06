#include "scan/scanner.hpp"

#include <chrono>
#include <optional>

#include "scan/overview/c_software_inventory.hpp"
#include "scan/overview/detection_info.hpp"
#include "scan/overview/graphics_info.hpp"
#include "scan/overview/hardware_info.hpp"
#include "scan/overview/os_info.hpp"
#include "scan/overview/security_info.hpp"
#include "scan/overview/storage_info.hpp"
#include "scan/serials/serial_sections.hpp"
#include "scan/smbios/c_smbios_table.hpp"
#include "util/c_json_writer.hpp"

namespace checker::scan
{
    namespace
    {
        CSection CollectSystem(const CSmbiosTable *pSmbios)
        {
            CSection section{"system", {}};
            CollectOperatingSystem(section.m_vEntries);
            CollectHardware(section.m_vEntries, pSmbios);
            CollectGraphics(section.m_vEntries);
            CollectSystemDisk(section.m_vEntries);
            return section;
        }

        void WriteEntry(util::CJsonWriter &rWriter, const CEntry &rEntry)
        {
            rWriter.BeginObject();
            rWriter.Key("key");
            rWriter.String(rEntry.m_strKey);
            rWriter.Key("value");
            rWriter.String(rEntry.m_strValue);
            rWriter.Key("kind");
            rWriter.String(KindName(rEntry.m_eKind));

            if (!rEntry.m_strDetail.empty())
            {
                rWriter.Key("detail");
                rWriter.String(rEntry.m_strDetail);
            }

            rWriter.EndObject();
        }
    }

    CReport RunScan()
    {
        const auto start = std::chrono::steady_clock::now();

        const std::optional<CSmbiosTable> smbios = CSmbiosTable::Load();
        const CSmbiosTable *pSmbios = smbios ? &*smbios : nullptr;
        const CSoftwareInventory inventory = CSoftwareInventory::Capture();

        CReport report;
        report.m_vSections.push_back(CollectSystem(pSmbios));
        report.m_vSections.push_back(CollectSecurity(inventory));
        report.m_vSections.push_back(CollectAntiCheats(inventory));
        report.m_vSections.push_back(CollectDebuggers(inventory));
        report.m_vSections.push_back(CollectBoardSerials(pSmbios));
        report.m_vSections.push_back(CollectProcessorSerials(pSmbios));
        report.m_vSections.push_back(CollectStorageSerials());
        report.m_vSections.push_back(CollectNetworkSerials());
        report.m_vSections.push_back(CollectDisplaySerials());
        report.m_vSections.push_back(CollectWindowsSerials());

        const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
        report.m_fElapsedMs = elapsed.count();
        return report;
    }

    std::string SerializeReport(const CReport &rReport)
    {
        util::CJsonWriter writer;
        writer.BeginObject();
        writer.Key("type");
        writer.String("report");
        writer.Key("elapsedMs");
        writer.Number(rReport.m_fElapsedMs);
        writer.Key("sections");
        writer.BeginArray();

        for (const CSection &rSection : rReport.m_vSections)
        {
            writer.BeginObject();
            writer.Key("id");
            writer.String(rSection.m_strId);
            writer.Key("entries");
            writer.BeginArray();

            for (const CEntry &rEntry : rSection.m_vEntries)
            {
                WriteEntry(writer, rEntry);
            }

            writer.EndArray();
            writer.EndObject();
        }

        writer.EndArray();
        writer.EndObject();
        return writer.GetBuffer();
    }
}
