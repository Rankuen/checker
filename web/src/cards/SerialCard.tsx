import type { LucideIcon } from "lucide-react";
import { Copy } from "lucide-react";
import { useState } from "react";
import { Card } from "../components/Card";
import { useLanguage } from "../lib/i18n";
import type { MessageKey } from "../lib/locales";
import { entriesOf, type Entry, type Report } from "../lib/report";
import type { SerialSectionId } from "../lib/sections";

// sent by the host when a value is missing
const missing = "—";

interface SerialRowProps {
  label: string;
  detail?: string;
  value: string;
  hidden: boolean;
}

function SerialRow({ label, detail, value, hidden }: SerialRowProps) {
  const { t } = useLanguage();
  const [copied, setCopied] = useState(false);
  const copyable = value !== missing;

  const copy = async () => {
    await navigator.clipboard.writeText(value);
    setCopied(true);
    window.setTimeout(() => setCopied(false), 1200);
  };

  return (
    <button
      type="button"
      onClick={copy}
      disabled={!copyable}
      title={hidden ? undefined : value}
      className="group -mx-2 flex w-[calc(100%+1rem)] flex-col gap-0.5 rounded-md px-2 py-[5px] text-left transition-colors outline-none enabled:hover:bg-white/[0.03]"
    >
      <span className="flex w-full items-center justify-between gap-3 text-[11.5px] text-subtle">
        <span className="truncate">{detail ? `${label} · ${detail}` : label}</span>
        {copyable && (
          <span className={`shrink-0 ${copied ? "text-accent" : "opacity-0 group-hover:opacity-100"}`}>
            {copied ? t("copied") : <Copy size={12} />}
          </span>
        )}
      </span>
      <span
        className={`w-full truncate text-[13px] tabular-nums transition-[filter] ${
          copyable ? "text-foreground" : "text-subtle"
        } ${hidden && copyable ? "blur-[5px] select-none" : ""}`}
      >
        {value}
      </span>
    </button>
  );
}

interface SerialCardProps {
  report: Report;
  id: SerialSectionId;
  icon: LucideIcon;
  hidden: boolean;
}

export function SerialCard({ report, id, icon, hidden }: SerialCardProps) {
  const { t } = useLanguage();

  const detailOf = (entry: Entry) => {
    if (!entry.detail) {
      return undefined;
    }
    return id === "serialNetwork" ? `${t("permanentMac")} ${entry.detail}` : entry.detail;
  };

  return (
    <Card title={t(id)} icon={icon}>
      {entriesOf(report, id).map((entry, index) => (
        <SerialRow
          key={`${entry.key}-${index}`}
          label={t(entry.key as MessageKey)}
          detail={detailOf(entry)}
          value={entry.value}
          hidden={hidden}
        />
      ))}
    </Card>
  );
}
