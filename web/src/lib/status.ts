import type { MessageKey } from "./locales";

export type Tone = "positive" | "muted" | "warning";

const tones: Record<string, Tone> = {
  on: "positive",
  off: "muted",
  unsupported: "muted",
  unknown: "muted",
  evaluation: "warning",
  notRunning: "warning",
  encrypting: "warning",
  decrypting: "warning",
  suspended: "warning",
  waiting: "warning",
  expired: "warning",
  noPrompt: "warning",
};

// on means less secure here
const riskyWhenOn = new Set<string>(["testSigning", "kernelDebug", "remoteDesktop"]);

export function statusTone(key: string, value: string): Tone {
  if (riskyWhenOn.has(key) && value === "on") {
    return "warning";
  }
  return tones[value] ?? "muted";
}

export function statusText(t: (key: MessageKey) => string, value: string, detail?: string) {
  const status = t(`status_${value}` as MessageKey);
  return detail ? `${status} · ${detail}` : status;
}
