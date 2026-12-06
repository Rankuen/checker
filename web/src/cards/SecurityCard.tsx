import { ShieldCheck } from "lucide-react";
import { Card, Row } from "../components/Card";
import { useLanguage } from "../lib/i18n";
import { entriesOf, type Report } from "../lib/report";
import { securityRows } from "../lib/sections";
import { statusText, statusTone } from "../lib/status";

export function SecurityCard({ report }: { report: Report }) {
  const { t } = useLanguage();
  const entries = entriesOf(report, "security");

  return (
    <Card title={t("security")} icon={ShieldCheck}>
      {securityRows.map((key) => {
        const entry = entries.find((item) => item.key === key);
        if (!entry) {
          return null;
        }
        return (
          <Row
            key={key}
            label={t(key)}
            value={statusText(t, entry.value, entry.detail)}
            tone={statusTone(key, entry.value)}
          />
        );
      })}
    </Card>
  );
}
