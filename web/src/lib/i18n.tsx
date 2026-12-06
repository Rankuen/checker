import { DE, ES, FR, IT, PL, RU, TR, US, type FlagComponent } from "country-flag-icons/react/3x2";
import { createContext, useCallback, useContext, useEffect, useState, type ReactNode } from "react";
import { translations, type MessageKey } from "./locales";

export interface Language {
  code: string;
  label: string;
  Flag: FlagComponent;
}

export const languages: Language[] = [
  { code: "en", label: "English", Flag: US },
  { code: "it", label: "Italiano", Flag: IT },
  { code: "de", label: "Deutsch", Flag: DE },
  { code: "fr", label: "Français", Flag: FR },
  { code: "es", label: "Español", Flag: ES },
  { code: "ru", label: "Русский", Flag: RU },
  { code: "tr", label: "Türkçe", Flag: TR },
  { code: "pl", label: "Polski", Flag: PL },
];

const storageKey = "checker.language";

function initialLanguage(): Language {
  const stored = localStorage.getItem(storageKey);
  const preferred = stored ?? navigator.language.slice(0, 2);
  return languages.find((language) => language.code === preferred) ?? languages[0];
}

interface LanguageState {
  language: Language;
  setLanguage: (language: Language) => void;
  t: (key: MessageKey) => string;
}

const LanguageContext = createContext<LanguageState | null>(null);

export function LanguageProvider({ children }: { children: ReactNode }) {
  const [language, setLanguage] = useState(initialLanguage);

  useEffect(() => {
    localStorage.setItem(storageKey, language.code);
    document.documentElement.lang = language.code;
  }, [language]);

  const t = useCallback(
    (key: MessageKey) => translations[language.code]?.[key] ?? translations.en[key] ?? key,
    [language],
  );

  return <LanguageContext value={{ language, setLanguage, t }}>{children}</LanguageContext>;
}

export function useLanguage() {
  const state = useContext(LanguageContext);
  if (!state) {
    throw new Error("useLanguage must be used inside LanguageProvider");
  }
  return state;
}
