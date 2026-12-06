import type { LucideIcon } from "lucide-react";
import type { ReactNode } from "react";
import type { Tone } from "../lib/status";

interface CardProps {
  title: string;
  icon: LucideIcon;
  aside?: ReactNode;
  children: ReactNode;
}

export function Card({ title, icon: Icon, aside, children }: CardProps) {
  return (
    <section className="card-in flex h-full min-h-0 flex-col rounded-xl border border-border bg-surface p-4">
      <header className="mb-2.5 flex shrink-0 items-center gap-2.5">
        <span className="grid size-7 place-items-center rounded-lg border border-border bg-white/[0.03] text-accent">
          <Icon size={15} strokeWidth={1.75} />
        </span>
        <h2 className="text-[14px] font-medium">{title}</h2>
        {aside && <div className="ml-auto">{aside}</div>}
      </header>
      <div className="-mr-3 min-h-0 flex-1 overflow-y-auto pr-3">{children}</div>
    </section>
  );
}

const toneColors: Record<Tone, string> = {
  positive: "bg-emerald-400",
  muted: "bg-zinc-600",
  warning: "bg-amber-400",
};

interface RowProps {
  label: string;
  value: string;
  tone?: Tone;
}

export function Row({ label, value, tone }: RowProps) {
  return (
    <div className="flex items-baseline justify-between gap-6 py-[5px] text-[13px]">
      <span className="shrink-0 text-subtle">{label}</span>
      <span
        title={value}
        className={`flex min-w-0 items-center gap-2 text-right tabular-nums select-text ${
          tone === "muted" ? "text-muted" : "text-foreground"
        }`}
      >
        {tone && <span className={`size-1.5 shrink-0 rounded-full ${toneColors[tone]}`} />}
        <span className="truncate">{value}</span>
      </span>
    </div>
  );
}
