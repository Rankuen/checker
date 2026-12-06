#include "scan/overview/security_info.hpp"

#include <Windows.h>
#include <winternl.h>
#include <intrin.h>
#include <iwscapi.h>
#include <netfw.h>
#include <propvarutil.h>
#include <ShlObj.h>
#include <tbs.h>
#include <wscapi.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "util/c_registry_key.hpp"
#include "util/c_unique_resource.hpp"
#include "util/c_wmi_session.hpp"
#include "util/text.hpp"
#include "util/windows_info.hpp"

namespace checker::scan
{
    namespace
    {
        constexpr const wchar_t *k_secureBootKey = L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State";
        constexpr const wchar_t *k_codeIntegrityConfigKey = L"SYSTEM\\CurrentControlSet\\Control\\CI\\Config";
        constexpr const wchar_t *k_codeIntegrityPolicyKey = L"SYSTEM\\CurrentControlSet\\Control\\CI\\Policy";
        constexpr const wchar_t *k_systemPolicyKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System";
        constexpr const wchar_t *k_terminalServerKey = L"SYSTEM\\CurrentControlSet\\Control\\Terminal Server";
        constexpr const wchar_t *k_terminalServicesPolicyKey =
            L"SOFTWARE\\Policies\\Microsoft\\Windows NT\\Terminal Services";
        constexpr const wchar_t *k_lsaKey = L"SYSTEM\\CurrentControlSet\\Control\\Lsa";
        constexpr const wchar_t *k_deviceGuardNamespace = L"ROOT\\Microsoft\\Windows\\DeviceGuard";
        constexpr const wchar_t *k_deviceGuardQuery = L"SELECT * FROM Win32_DeviceGuard";

        // ntddk.h, CODEINTEGRITY_OPTION_*
        constexpr ULONG k_codeIntegrityTestSign = 0x02;
        constexpr ULONG k_codeIntegrityDebugMode = 0x80;
        constexpr ULONG k_codeIntegrityHvci = 0x400;

        constexpr auto k_kernelDebuggerInformation = static_cast<SYSTEM_INFORMATION_CLASS>(35);
        constexpr auto k_dmaGuardPolicyInformation = static_cast<SYSTEM_INFORMATION_CLASS>(202);

        // Win32_DeviceGuard
        constexpr std::int32_t k_vbsNotRunning = 1;
        constexpr std::int32_t k_vbsRunning = 2;
        constexpr std::int32_t k_serviceCredentialGuard = 1;
        constexpr std::int32_t k_serviceHvci = 2;

        constexpr DWORD k_smartAppControlOn = 1;
        constexpr DWORD k_smartAppControlEvaluation = 2;

        constexpr int k_cpuidFeatures = 1;
        constexpr int k_cpuidHypervisorVendor = 0x40000000;
        constexpr int k_cpuidHypervisorFeatures = 0x40000003;
        constexpr int k_hypervisorPresentBit = 31;
        // TLFS: CreatePartitions (ebx bit 0 of 40000003h) is only held by the root partition
        constexpr int k_createPartitionsBit = 0;

        enum class ERegister
        {
            Eax,
            Ebx,
            Ecx,
            Edx,
        };

        // System.Volume.BitLockerProtection
        enum class EBitLockerProtection : LONG
        {
            On = 1,
            Off = 2,
            Encrypting = 3,
            Decrypting = 4,
            Suspended = 5,
            Locked = 6,
            WaitingForActivation = 8,
        };

        // layout of SYSTEM_KERNEL_DEBUGGER_INFORMATION
        struct CKernelDebuggerInformation
        {
            BOOLEAN m_bEnabled;
            BOOLEAN m_bNotPresent;
        };

        // layout of SYSTEM_DMA_GUARD_POLICY_INFORMATION
        struct CDmaGuardPolicyInformation
        {
            BOOLEAN m_bEnabled;
        };

        struct CHypervisorName
        {
            std::string_view m_vendor;
            std::string_view m_name;
        };

        constexpr std::array k_hypervisors = {
            CHypervisorName{"Microsoft Hv", "Hyper-V"},
            CHypervisorName{"VMwareVMware", "VMware"},
            CHypervisorName{"KVMKVMKVM", "KVM"},
            CHypervisorName{"VBoxVBoxVBox", "VirtualBox"},
            CHypervisorName{"XenVMMXenVMM", "Xen"},
            CHypervisorName{"TCGTCGTCGTCG", "QEMU"},
            CHypervisorName{"prl hyperv", "Parallels"},
            CHypervisorName{" lrpepyh  vr", "Parallels"},
            CHypervisorName{"bhyve bhyve ", "bhyve"},
            CHypervisorName{"ACRNACRNACRN", "ACRN"},
        };

        struct CHypervisorInfo
        {
            std::string m_strName;
            bool m_bRootPartition = false;
        };

        struct CFirewallProduct
        {
            std::string m_strName;
            EStatus m_eStatus = EStatus::Off;
        };

        std::uint32_t ReadRegister(const std::array<int, 4> &rRegisters, ERegister eRegister)
        {
            return static_cast<std::uint32_t>(rRegisters[static_cast<std::size_t>(eRegister)]);
        }

        bool HasBit(std::uint32_t uValue, int nBit)
        {
            return (uValue & (1u << nBit)) != 0;
        }

        ULONG ReadCodeIntegrityOptions()
        {
            SYSTEM_CODEINTEGRITY_INFORMATION info = {};
            info.Length = sizeof(info);
            if (!NT_SUCCESS(NtQuerySystemInformation(SystemCodeIntegrityInformation, &info, sizeof(info), nullptr)))
            {
                return 0;
            }

            return info.CodeIntegrityOptions;
        }

        bool IsKernelDebuggerEnabled()
        {
            CKernelDebuggerInformation info = {};
            if (!NT_SUCCESS(NtQuerySystemInformation(k_kernelDebuggerInformation, &info, sizeof(info), nullptr)))
            {
                return false;
            }

            return info.m_bEnabled != FALSE;
        }

        std::optional<CHypervisorInfo> DetectHypervisor()
        {
            std::array<int, 4> aRegisters = {};
            __cpuid(aRegisters.data(), k_cpuidFeatures);
            if (!HasBit(ReadRegister(aRegisters, ERegister::Ecx), k_hypervisorPresentBit))
            {
                return std::nullopt;
            }

            __cpuid(aRegisters.data(), k_cpuidHypervisorVendor);
            constexpr std::size_t k_vendorBytes = 3 * sizeof(int);
            std::array<char, k_vendorBytes + 1> aVendor = {};
            std::memcpy(aVendor.data(), &aRegisters[static_cast<std::size_t>(ERegister::Ebx)], k_vendorBytes);
            const std::string_view vendor{aVendor.data()};

            CHypervisorInfo info{std::string{vendor}, false};
            const auto itMatch = std::ranges::find_if(k_hypervisors, [vendor](const CHypervisorName &rHypervisor)
            {
                return vendor.starts_with(rHypervisor.m_vendor);
            });
            if (itMatch != k_hypervisors.end())
            {
                info.m_strName = itMatch->m_name;
            }

            if (vendor.starts_with(k_hypervisors.front().m_vendor))
            {
                __cpuid(aRegisters.data(), k_cpuidHypervisorFeatures);
                info.m_bRootPartition = HasBit(ReadRegister(aRegisters, ERegister::Ebx), k_createPartitionsBit);
            }

            return info;
        }

        void AddSecureBoot(std::vector<CEntry> &rEntries)
        {
            FIRMWARE_TYPE eFirmware = FirmwareTypeUnknown;
            if (GetFirmwareType(&eFirmware) != FALSE && eFirmware == FirmwareTypeBios)
            {
                rEntries.push_back(MakeStatus("secureBoot", EStatus::Unsupported));
                return;
            }

            const std::optional<DWORD> enabled = util::ReadRegistryDword(HKEY_LOCAL_MACHINE,
                                                                         k_secureBootKey,
                                                                         L"UEFISecureBootEnabled");
            rEntries.push_back(MakeStatus("secureBoot", OnOff(enabled.value_or(0) != 0)));
        }

        void AddTpm(std::vector<CEntry> &rEntries)
        {
            TPM_DEVICE_INFO info = {};
            const TBS_RESULT uResult = Tbsi_GetDeviceInfo(sizeof(info), &info);
            if (uResult == static_cast<TBS_RESULT>(TBS_E_TPM_NOT_FOUND))
            {
                rEntries.push_back(MakeStatus("tpm", EStatus::Off));
                return;
            }

            if (uResult != TBS_SUCCESS)
            {
                rEntries.push_back(MakeStatus("tpm", EStatus::Unknown));
                return;
            }

            const std::string strVersion = info.tpmVersion == TPM_VERSION_20 ? "2.0" :
                                           info.tpmVersion == TPM_VERSION_12 ? "1.2" :
                                           "";
            rEntries.push_back(MakeStatus("tpm", EStatus::On, strVersion));
        }

        void AddVirtualization(std::vector<CEntry> &rEntries, const std::optional<CHypervisorInfo> &rHypervisor)
        {
            // the Hyper-V root partition hides VT-x from the firmware flag
            const bool bFirmwareEnabled = IsProcessorFeaturePresent(PF_VIRT_FIRMWARE_ENABLED) != FALSE;
            const bool bRootPartition = rHypervisor.has_value() && rHypervisor->m_bRootPartition;
            rEntries.push_back(MakeStatus("virtualization", OnOff(bFirmwareEnabled || bRootPartition)));

            if (rHypervisor)
            {
                rEntries.push_back(MakeStatus("hypervisor", EStatus::On, rHypervisor->m_strName));
            }
            else
            {
                rEntries.push_back(MakeStatus("hypervisor", EStatus::Off));
            }
        }

        void AddDeviceGuard(std::vector<CEntry> &rEntries, ULONG uCodeIntegrity)
        {
            std::optional<std::int32_t> vbsStatus;
            std::vector<std::int32_t> vRunning;

            if (const std::optional<util::CWmiSession> session = util::CWmiSession::Connect(k_deviceGuardNamespace))
            {
                const std::optional<std::vector<util::CWmiObject>> objects = session->Query(k_deviceGuardQuery);
                if (objects && !objects->empty())
                {
                    vbsStatus = objects->front().GetInt(L"VirtualizationBasedSecurityStatus");
                    vRunning = objects->front().GetIntArray(L"SecurityServicesRunning");
                }
            }

            const bool bHvciFlag = (uCodeIntegrity & k_codeIntegrityHvci) != 0;
            if (!vbsStatus)
            {
                rEntries.push_back(MakeStatus("vbs", EStatus::Unknown));
                rEntries.push_back(MakeStatus("hvci", bHvciFlag ? EStatus::On : EStatus::Unknown));
                rEntries.push_back(MakeStatus("credentialGuard", EStatus::Unknown));
                return;
            }

            const auto isRunning = [&vRunning](std::int32_t nService)
            {
                return std::ranges::find(vRunning, nService) != vRunning.end();
            };

            const EStatus eVbs = vbsStatus == k_vbsRunning ? EStatus::On :
                                 vbsStatus == k_vbsNotRunning ? EStatus::NotRunning :
                                 EStatus::Off;
            rEntries.push_back(MakeStatus("vbs", eVbs));
            rEntries.push_back(MakeStatus("hvci", OnOff(isRunning(k_serviceHvci) || bHvciFlag)));
            rEntries.push_back(MakeStatus("credentialGuard", OnOff(isRunning(k_serviceCredentialGuard))));
        }

        void AddCodeIntegrity(std::vector<CEntry> &rEntries, ULONG uCodeIntegrity)
        {
            rEntries.push_back(MakeStatus("testSigning", OnOff((uCodeIntegrity & k_codeIntegrityTestSign) != 0)));

            const bool bDebugging = IsKernelDebuggerEnabled() || (uCodeIntegrity & k_codeIntegrityDebugMode) != 0;
            rEntries.push_back(MakeStatus("kernelDebug", OnOff(bDebugging)));

            const int nBuild = util::GetWindowsBuild();
            const std::optional<DWORD> smartAppControl = util::ReadRegistryDword(HKEY_LOCAL_MACHINE,
                                                                                 k_codeIntegrityPolicyKey,
                                                                                 L"VerifiedAndReputablePolicyState");

            // HVCI and Smart App Control enforce it regardless of the switch
            const bool bHvci = (uCodeIntegrity & k_codeIntegrityHvci) != 0;
            const bool bSmartAppControl = smartAppControl == k_smartAppControlOn;
            const std::optional<DWORD> blocklist = util::ReadRegistryDword(HKEY_LOCAL_MACHINE,
                                                                           k_codeIntegrityConfigKey,
                                                                           L"VulnerableDriverBlocklistEnable");
            const bool bBlocklistSwitch = blocklist ? *blocklist != 0 : nBuild >= util::k_windows11Version22H2Build;
            rEntries.push_back(MakeStatus("driverBlocklist", OnOff(bBlocklistSwitch || bHvci || bSmartAppControl)));

            if (nBuild < util::k_windows11Version22H2Build)
            {
                rEntries.push_back(MakeStatus("smartAppControl", EStatus::Unsupported));
                return;
            }

            const EStatus eSmartAppControl = smartAppControl == k_smartAppControlOn ? EStatus::On :
                                             smartAppControl == k_smartAppControlEvaluation ? EStatus::Evaluation :
                                             EStatus::Off;
            rEntries.push_back(MakeStatus("smartAppControl", eSmartAppControl));
        }

        void AddKernelDmaProtection(std::vector<CEntry> &rEntries)
        {
            CDmaGuardPolicyInformation info = {};
            if (!NT_SUCCESS(NtQuerySystemInformation(k_dmaGuardPolicyInformation, &info, sizeof(info), nullptr)))
            {
                rEntries.push_back(MakeStatus("kernelDma", EStatus::Unsupported));
                return;
            }

            rEntries.push_back(MakeStatus("kernelDma", OnOff(info.m_bEnabled != FALSE)));
        }

        void AddLsaProtection(std::vector<CEntry> &rEntries, const CSoftwareInventory &rInventory)
        {
            if (const std::optional<DWORD> lsassId = rInventory.FindProcessId(L"lsass.exe"))
            {
                const util::CUniqueHandle hProcess{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, *lsassId)};
                PROCESS_PROTECTION_LEVEL_INFORMATION protection = {};
                if (hProcess.IsValid() &&
                    GetProcessInformation(hProcess.Get(),
                                          ProcessProtectionLevelInfo,
                                          &protection,
                                          sizeof(protection)) != FALSE)
                {
                    rEntries.push_back(MakeStatus("lsaProtection",
                                                  OnOff(protection.ProtectionLevel != PROTECTION_LEVEL_NONE)));
                    return;
                }
            }

            const std::optional<DWORD> runAsPpl = util::ReadRegistryDword(HKEY_LOCAL_MACHINE, k_lsaKey, L"RunAsPPL");
            rEntries.push_back(MakeStatus("lsaProtection", runAsPpl ? OnOff(*runAsPpl != 0) : EStatus::Unknown));
        }

        void AddUac(std::vector<CEntry> &rEntries)
        {
            constexpr DWORD k_elevateWithoutPrompting = 0;

            const std::optional<util::CRegistryKey> policy = util::CRegistryKey::Open(HKEY_LOCAL_MACHINE,
                                                                                      k_systemPolicyKey);
            const bool bEnabled = !policy || policy->ReadDword(L"EnableLUA").value_or(1) != 0;
            if (!bEnabled)
            {
                rEntries.push_back(MakeStatus("uac", EStatus::Off));
                return;
            }

            const bool bSilent = policy->ReadDword(L"ConsentPromptBehaviorAdmin") == k_elevateWithoutPrompting;
            rEntries.push_back(MakeStatus("uac", bSilent ? EStatus::NoPrompt : EStatus::On));
        }

        std::optional<CFirewallProduct> FindRegisteredFirewall()
        {
            Microsoft::WRL::ComPtr<IWSCProductList> cpProducts;
            const HRESULT hrCreate = CoCreateInstance(__uuidof(WSCProductList),
                                                      nullptr,
                                                      CLSCTX_INPROC_SERVER,
                                                      IID_PPV_ARGS(&cpProducts));
            if (FAILED(hrCreate) || FAILED(cpProducts->Initialize(WSC_SECURITY_PROVIDER_FIREWALL)))
            {
                return std::nullopt;
            }

            LONG nCount = 0;
            cpProducts->get_Count(&nCount);

            std::optional<CFirewallProduct> fallback;
            for (LONG nIndex = 0; nIndex < nCount; ++nIndex)
            {
                Microsoft::WRL::ComPtr<IWscProduct> cpProduct;
                if (FAILED(cpProducts->get_Item(static_cast<ULONG>(nIndex), &cpProduct)))
                {
                    continue;
                }

                WSC_SECURITY_PRODUCT_STATE eState = WSC_SECURITY_PRODUCT_STATE_OFF;
                BSTR bstrName = nullptr;
                cpProduct->get_ProductState(&eState);
                cpProduct->get_ProductName(&bstrName);

                const std::string strName = bstrName != nullptr ? util::ToUtf8(bstrName) : "";
                SysFreeString(bstrName);

                if (strName.empty())
                {
                    continue;
                }

                switch (eState)
                {
                case WSC_SECURITY_PRODUCT_STATE_ON:
                    return CFirewallProduct{strName, EStatus::On};
                case WSC_SECURITY_PRODUCT_STATE_SNOOZED:
                    fallback = CFirewallProduct{strName, EStatus::Suspended};
                    break;
                case WSC_SECURITY_PRODUCT_STATE_EXPIRED:
                    fallback = CFirewallProduct{strName, EStatus::Expired};
                    break;
                default:
                    break;
                }
            }

            return fallback;
        }

        bool IsWindowsFirewallEnabled()
        {
            Microsoft::WRL::ComPtr<INetFwPolicy2> cpPolicy;
            const HRESULT hrCreate = CoCreateInstance(__uuidof(NetFwPolicy2),
                                                      nullptr,
                                                      CLSCTX_INPROC_SERVER,
                                                      IID_PPV_ARGS(&cpPolicy));
            if (FAILED(hrCreate))
            {
                return false;
            }

            long nProfiles = 0;
            if (FAILED(cpPolicy->get_CurrentProfileTypes(&nProfiles)) || nProfiles == 0)
            {
                return false;
            }

            constexpr std::array k_profiles = {NET_FW_PROFILE2_DOMAIN, NET_FW_PROFILE2_PRIVATE, NET_FW_PROFILE2_PUBLIC};
            for (const NET_FW_PROFILE_TYPE2 eProfile : k_profiles)
            {
                if ((nProfiles & eProfile) == 0)
                {
                    continue;
                }

                VARIANT_BOOL bEnabled = VARIANT_FALSE;
                if (FAILED(cpPolicy->get_FirewallEnabled(eProfile, &bEnabled)) || bEnabled == VARIANT_FALSE)
                {
                    return false;
                }
            }

            return true;
        }

        void AddFirewall(std::vector<CEntry> &rEntries)
        {
            const std::optional<CFirewallProduct> product = FindRegisteredFirewall();
            if (product && product->m_eStatus == EStatus::On)
            {
                rEntries.push_back(MakeStatus("firewall", EStatus::On, product->m_strName));
                return;
            }

            if (IsWindowsFirewallEnabled())
            {
                rEntries.push_back(MakeStatus("firewall", EStatus::On));
                return;
            }

            if (product)
            {
                rEntries.push_back(MakeStatus("firewall", product->m_eStatus, product->m_strName));
                return;
            }

            rEntries.push_back(MakeStatus("firewall", EStatus::Off));
        }

        void AddRemoteDesktop(std::vector<CEntry> &rEntries)
        {
            // group policy overrides the settings toggle
            std::optional<DWORD> denied = util::ReadRegistryDword(HKEY_LOCAL_MACHINE,
                                                                  k_terminalServicesPolicyKey,
                                                                  L"fDenyTSConnections");
            if (!denied)
            {
                denied = util::ReadRegistryDword(HKEY_LOCAL_MACHINE, k_terminalServerKey, L"fDenyTSConnections");
            }

            rEntries.push_back(MakeStatus("remoteDesktop", OnOff(denied.value_or(1) == 0)));
        }

        EStatus ToBitLockerStatus(LONG nProtection)
        {
            switch (static_cast<EBitLockerProtection>(nProtection))
            {
            case EBitLockerProtection::On:
                [[fallthrough]];
            case EBitLockerProtection::Locked:
                return EStatus::On;
            case EBitLockerProtection::Off:
                return EStatus::Off;
            case EBitLockerProtection::Encrypting:
                return EStatus::Encrypting;
            case EBitLockerProtection::Decrypting:
                return EStatus::Decrypting;
            case EBitLockerProtection::Suspended:
                return EStatus::Suspended;
            case EBitLockerProtection::WaitingForActivation:
                return EStatus::Waiting;
            default:
                return EStatus::Unsupported;
            }
        }

        void AddBitLocker(std::vector<CEntry> &rEntries)
        {
            const std::wstring wstrRoot = util::GetSystemDriveRoot();

            Microsoft::WRL::ComPtr<IPropertyStore> cpStore;
            PROPERTYKEY key = {};
            const bool bReadable = !wstrRoot.empty() &&
                                   SUCCEEDED(SHGetPropertyStoreFromParsingName(wstrRoot.c_str(),
                                                                               nullptr,
                                                                               GPS_DEFAULT,
                                                                               IID_PPV_ARGS(&cpStore))) &&
                                   SUCCEEDED(PSGetPropertyKeyFromName(L"System.Volume.BitLockerProtection", &key));
            if (!bReadable)
            {
                rEntries.push_back(MakeStatus("bitlocker", EStatus::Unsupported));
                return;
            }

            PROPVARIANT value;
            PropVariantInit(&value);
            cpStore->GetValue(key, &value);
            const LONG nProtection = PropVariantToInt32WithDefault(value, 0);
            PropVariantClear(&value);

            rEntries.push_back(MakeStatus("bitlocker", ToBitLockerStatus(nProtection)));
        }
    }

    CSection CollectSecurity(const CSoftwareInventory &rInventory)
    {
        const ULONG uCodeIntegrity = ReadCodeIntegrityOptions();
        const std::optional<CHypervisorInfo> hypervisor = DetectHypervisor();

        CSection section{"security", {}};
        AddSecureBoot(section.m_vEntries);
        AddTpm(section.m_vEntries);
        AddVirtualization(section.m_vEntries, hypervisor);
        AddDeviceGuard(section.m_vEntries, uCodeIntegrity);
        AddCodeIntegrity(section.m_vEntries, uCodeIntegrity);
        AddKernelDmaProtection(section.m_vEntries);
        AddLsaProtection(section.m_vEntries, rInventory);
        AddUac(section.m_vEntries);
        AddFirewall(section.m_vEntries);
        AddRemoteDesktop(section.m_vEntries);
        AddBitLocker(section.m_vEntries);
        return section;
    }
}
