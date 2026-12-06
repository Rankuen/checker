import { useState } from "react";
import { TitleBar, type Page } from "./components/TitleBar";
import { buildReportText } from "./lib/export";
import { send } from "./lib/host";
import { useLanguage } from "./lib/i18n";
import { useReport } from "./lib/report";
import { OverviewPage } from "./pages/OverviewPage";
import { SerialsPage } from "./pages/SerialsPage";

export function App() {
  const state = useReport();
  const { t } = useLanguage();
  const [page, setPage] = useState<Page>("overview");
  const [serialsHidden, setSerialsHidden] = useState(false);

  const report = state.status === "ready" ? state.report : null;

  return (
    <div className="flex h-full flex-col">
      <TitleBar
        page={page}
        onPageChange={setPage}
        serialsHidden={serialsHidden}
        onToggleSerials={() => setSerialsHidden((value) => !value)}
        onExport={report ? () => send(`export:${buildReportText(report)}`) : undefined}
      />
      <main className="min-h-0 flex-1 p-5">
        {report && page === "overview" && <OverviewPage report={report} />}
        {report && page === "serials" && <SerialsPage report={report} hidden={serialsHidden} />}
        {state.status === "failed" && (
          <p className="grid h-full place-items-center text-[13px] text-muted">{t("scanFailed")}</p>
        )}
      </main>
    </div>
  );
}
