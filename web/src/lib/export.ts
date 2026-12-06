import { formatEntry } from "./format";
import { translations, type MessageKey } from "./locales";
import { entriesOf, type Entry, type Report } from "./report";
import { detectionSections, securityRows, serialSections, systemRows } from "./sections";

// always english, it goes to support
const t = (key: MessageKey) => translations.en[key] ?? key;

const labelWidth = 30;
const rule = "=".repeat(64);

function line(label: string, value: string) {
  return `  ${label.padEnd(labelWidth)} ${value}`;
}

function heading(title: string) {
  return ["", `[${title}]`];
}

function rowsSection(report: Report, id: MessageKey, rows: MessageKey[], elapsedSeconds: number) {
  const entries = entriesOf(report, id);
  const lines = heading(t(id));
  for (const key of rows) {
    const entry = entries.find((item) => item.key === key);
    if (entry) {
      lines.push(line(t(key), formatEntry(entry, t, "en-GB", elapsedSeconds)));
    }
  }
  return lines;
}

function detectionSection(report: Report, id: MessageKey) {
  const lines = heading(t(id));
  for (const entry of entriesOf(report, id)) {
    lines.push(line(entry.key, t(`status_${entry.value}` as MessageKey)));
  }
  return lines;
}

function serialLines(id: MessageKey, entry: Entry) {
  const label = t(entry.key as MessageKey);
  if (!entry.detail) {
    return [line(label, entry.value)];
  }
  if (id === "serialNetwork") {
    return [line(label, entry.value), line(`${label} (${t("permanentMac").toLowerCase()})`, entry.detail)];
  }
  return [line(`${label} (${entry.detail})`, entry.value)];
}

function serialSection(report: Report, id: MessageKey) {
  return [...heading(t(id)), ...entriesOf(report, id).flatMap((entry) => serialLines(id, entry))];
}

export function buildReportText(report: Report) {
  const now = new Date();
  const elapsedSeconds = Math.floor((now.getTime() - report.receivedAt) / 1000);
  const generated = new Intl.DateTimeFormat("en-GB", { dateStyle: "medium", timeStyle: "short" }).format(now);

  return [
    "Rankuen V1 Checker report",
    `Generated ${generated}, scan took ${Math.round(report.elapsedMs)} ms`,
    rule,
    ...rowsSection(report, "system", systemRows, elapsedSeconds),
    ...rowsSection(report, "security", securityRows, elapsedSeconds),
    ...detectionSections.flatMap((id) => detectionSection(report, id)),
    "",
    rule,
    ...serialSections.flatMap((id) => serialSection(report, id)),
    "",
  ].join("\r\n");
}
