import { Cpu } from "lucide-react";
import { useEffect, useState } from "react";
import { Card, Row } from "../components/Card";
import { formatEntry } from "../lib/format";
import { useLanguage } from "../lib/i18n";
import { entriesOf, type Report } from "../lib/report";
import { systemRows } from "../lib/sections";
import { statusTone } from "../lib/status";

function useHalfMinuteTick() {
  const [now, setNow] = useState(Date.now);

  useEffect(() => {
    const timer = window.setInterval(() => setNow(Date.now()), 30_000);
    return () => window.clearInterval(timer);
  }, []);

  return now;
}

export function SystemCard({ report }: { report: Report }) {
  const { language, t } = useLanguage();
  const now = useHalfMinuteTick();
  const entries = entriesOf(report, "system");
  const elapsedSeconds = Math.floor((now - report.receivedAt) / 1000);

  return (
    <Card title={t("system")} icon={Cpu}>
      {systemRows.map((key) => {
        const entry = entries.find((item) => item.key === key);
        if (!entry) {
          return null;
        }
        return (
          <Row
            key={key}
            label={t(key)}
            value={formatEntry(entry, t, language.code, elapsedSeconds)}
            tone={entry.kind === "status" ? statusTone(key, entry.value) : undefined}
          />
        );
      })}
    </Card>
  );
}
