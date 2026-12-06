import { SiDiscord } from "@icons-pack/react-simple-icons";
import { Download, Eye, EyeOff, Fingerprint, LayoutGrid, type LucideIcon } from "lucide-react";
import type { PointerEvent, ReactNode } from "react";
import { send } from "../lib/host";
import { useLanguage } from "../lib/i18n";
import { LanguageMenu } from "./LanguageMenu";
import { Logo } from "./Logo";

export type Page = "overview" | "serials";

function startDrag(event: PointerEvent<HTMLElement>) {
  if (event.button !== 0 || (event.target as HTMLElement).closest("button, [role=menu]")) {
    return;
  }

  event.preventDefault();
  send("window:drag");
}

interface TitleBarProps {
  page: Page;
  onPageChange: (page: Page) => void;
  serialsHidden: boolean;
  onToggleSerials: () => void;
  onExport?: () => void;
}

export function TitleBar({ page, onPageChange, serialsHidden, onToggleSerials, onExport }: TitleBarProps) {
  const { t } = useLanguage();

  return (
    <header
      onPointerDown={startDrag}
      className="relative flex h-14 shrink-0 cursor-default items-center gap-4 border-b border-border px-5"
    >
      <Logo className="h-5 w-auto text-accent" />

      <nav className="flex items-center gap-0.5 rounded-lg border border-border bg-surface p-0.5">
        <PageTab active={page === "overview"} icon={LayoutGrid} onClick={() => onPageChange("overview")}>
          {t("overview")}
        </PageTab>
        <PageTab active={page === "serials"} icon={Fingerprint} onClick={() => onPageChange("serials")}>
          {t("serials")}
        </PageTab>
      </nav>

      <div className="absolute left-1/2 flex h-8 -translate-x-1/2 items-center rounded-lg border border-border bg-surface px-4">
        <span className="font-display text-[12px] font-bold tracking-[0.08em] text-muted uppercase">
          <span className="text-foreground">Rankuen</span> <span className="text-accent">V1</span> Checker
        </span>
      </div>

      <div className="ml-auto flex items-center gap-1">
        {page === "serials" && (
          <IconButton
            label={serialsHidden ? t("showSerials") : t("hideSerials")}
            icon={serialsHidden ? EyeOff : Eye}
            onClick={onToggleSerials}
          />
        )}
        <IconButton label={t("exportReport")} icon={Download} disabled={!onExport} onClick={() => onExport?.()} />
        <button
          type="button"
          aria-label="Discord"
          title="discord.gg/rankuen"
          onClick={() => send("open:discord")}
          className="grid size-8 place-items-center text-subtle outline-none transition-colors hover:text-foreground"
        >
          <SiDiscord size={16} />
        </button>
        <LanguageMenu />
      </div>
    </header>
  );
}

interface PageTabProps {
  active: boolean;
  icon: LucideIcon;
  onClick: () => void;
  children: ReactNode;
}

function PageTab({ active, icon: Icon, onClick, children }: PageTabProps) {
  return (
    <button
      type="button"
      onClick={onClick}
      aria-pressed={active}
      className={`flex h-7 items-center gap-1.5 rounded-md px-2.5 text-[12.5px] font-medium outline-none transition-colors ${
        active ? "bg-white/[0.08] text-foreground" : "text-subtle hover:text-muted"
      }`}
    >
      <Icon size={14} strokeWidth={1.75} />
      {children}
    </button>
  );
}

interface IconButtonProps {
  label: string;
  icon: LucideIcon;
  disabled?: boolean;
  onClick: () => void;
}

function IconButton({ label, icon: Icon, disabled, onClick }: IconButtonProps) {
  return (
    <button
      type="button"
      aria-label={label}
      title={label}
      disabled={disabled}
      onClick={onClick}
      className="grid size-8 place-items-center text-subtle outline-none transition-colors hover:text-foreground disabled:opacity-40"
    >
      <Icon size={16} strokeWidth={1.75} />
    </button>
  );
}
