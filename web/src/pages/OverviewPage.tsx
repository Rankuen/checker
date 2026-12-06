import { Bug, Crosshair } from "lucide-react";
import { DetectionCard } from "../cards/DetectionCard";
import { SecurityCard } from "../cards/SecurityCard";
import { SystemCard } from "../cards/SystemCard";
import type { Report } from "../lib/report";

export function OverviewPage({ report }: { report: Report }) {
  return (
    <div className="grid h-full grid-cols-3 gap-4">
      <SystemCard report={report} />
      <SecurityCard report={report} />
      <div className="flex min-h-0 flex-col gap-4">
        <div className="min-h-0 flex-1">
          <DetectionCard report={report} sectionId="antiCheats" icon={Crosshair} detectedTone="positive" />
        </div>
        <div className="min-h-0 flex-1">
          <DetectionCard report={report} sectionId="debuggers" icon={Bug} detectedTone="warning" />
        </div>
      </div>
    </div>
  );
}
