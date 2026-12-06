import type { Entry } from "./report";
import { statusText } from "./status";
import type { MessageKey } from "./locales";

type Translate = (key: MessageKey) => string;

function formatDate(value: string, locale: string) {
  const date = new Date(`${value}T00:00:00Z`);
  if (Number.isNaN(date.getTime())) {
    return value;
  }
  return new Intl.DateTimeFormat(locale, {
    day: "2-digit",
    month: "2-digit",
    year: "numeric",
    timeZone: "UTC",
  }).format(date);
}

function formatDuration(totalSeconds: number, t: Translate) {
  const days = Math.floor(totalSeconds / 86_400);
  const hours = Math.floor((totalSeconds % 86_400) / 3600);
  const minutes = Math.floor((totalSeconds % 3600) / 60);
  const parts = days > 0 ? [`${days} ${t("dayUnit")}`] : [];
  return [...parts, `${hours} ${t("hourUnit")}`, `${minutes} ${t("minuteUnit")}`].join(" ");
}

export function formatEntry(entry: Entry, t: Translate, locale: string, elapsedSeconds = 0) {
  switch (entry.kind) {
    case "date":
      return formatDate(entry.value, locale);
    case "duration":
      return formatDuration(Number(entry.value) + elapsedSeconds, t);
    case "cores": {
      const [cores, threads] = entry.value.split("/");
      return `${cores} ${t("coreUnit")} · ${threads} ${t("threadUnit")}`;
    }
    case "disk": {
      const [bus, total, available] = entry.value.split("|");
      return [bus, total, `${available} ${t("freeUnit")}`].filter(Boolean).join(" · ");
    }
    case "status":
      return statusText(t, entry.value, entry.detail);
    default:
      return entry.value;
  }
}
