#include "scan/overview/graphics_info.hpp"

#include <Windows.h>
#include <winternl.h>
#include <d3dkmthk.h>
#include <devguid.h>
#include <dxgi.h>
#include <SetupAPI.h>
#include <wrl/client.h>

#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "scan/overview/size_format.hpp"
#include "util/device_query.hpp"
#include "util/text.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr UINT k_vendorNvidia = 0x10DE;
        // nvidia: 32.0.15.8157 -> 581.57
        constexpr std::size_t k_nvidiaReleaseDigits = 5;
        constexpr std::size_t k_nvidiaMajorDigits = 3;

        struct CDisplayAdapter
        {
            std::string m_strName;
            std::string m_strDriverVersion;
        };

        std::string FormatDriverVersion(UINT uVendorId, std::wstring_view version)
        {
            if (uVendorId != k_vendorNvidia)
            {
                return util::ToUtf8(version);
            }

            std::string strDigits;
            for (const wchar_t cChar : version)
            {
                if (cChar >= L'0' && cChar <= L'9')
                {
                    strDigits += static_cast<char>(cChar);
                }
            }

            if (strDigits.size() < k_nvidiaReleaseDigits)
            {
                return util::ToUtf8(version);
            }

            const std::string strRelease = strDigits.substr(strDigits.size() - k_nvidiaReleaseDigits);
            const std::string_view release{strRelease};
            return std::format("{}.{}", release.substr(0, k_nvidiaMajorDigits), release.substr(k_nvidiaMajorDigits));
        }

        // the DXGI description comes from the driver and can be changed, the devnode name can't
        std::optional<CDisplayAdapter> FindDisplayAdapter(UINT uVendorId, UINT uDeviceId)
        {
            const std::wstring wstrNeedle = std::format(L"VEN_{:04X}&DEV_{:04X}", uVendorId, uDeviceId);
            std::optional<CDisplayAdapter> result;

            util::ForEachPresentDevice(GUID_DEVCLASS_DISPLAY, [&](HDEVINFO hSet, SP_DEVINFO_DATA &rDevice)
            {
                if (result)
                {
                    return;
                }

                const std::optional<std::wstring> hardwareId = util::ReadDeviceProperty(hSet,
                                                                                        rDevice,
                                                                                        SPDRP_HARDWAREID);
                if (!hardwareId || hardwareId->find(wstrNeedle) == std::wstring::npos)
                {
                    return;
                }

                CDisplayAdapter adapter;
                const std::optional<std::wstring> name = util::ReadDeviceProperty(hSet, rDevice, SPDRP_DEVICEDESC);
                adapter.m_strName = util::ToUtf8(name.value_or(L""));

                if (const std::optional<util::CRegistryKey> driver = util::OpenDeviceKey(hSet, rDevice, DIREG_DRV))
                {
                    if (const std::optional<std::wstring> radeon = driver->ReadString(L"RadeonSoftwareVersion"))
                    {
                        adapter.m_strDriverVersion = util::ToUtf8(*radeon);
                    }
                    else if (const std::optional<std::wstring> version = driver->ReadString(L"DriverVersion"))
                    {
                        adapter.m_strDriverVersion = FormatDriverVersion(uVendorId, *version);
                    }
                }

                result = std::move(adapter);
            });

            return result;
        }

        EStatus QueryGpuScheduling(const LUID &rAdapterLuid)
        {
            D3DKMT_OPENADAPTERFROMLUID open = {};
            open.AdapterLuid = rAdapterLuid;
            if (!NT_SUCCESS(D3DKMTOpenAdapterFromLuid(&open)))
            {
                return EStatus::Unknown;
            }

            D3DKMT_WDDM_2_7_CAPS caps = {};
            D3DKMT_QUERYADAPTERINFO query = {};
            query.hAdapter = open.hAdapter;
            query.Type = KMTQAITYPE_WDDM_2_7_CAPS;
            query.pPrivateDriverData = &caps;
            query.PrivateDriverDataSize = sizeof(caps);
            const NTSTATUS nStatus = D3DKMTQueryAdapterInfo(&query);

            D3DKMT_CLOSEADAPTER close = {};
            close.hAdapter = open.hAdapter;
            D3DKMTCloseAdapter(&close);

            if (!NT_SUCCESS(nStatus) || caps.HwSchSupported == 0)
            {
                return EStatus::Unsupported;
            }

            return OnOff(caps.HwSchEnabled != 0);
        }

        std::optional<DXGI_ADAPTER_DESC1> FindMainAdapter()
        {
            Microsoft::WRL::ComPtr<IDXGIFactory1> cpFactory;
            if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&cpFactory))))
            {
                return std::nullopt;
            }

            // most dedicated memory = the dGPU on hybrid laptops
            std::optional<DXGI_ADAPTER_DESC1> best;
            Microsoft::WRL::ComPtr<IDXGIAdapter1> cpAdapter;
            for (UINT uIndex = 0; cpFactory->EnumAdapters1(uIndex, &cpAdapter) != DXGI_ERROR_NOT_FOUND; ++uIndex)
            {
                DXGI_ADAPTER_DESC1 desc = {};
                if (FAILED(cpAdapter->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0)
                {
                    continue;
                }

                if (!best || desc.DedicatedVideoMemory > best->DedicatedVideoMemory)
                {
                    best = desc;
                }
            }

            return best;
        }

        void AddAdapter(std::vector<CEntry> &rEntries)
        {
            const std::optional<DXGI_ADAPTER_DESC1> desc = FindMainAdapter();
            if (!desc)
            {
                return;
            }

            const std::optional<CDisplayAdapter> adapter = FindDisplayAdapter(desc->VendorId, desc->DeviceId);

            std::string strName = adapter && !adapter->m_strName.empty() ? adapter->m_strName :
                                                                            util::ToUtf8(desc->Description);
            if (desc->DedicatedVideoMemory > 0)
            {
                strName += " · " + FormatMemorySize(desc->DedicatedVideoMemory);
            }

            rEntries.push_back(MakeText("gpu", strName));

            if (adapter && !adapter->m_strDriverVersion.empty())
            {
                rEntries.push_back(MakeText("gpuDriver", adapter->m_strDriverVersion));
            }

            rEntries.push_back(MakeStatus("gpuScheduling", QueryGpuScheduling(desc->AdapterLuid)));
        }

        void AddPrimaryDisplay(std::vector<CEntry> &rEntries)
        {
            UINT32 uPathCount = 0;
            UINT32 uModeCount = 0;
            if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &uPathCount, &uModeCount) != ERROR_SUCCESS)
            {
                return;
            }

            std::vector<DISPLAYCONFIG_PATH_INFO> vPaths(uPathCount);
            std::vector<DISPLAYCONFIG_MODE_INFO> vModes(uModeCount);
            const LONG nStatus = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,
                                                    &uPathCount,
                                                    vPaths.data(),
                                                    &uModeCount,
                                                    vModes.data(),
                                                    nullptr);
            if (nStatus != ERROR_SUCCESS)
            {
                return;
            }

            for (UINT32 uPath = 0; uPath < uPathCount; ++uPath)
            {
                const DISPLAYCONFIG_PATH_INFO &rPath = vPaths[uPath];
                const UINT32 uModeIndex = rPath.sourceInfo.modeInfoIdx;
                if (uModeIndex >= uModeCount || vModes[uModeIndex].infoType != DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE)
                {
                    continue;
                }

                const DISPLAYCONFIG_SOURCE_MODE &rSource = vModes[uModeIndex].sourceMode;
                if (rSource.position.x != 0 || rSource.position.y != 0)
                {
                    continue;
                }

                std::string strValue = std::format("{}×{}", rSource.width, rSource.height);

                const DISPLAYCONFIG_RATIONAL &rRefresh = rPath.targetInfo.refreshRate;
                if (rRefresh.Denominator != 0)
                {
                    const double fHertz = static_cast<double>(rRefresh.Numerator) / rRefresh.Denominator;
                    strValue += std::format(" · {} Hz", std::lround(fHertz));
                }

                rEntries.push_back(MakeText("display", strValue));
                return;
            }
        }
    }

    void CollectGraphics(std::vector<CEntry> &rEntries)
    {
        AddAdapter(rEntries);
        AddPrimaryDisplay(rEntries);
    }
}
