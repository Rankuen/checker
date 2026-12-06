#include "app/c_app_window.hpp"

#include <dwmapi.h>
#include <ShlObj.h>
#include <Shlwapi.h>
#include <ShObjIdl.h>
#include <wrl.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <utility>

#include "app/c_app_error.hpp"
#include "app/resource.hpp"
#include "scan/scanner.hpp"
#include "util/c_com_scope.hpp"
#include "util/text.hpp"
#include "util/windows_info.hpp"

namespace checker::app
{
    namespace
    {
        constexpr const wchar_t *k_className = L"RankuenCheckerWindow";
        constexpr const wchar_t *k_windowTitle = L"Rankuen Checker";
        constexpr const wchar_t *k_resourceFilter = L"https://checker.local/*";
        constexpr const wchar_t *k_indexUri = L"https://checker.local/index.html";
        constexpr const wchar_t *k_discordInvite = L"https://discord.gg/rankuen";
        constexpr std::wstring_view k_origin = L"https://checker.local/";
        constexpr std::wstring_view k_exportPrefix = L"export:";

        constexpr int k_logicalWidth = 1120;
        constexpr int k_logicalHeight = 700;
        constexpr double k_maxScreenFraction = 0.94;

        constexpr UINT k_scanCompleteMessage = WM_APP + 1;
        constexpr UINT k_exportMessage = WM_APP + 2;

        constexpr int k_httpOk = 200;
        constexpr int k_httpNotFound = 404;

        constexpr COREWEBVIEW2_COLOR k_background = {255, 10, 10, 10};
        constexpr COLORREF k_borderColor = RGB(32, 32, 34);

        std::span<const std::byte> LoadIndexHtml(HINSTANCE hInstance)
        {
            const HRSRC hResource = FindResourceW(hInstance, MAKEINTRESOURCEW(IDR_INDEX_HTML), RT_RCDATA);
            if (hResource == nullptr)
            {
                throw CAppError{"The embedded interface is missing from this build."};
            }

            const HGLOBAL hData = LoadResource(hInstance, hResource);
            const DWORD uSize = SizeofResource(hInstance, hResource);
            const void *pData = LockResource(hData);
            if (pData == nullptr || uSize == 0)
            {
                throw CAppError{"The embedded interface could not be loaded."};
            }

            return {static_cast<const std::byte *>(pData), uSize};
        }

        std::wstring GetUserDataFolder()
        {
            PWSTR szLocalAppData = nullptr;
            if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &szLocalAppData)))
            {
                throw CAppError{"Could not locate the local application data folder."};
            }

            const std::filesystem::path folder = std::filesystem::path{szLocalAppData} / L"Rankuen" / L"Checker";
            CoTaskMemFree(szLocalAppData);
            return folder.wstring();
        }

        bool IsOwnOrigin(std::wstring_view uri)
        {
            return uri.starts_with(k_origin) || uri == L"about:blank";
        }

        std::wstring DefaultReportName()
        {
            SYSTEMTIME now = {};
            GetLocalTime(&now);
            return std::format(L"rankuen-checker-{}-{:04}-{:02}-{:02}.txt",
                               util::ReadComputerName(),
                               now.wYear,
                               now.wMonth,
                               now.wDay);
        }

        bool WriteUtf8File(const std::filesystem::path &rPath, std::wstring_view content)
        {
            constexpr std::string_view k_utf8Bom = "\xEF\xBB\xBF";
            const std::string strContent = util::ToUtf8(content);

            std::ofstream file{rPath, std::ios::binary | std::ios::trunc};
            file.write(k_utf8Bom.data(), static_cast<std::streamsize>(k_utf8Bom.size()));
            file.write(strContent.data(), static_cast<std::streamsize>(strContent.size()));
            file.close();
            return file.good();
        }
    }

    CAppWindow::CAppWindow(HINSTANCE hInstance) :
        m_hInstance{hInstance},
        m_indexHtml{LoadIndexHtml(hInstance)}
    {
        WNDCLASSEXW windowClass = {};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
        windowClass.lpfnWndProc = &CAppWindow::WindowProc;
        windowClass.hInstance = hInstance;
        windowClass.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APP));
        windowClass.hIconSm = windowClass.hIcon;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        windowClass.lpszClassName = k_className;

        if (RegisterClassExW(&windowClass) == 0)
        {
            throw CAppError{"Could not register the window class."};
        }

        CreateWindowExW(0,
                        k_className,
                        k_windowTitle,
                        WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX,
                        CW_USEDEFAULT,
                        CW_USEDEFAULT,
                        k_logicalWidth,
                        k_logicalHeight,
                        nullptr,
                        nullptr,
                        hInstance,
                        this);
        if (m_hWindow == nullptr)
        {
            UnregisterClassW(k_className, m_hInstance);
            throw CAppError{"Could not create the main window."};
        }

        // the destructor won't run if we throw from here
        try
        {
            const DWM_WINDOW_CORNER_PREFERENCE eCorners = DWMWCP_ROUND;
            DwmSetWindowAttribute(m_hWindow, DWMWA_WINDOW_CORNER_PREFERENCE, &eCorners, sizeof(eCorners));
            DwmSetWindowAttribute(m_hWindow, DWMWA_BORDER_COLOR, &k_borderColor, sizeof(k_borderColor));

            FitToMonitor();
            CreateWebView();
        }
        catch (...)
        {
            DestroyNativeWindow();
            UnregisterClassW(k_className, m_hInstance);
            throw;
        }
    }

    CAppWindow::~CAppWindow()
    {
        // the scan can hang inside a provider call, don't wait for it
        if (m_scanThread.joinable())
        {
            m_scanThread.detach();
        }

        if (m_cpController)
        {
            m_cpController->Close();
        }

        DestroyNativeWindow();
        UnregisterClassW(k_className, m_hInstance);
    }

    void CAppWindow::Show(int nShowCmd)
    {
        ShowWindow(m_hWindow, nShowCmd);
        UpdateWindow(m_hWindow);
    }

    int CAppWindow::Run()
    {
        MSG message = {};
        while (GetMessageW(&message, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        return static_cast<int>(message.wParam);
    }

    bool CAppWindow::IsScanRunning() const noexcept
    {
        return m_bScanRunning;
    }

    LRESULT CALLBACK CAppWindow::WindowProc(HWND hWindow, UINT uMessage, WPARAM wParam, LPARAM lParam)
    {
        if (uMessage == WM_NCCREATE)
        {
            const auto *pCreate = reinterpret_cast<const CREATESTRUCTW *>(lParam);
            auto *pSelf = static_cast<CAppWindow *>(pCreate->lpCreateParams);
            pSelf->m_hWindow = hWindow;
            SetWindowLongPtrW(hWindow, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pSelf));
        }

        auto *pSelf = reinterpret_cast<CAppWindow *>(GetWindowLongPtrW(hWindow, GWLP_USERDATA));
        if (pSelf == nullptr)
        {
            return DefWindowProcW(hWindow, uMessage, wParam, lParam);
        }

        return pSelf->HandleMessage(uMessage, wParam, lParam);
    }

    LRESULT CAppWindow::HandleMessage(UINT uMessage, WPARAM wParam, LPARAM lParam)
    {
        switch (uMessage)
        {
        case WM_SIZE:
            ResizeWebView();
            return 0;
        case WM_MOUSEMOVE:
            if (m_bDragging)
            {
                UpdateDrag();
                return 0;
            }
            break;
        case WM_LBUTTONUP:
            if (m_bDragging)
            {
                ReleaseCapture();
                return 0;
            }
            break;
        case WM_CAPTURECHANGED:
            m_bDragging = false;
            break;
        case WM_MOVE:
            [[fallthrough]];
        case WM_MOVING:
            if (m_cpController)
            {
                m_cpController->NotifyParentWindowPositionChanged();
            }
            break;
        case WM_DPICHANGED:
        {
            const auto *pSuggested = reinterpret_cast<const RECT *>(lParam);
            SetWindowPos(m_hWindow,
                         nullptr,
                         pSuggested->left,
                         pSuggested->top,
                         pSuggested->right - pSuggested->left,
                         pSuggested->bottom - pSuggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case k_scanCompleteMessage:
            DeliverReport();
            return 0;
        case k_exportMessage:
            SaveReport();
            return 0;
        case WM_DESTROY:
            SetWindowLongPtrW(m_hWindow, GWLP_USERDATA, 0);
            m_hWindow = nullptr;
            PostQuitMessage(0);
            return 0;
        default:
            break;
        }

        return DefWindowProcW(m_hWindow, uMessage, wParam, lParam);
    }

    void CAppWindow::DestroyNativeWindow() noexcept
    {
        if (m_hWindow == nullptr)
        {
            return;
        }

        // unhook first so WM_DESTROY doesn't post WM_QUIT
        SetWindowLongPtrW(m_hWindow, GWLP_USERDATA, 0);
        DestroyWindow(std::exchange(m_hWindow, nullptr));
    }

    void CAppWindow::CreateWebView()
    {
        const std::wstring wstrUserData = GetUserDataFolder();

        const auto onCreated = Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT hrResult, ICoreWebView2Environment *pEnvironment) -> HRESULT
            {
                return OnEnvironmentCreated(hrResult, pEnvironment);
            });

        const HRESULT hrCreate = CreateCoreWebView2EnvironmentWithOptions(nullptr,
                                                                          wstrUserData.c_str(),
                                                                          nullptr,
                                                                          onCreated.Get());
        if (FAILED(hrCreate))
        {
            throw CAppError{"Microsoft Edge WebView2 Runtime is not installed.\n\n"
                            "Download it from https://go.microsoft.com/fwlink/p/?LinkId=2124703"};
        }
    }

    HRESULT CAppWindow::OnEnvironmentCreated(HRESULT hrResult, ICoreWebView2Environment *pEnvironment)
    {
        if (FAILED(hrResult) || pEnvironment == nullptr)
        {
            Fail(L"Microsoft Edge WebView2 Runtime could not be started.");
            return S_OK;
        }

        m_cpEnvironment = pEnvironment;

        const auto onCreated = Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [this](HRESULT hrController, ICoreWebView2Controller *pController) -> HRESULT
            {
                return OnControllerCreated(hrController, pController);
            });

        return m_cpEnvironment->CreateCoreWebView2Controller(m_hWindow, onCreated.Get());
    }

    HRESULT CAppWindow::OnControllerCreated(HRESULT hrResult, ICoreWebView2Controller *pController)
    {
        if (FAILED(hrResult) || pController == nullptr || m_hWindow == nullptr)
        {
            Fail(L"The interface could not be created.");
            return S_OK;
        }

        m_cpController = pController;
        m_cpController->get_CoreWebView2(&m_cpWebView);

        Microsoft::WRL::ComPtr<ICoreWebView2Controller2> cpController2;
        if (SUCCEEDED(m_cpController.As(&cpController2)))
        {
            cpController2->put_DefaultBackgroundColor(k_background);
        }

        ConfigureSettings();
        RegisterHandlers();
        ResizeWebView();

        m_cpWebView->AddWebResourceRequestedFilter(k_resourceFilter, COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
        m_cpWebView->Navigate(k_indexUri);
        return S_OK;
    }

    void CAppWindow::ConfigureSettings()
    {
        Microsoft::WRL::ComPtr<ICoreWebView2Settings> cpSettings;
        if (FAILED(m_cpWebView->get_Settings(&cpSettings)))
        {
            return;
        }

#ifdef NDEBUG
        constexpr BOOL k_developerMode = FALSE;
#else
        constexpr BOOL k_developerMode = TRUE;
#endif

        cpSettings->put_AreDevToolsEnabled(k_developerMode);
        cpSettings->put_AreDefaultContextMenusEnabled(k_developerMode);
        cpSettings->put_IsStatusBarEnabled(FALSE);
        cpSettings->put_IsZoomControlEnabled(FALSE);
        cpSettings->put_IsBuiltInErrorPageEnabled(FALSE);

        Microsoft::WRL::ComPtr<ICoreWebView2Settings3> cpSettings3;
        if (SUCCEEDED(cpSettings.As(&cpSettings3)))
        {
            cpSettings3->put_AreBrowserAcceleratorKeysEnabled(k_developerMode);
        }
    }

    void CAppWindow::RegisterHandlers()
    {
        const auto onResource = Microsoft::WRL::Callback<ICoreWebView2WebResourceRequestedEventHandler>(
            [this](ICoreWebView2 *, ICoreWebView2WebResourceRequestedEventArgs *pArgs) -> HRESULT
            {
                ServeIndex(pArgs);
                return S_OK;
            });
        m_cpWebView->add_WebResourceRequested(onResource.Get(), nullptr);

        const auto onMessage = Microsoft::WRL::Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [this](ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *pArgs) -> HRESULT
            {
                LPWSTR szMessage = nullptr;
                if (SUCCEEDED(pArgs->TryGetWebMessageAsString(&szMessage)) && szMessage != nullptr)
                {
                    OnWebMessage(szMessage);
                    CoTaskMemFree(szMessage);
                }

                return S_OK;
            });
        m_cpWebView->add_WebMessageReceived(onMessage.Get(), nullptr);

        const auto onNavigation = Microsoft::WRL::Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *pArgs) -> HRESULT
            {
                LPWSTR szUri = nullptr;
                if (SUCCEEDED(pArgs->get_Uri(&szUri)) && szUri != nullptr)
                {
                    if (!IsOwnOrigin(szUri))
                    {
                        pArgs->put_Cancel(TRUE);
                    }

                    CoTaskMemFree(szUri);
                }

                return S_OK;
            });
        m_cpWebView->add_NavigationStarting(onNavigation.Get(), nullptr);

        const auto onNewWindow = Microsoft::WRL::Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [](ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *pArgs) -> HRESULT
            {
                pArgs->put_Handled(TRUE);
                return S_OK;
            });
        m_cpWebView->add_NewWindowRequested(onNewWindow.Get(), nullptr);
    }

    void CAppWindow::ServeIndex(ICoreWebView2WebResourceRequestedEventArgs *pArgs)
    {
        Microsoft::WRL::ComPtr<ICoreWebView2WebResourceRequest> cpRequest;
        pArgs->get_Request(&cpRequest);

        LPWSTR szUri = nullptr;
        cpRequest->get_Uri(&szUri);
        const std::wstring wstrUri = szUri != nullptr ? szUri : L"";
        CoTaskMemFree(szUri);

        Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponse> cpResponse;
        if (wstrUri == k_indexUri)
        {
            const auto *pBytes = reinterpret_cast<const BYTE *>(m_indexHtml.data());
            Microsoft::WRL::ComPtr<IStream> cpStream;
            cpStream.Attach(SHCreateMemStream(pBytes, static_cast<UINT>(m_indexHtml.size())));

            m_cpEnvironment->CreateWebResourceResponse(cpStream.Get(),
                                                       k_httpOk,
                                                       L"OK",
                                                       L"Content-Type: text/html; charset=utf-8",
                                                       &cpResponse);
        }
        else
        {
            m_cpEnvironment->CreateWebResourceResponse(nullptr, k_httpNotFound, L"Not Found", L"", &cpResponse);
        }

        pArgs->put_Response(cpResponse.Get());
    }

    void CAppWindow::ResizeWebView()
    {
        if (!m_cpController || m_hWindow == nullptr)
        {
            return;
        }

        RECT bounds = {};
        GetClientRect(m_hWindow, &bounds);
        m_cpController->put_Bounds(bounds);
    }

    void CAppWindow::FitToMonitor()
    {
        const HMONITOR hMonitor = MonitorFromWindow(m_hWindow, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO monitorInfo = {};
        monitorInfo.cbSize = sizeof(monitorInfo);
        GetMonitorInfoW(hMonitor, &monitorInfo);

        const RECT &rWork = monitorInfo.rcWork;
        const int nWorkWidth = rWork.right - rWork.left;
        const int nWorkHeight = rWork.bottom - rWork.top;

        const int nDpi = static_cast<int>(GetDpiForWindow(m_hWindow));
        const int nMaxWidth = static_cast<int>(nWorkWidth * k_maxScreenFraction);
        const int nMaxHeight = static_cast<int>(nWorkHeight * k_maxScreenFraction);
        const int nWidth = std::min(MulDiv(k_logicalWidth, nDpi, USER_DEFAULT_SCREEN_DPI), nMaxWidth);
        const int nHeight = std::min(MulDiv(k_logicalHeight, nDpi, USER_DEFAULT_SCREEN_DPI), nMaxHeight);

        SetWindowPos(m_hWindow,
                     nullptr,
                     rWork.left + (nWorkWidth - nWidth) / 2,
                     rWork.top + (nWorkHeight - nHeight) / 2,
                     nWidth,
                     nHeight,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    void CAppWindow::Fail(std::wstring_view message)
    {
        const std::wstring wstrMessage{message};
        MessageBoxW(m_hWindow, wstrMessage.c_str(), k_windowTitle, MB_OK | MB_ICONERROR);

        if (m_hWindow != nullptr)
        {
            DestroyWindow(m_hWindow);
        }
    }

    void CAppWindow::OnWebMessage(std::wstring_view message)
    {
        if (message == L"window:drag")
        {
            BeginDrag();
        }
        else if (message == L"app:ready")
        {
            StartScan();
        }
        else if (message.starts_with(k_exportPrefix))
        {
            // IFileSaveDialog pumps messages, keep it out of the WebView2 callback
            m_wstrPendingExport = message.substr(k_exportPrefix.size());
            PostMessageW(m_hWindow, k_exportMessage, 0, 0);
        }
        else if (message == L"open:discord")
        {
            // via explorer so the browser doesn't start elevated
            ShellExecuteW(m_hWindow, L"open", L"explorer.exe", k_discordInvite, nullptr, SW_SHOWNORMAL);
        }
    }

    void CAppWindow::BeginDrag()
    {
        if (GetAsyncKeyState(VK_LBUTTON) >= 0)
        {
            return;
        }

        RECT windowRect = {};
        GetWindowRect(m_hWindow, &windowRect);
        GetCursorPos(&m_dragCursorOrigin);
        m_dragWindowOrigin = {windowRect.left, windowRect.top};

        ReleaseCapture();
        SetCapture(m_hWindow);
        m_bDragging = GetCapture() == m_hWindow;
    }

    void CAppWindow::UpdateDrag()
    {
        if (GetAsyncKeyState(VK_LBUTTON) >= 0)
        {
            ReleaseCapture();
            return;
        }

        POINT cursor = {};
        GetCursorPos(&cursor);

        SetWindowPos(m_hWindow,
                     nullptr,
                     m_dragWindowOrigin.x + cursor.x - m_dragCursorOrigin.x,
                     m_dragWindowOrigin.y + cursor.y - m_dragCursorOrigin.y,
                     0,
                     0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    void CAppWindow::StartScan()
    {
        if (m_bScanRunning)
        {
            return;
        }

        if (m_scanThread.joinable())
        {
            m_scanThread.join();
        }

        m_bScanRunning = true;
        m_scanThread = std::thread{[spPending = m_spPendingReport, hWindow = m_hWindow]
        {
            const util::CComScope comScope;

            std::string strReport;
            // _com_error isn't a std::exception
            try
            {
                strReport = scan::SerializeReport(scan::RunScan());
            }
            catch (...)
            {
                strReport = R"({"type":"error"})";
            }

            {
                const std::scoped_lock lock{spPending->m_mutex};
                spPending->m_strJson = std::move(strReport);
            }

            PostMessageW(hWindow, k_scanCompleteMessage, 0, 0);
        }};
    }

    void CAppWindow::DeliverReport()
    {
        m_bScanRunning = false;

        std::string strReport;
        {
            const std::scoped_lock lock{m_spPendingReport->m_mutex};
            strReport = std::exchange(m_spPendingReport->m_strJson, {});
        }

        if (m_cpWebView && !strReport.empty())
        {
            m_cpWebView->PostWebMessageAsJson(util::ToWide(strReport).c_str());
        }
    }

    void CAppWindow::SaveReport()
    {
        const std::wstring wstrContent = std::exchange(m_wstrPendingExport, {});

        Microsoft::WRL::ComPtr<IFileSaveDialog> cpDialog;
        if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cpDialog))))
        {
            return;
        }

        constexpr std::array<COMDLG_FILTERSPEC, 1> k_fileTypes = {{{L"Text file", L"*.txt"}}};
        cpDialog->SetFileTypes(static_cast<UINT>(k_fileTypes.size()), k_fileTypes.data());
        cpDialog->SetDefaultExtension(L"txt");
        cpDialog->SetFileName(DefaultReportName().c_str());

        Microsoft::WRL::ComPtr<IShellItem> cpDesktop;
        if (SUCCEEDED(SHGetKnownFolderItem(FOLDERID_Desktop, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(&cpDesktop))))
        {
            cpDialog->SetDefaultFolder(cpDesktop.Get());
        }

        if (FAILED(cpDialog->Show(m_hWindow)))
        {
            return;
        }

        Microsoft::WRL::ComPtr<IShellItem> cpResult;
        PWSTR szPath = nullptr;
        if (FAILED(cpDialog->GetResult(&cpResult)) || FAILED(cpResult->GetDisplayName(SIGDN_FILESYSPATH, &szPath)))
        {
            return;
        }

        const std::filesystem::path path{szPath};
        CoTaskMemFree(szPath);

        if (!WriteUtf8File(path, wstrContent))
        {
            MessageBoxW(m_hWindow, L"The report could not be saved.", k_windowTitle, MB_OK | MB_ICONERROR);
        }
    }
}
