import { ChevronDown } from "lucide-react";
import { useEffect, useRef, useState } from "react";
import { languages, useLanguage } from "../lib/i18n";

export function LanguageMenu() {
  const { language, setLanguage } = useLanguage();
  const [open, setOpen] = useState(false);
  const root = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (!open) {
      return;
    }

    const onPointerDown = (event: PointerEvent) => {
      if (!root.current?.contains(event.target as Node)) {
        setOpen(false);
      }
    };
    const onKeyDown = (event: KeyboardEvent) => {
      if (event.key === "Escape") {
        setOpen(false);
      }
    };

    document.addEventListener("pointerdown", onPointerDown);
    document.addEventListener("keydown", onKeyDown);
    return () => {
      document.removeEventListener("pointerdown", onPointerDown);
      document.removeEventListener("keydown", onKeyDown);
    };
  }, [open]);

  return (
    <div ref={root} className="relative">
      <button
        type="button"
        aria-label={`Language: ${language.label}`}
        aria-expanded={open}
        onClick={() => setOpen((value) => !value)}
        className="flex h-8 items-center gap-1.5 rounded-lg px-2 text-[13px] outline-none font-medium text-foreground transition-colors hover:bg-surface-hover"
      >
        <language.Flag className="h-3.5 w-5 rounded-[2px]" />
        {language.code.toUpperCase()}
        <ChevronDown size={14} className={`text-subtle transition-transform ${open ? "rotate-180" : ""}`} />
      </button>

      {open && (
        <div
          role="menu"
          className="menu-in absolute top-full right-0 z-50 mt-2 w-44 rounded-[7px] bg-background p-1 shadow-md ring-1 ring-white/10"
        >
          {languages.map((item) => (
            <button
              key={item.code}
              type="button"
              role="menuitem"
              onClick={() => {
                setLanguage(item);
                setOpen(false);
              }}
              className={`flex w-full items-center gap-1.5 rounded-[6px] px-1.5 py-1 text-left text-sm text-white hover:bg-[#262626] ${
                item.code === language.code ? "bg-[#262626]" : ""
              }`}
            >
              <item.Flag className="h-3.5 w-5 rounded-[2px]" />
              {item.label}
            </button>
          ))}
        </div>
      )}
    </div>
  );
}
