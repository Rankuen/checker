#include "app/c_app_error.hpp"
#include "app/c_app_window.hpp"
#include "util/c_com_scope.hpp"
#include "util/text.hpp"

#include <Windows.h>

#include <string>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nShowCmd)
{
    const checker::util::CComScope comScope{COINIT_APARTMENTTHREADED};

    // needed by the WMI queries on the scan thread
    CoInitializeSecurity(nullptr,
                         -1,
                         nullptr,
                         nullptr,
                         RPC_C_AUTHN_LEVEL_DEFAULT,
                         RPC_C_IMP_LEVEL_IMPERSONATE,
                         nullptr,
                         EOAC_NONE,
                         nullptr);

    try
    {
        checker::app::CAppWindow window{hInstance};
        window.Show(nShowCmd);
        const int nExitCode = window.Run();

        // don't run the CRT teardown under a hung scan
        if (window.IsScanRunning())
        {
            ExitProcess(static_cast<UINT>(nExitCode));
        }

        return nExitCode;
    }
    catch (const checker::app::CAppError &rError)
    {
        const std::wstring wstrMessage = checker::util::ToWide(rError.what());
        MessageBoxW(nullptr, wstrMessage.c_str(), L"Rankuen Checker", MB_OK | MB_ICONERROR);
        return 1;
    }
}
