import { CircuitBoard, HardDrive, KeyRound, MemoryStick, Monitor, Network, type LucideIcon } from "lucide-react";
import { SerialCard } from "../cards/SerialCard";
import type { Report } from "../lib/report";
import type { SerialSectionId } from "../lib/sections";

const columns: { id: SerialSectionId; icon: LucideIcon }[][] = [
  [
    { id: "serialBoard", icon: CircuitBoard },
    { id: "serialCpu", icon: MemoryStick },
  ],
  [
    { id: "serialStorage", icon: HardDrive },
    { id: "serialNetwork", icon: Network },
  ],
  [
    { id: "serialDisplay", icon: Monitor },
    { id: "serialWindows", icon: KeyRound },
  ],
];

export function SerialsPage({ report, hidden }: { report: Report; hidden: boolean }) {
  return (
    <div className="grid h-full grid-cols-3 gap-4">
      {columns.map((column) => (
        <div key={column[0].id} className="flex min-h-0 flex-col gap-4">
          {column.map((card) => (
            <div key={card.id} className="min-h-0 flex-auto">
              <SerialCard report={report} id={card.id} icon={card.icon} hidden={hidden} />
            </div>
          ))}
        </div>
      ))}
    </div>
  );
}
