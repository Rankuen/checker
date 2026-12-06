import type { LucideIcon } from "lucide-react";
import { Card, Row } from "../components/Card";
import { useLanguage } from "../lib/i18n";
import type { MessageKey } from "../lib/locales";
import { entriesOf, type Report } from "../lib/report";
import type { Tone } from "../lib/status";

interface DetectionCardProps {
  report: Report;
  sectionId: MessageKey;
  icon: LucideIcon;
  detectedTone: Tone;
}

const rank: Record<string, number> = { running: 0, installed: 1, notDetected: 2 };

export function DetectionCard({ report, sectionId, icon, detectedTone }: DetectionCardProps) {
  const { t } = useLanguage();
  const entries = entriesOf(report, sectionId);
  const sorted = [...entries].sort((a, b) => (rank[a.value] ?? 2) - (rank[b.value] ?? 2));
  const detected = entries.filter((entry) => entry.value !== "notDetected").length;

  return (
    <Card
      title={t(sectionId)}
      icon={icon}
      aside={
        <span className="text-[12px] text-subtle tabular-nums">
          {detected}/{entries.length}
        </span>
      }
    >
      {sorted.map((entry) => (
        <Row
          key={entry.key}
          label={entry.key}
          value={t(`status_${entry.value}` as MessageKey)}
          tone={entry.value === "notDetected" ? "muted" : detectedTone}
        />
      ))}
    </Card>
  );
}
