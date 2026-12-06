#pragma once
#ifndef CHECKER_APP_C_APP_WINDOW_HPP
#define CHECKER_APP_C_APP_WINDOW_HPP

#include <Windows.h>
#include <WebView2.h>
#include <wrl/client.h>

#include <cstddef>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>

namespace checker::app
{
    class CAppWindow
    {
    public:
        explicit CAppWindow(HINSTANCE hInstance);

        CAppWindow(const CAppWindow &) = delete;
        CAppWindow &operator=(const CAppWindow &) = delete;
        CAppWindow(CAppWindow &&) = delete;
        CAppWindow &operator=(CAppWindow &&) = delete;
        ~CAppWindow();

        void Show(int nShowCmd);
        [[nodiscard]] int Run();
        [[nodiscard]] bool IsScanRunning() const noexcept;

    private:
        struct CPendingReport
        {
            std::mutex m_mutex;
            std::string m_strJson;
        };

        static LRESULT CALLBACK WindowProc(HWND hWindow, UINT uMessage, WPARAM wParam, LPARAM lParam);

        LRESULT HandleMessage(UINT uMessage, WPARAM wParam, LPARAM lParam);
        void DestroyNativeWindow() noexcept;

        void CreateWebView();
        HRESULT OnEnvironmentCreated(HRESULT hrResult, ICoreWebView2Environment *pEnvironment);
        HRESULT OnControllerCreated(HRESULT hrResult, ICoreWebView2Controller *pController);
        void ConfigureSettings();
        void RegisterHandlers();
        void ServeIndex(ICoreWebView2WebResourceRequestedEventArgs *pArgs);
        void ResizeWebView();
        void FitToMonitor();
        void Fail(std::wstring_view message);

        void OnWebMessage(std::wstring_view message);
        void BeginDrag();
        void UpdateDrag();
        void StartScan();
        void DeliverReport();
        void SaveReport();

        HINSTANCE m_hInstance = nullptr;
        HWND m_hWindow = nullptr;
        std::span<const std::byte> m_indexHtml;

        Microsoft::WRL::ComPtr<ICoreWebView2Environment> m_cpEnvironment;
        Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_cpController;
        Microsoft::WRL::ComPtr<ICoreWebView2> m_cpWebView;

        POINT m_dragCursorOrigin = {};
        POINT m_dragWindowOrigin = {};
        bool m_bDragging = false;

        std::shared_ptr<CPendingReport> m_spPendingReport = std::make_shared<CPendingReport>();
        std::thread m_scanThread;
        bool m_bScanRunning = false;

        std::wstring m_wstrPendingExport;
    };
}

#endif
