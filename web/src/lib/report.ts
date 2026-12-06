import { useEffect, useState } from "react";
import { bridge, send } from "./host";
import { previewReport } from "./preview";

export type ValueKind = "text" | "date" | "duration" | "cores" | "status" | "disk";

export interface Entry {
  key: string;
  value: string;
  kind: ValueKind;
  detail?: string;
}

export interface Section {
  id: string;
  entries: Entry[];
}

export interface Report {
  elapsedMs: number;
  receivedAt: number;
  sections: Section[];
}

export type ReportState = { status: "loading" } | { status: "failed" } | { status: "ready"; report: Report };

export function entriesOf(report: Report, sectionId: string) {
  return report.sections.find((section) => section.id === sectionId)?.entries ?? [];
}

export function useReport() {
  const [state, setState] = useState<ReportState>({ status: "loading" });

  useEffect(() => {
    const host = bridge;
    if (!host) {
      setState({ status: "ready", report: { ...previewReport, receivedAt: Date.now() } });
      return;
    }

    const onMessage = (event: MessageEvent) => {
      const data = event.data as { type?: string } & Omit<Report, "receivedAt">;
      if (data.type === "report") {
        setState({
          status: "ready",
          report: { elapsedMs: data.elapsedMs, sections: data.sections, receivedAt: Date.now() },
        });
      } else if (data.type === "error") {
        setState({ status: "failed" });
      }
    };

    host.addEventListener("message", onMessage);
    send("app:ready");
    return () => host.removeEventListener("message", onMessage);
  }, []);

  return state;
}
