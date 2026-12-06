#include "util/c_wmi_session.hpp"

#include <comdef.h>

#include <utility>

namespace checker::util
{
    namespace
    {
        constexpr long k_queryTimeoutMs = 5000;

        class CVariant
        {
        public:
            CVariant() noexcept
            {
                VariantInit(&m_value);
            }

            CVariant(const CVariant &) = delete;
            CVariant &operator=(const CVariant &) = delete;

            ~CVariant()
            {
                VariantClear(&m_value);
            }

            [[nodiscard]] VARIANT *Get() noexcept
            {
                return &m_value;
            }

        private:
            VARIANT m_value;
        };
    }

    CWmiObject::CWmiObject(Microsoft::WRL::ComPtr<IWbemClassObject> cpObject) noexcept :
        m_cpObject{std::move(cpObject)}
    {
    }

    std::optional<std::int32_t> CWmiObject::GetInt(const wchar_t *szName) const
    {
        CVariant value;
        if (FAILED(m_cpObject->Get(szName, 0, value.Get(), nullptr, nullptr)))
        {
            return std::nullopt;
        }

        if (value.Get()->vt != VT_I4)
        {
            return std::nullopt;
        }

        return value.Get()->lVal;
    }

    std::vector<std::int32_t> CWmiObject::GetIntArray(const wchar_t *szName) const
    {
        CVariant value;
        if (FAILED(m_cpObject->Get(szName, 0, value.Get(), nullptr, nullptr)))
        {
            return {};
        }

        if (value.Get()->vt != (VT_ARRAY | VT_I4) || value.Get()->parray == nullptr)
        {
            return {};
        }

        SAFEARRAY *pArray = value.Get()->parray;
        LONG nLower = 0;
        LONG nUpper = -1;
        SafeArrayGetLBound(pArray, 1, &nLower);
        SafeArrayGetUBound(pArray, 1, &nUpper);

        std::vector<std::int32_t> vValues;
        for (LONG nIndex = nLower; nIndex <= nUpper; ++nIndex)
        {
            LONG nElement = 0;
            if (SUCCEEDED(SafeArrayGetElement(pArray, &nIndex, &nElement)))
            {
                vValues.push_back(nElement);
            }
        }

        return vValues;
    }

    CWmiSession::CWmiSession(Microsoft::WRL::ComPtr<IWbemServices> cpServices) noexcept :
        m_cpServices{std::move(cpServices)}
    {
    }

    std::optional<CWmiSession> CWmiSession::Connect(const wchar_t *szNamespace)
    {
        Microsoft::WRL::ComPtr<IWbemLocator> cpLocator;
        if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&cpLocator))))
        {
            return std::nullopt;
        }

        Microsoft::WRL::ComPtr<IWbemServices> cpServices;
        const _bstr_t bstrNamespace{szNamespace};
        const HRESULT hrConnect = cpLocator->ConnectServer(bstrNamespace,
                                                           nullptr,
                                                           nullptr,
                                                           nullptr,
                                                           WBEM_FLAG_CONNECT_USE_MAX_WAIT,
                                                           nullptr,
                                                           nullptr,
                                                           &cpServices);
        if (FAILED(hrConnect))
        {
            return std::nullopt;
        }

        const HRESULT hrBlanket = CoSetProxyBlanket(cpServices.Get(),
                                                    RPC_C_AUTHN_WINNT,
                                                    RPC_C_AUTHZ_NONE,
                                                    nullptr,
                                                    RPC_C_AUTHN_LEVEL_CALL,
                                                    RPC_C_IMP_LEVEL_IMPERSONATE,
                                                    nullptr,
                                                    EOAC_NONE);
        if (FAILED(hrBlanket))
        {
            return std::nullopt;
        }

        return CWmiSession{std::move(cpServices)};
    }

    std::optional<std::vector<CWmiObject>> CWmiSession::Query(const wchar_t *szQuery) const
    {
        Microsoft::WRL::ComPtr<IEnumWbemClassObject> cpEnumerator;
        const _bstr_t bstrLanguage{L"WQL"};
        const _bstr_t bstrQuery{szQuery};
        const HRESULT hrQuery = m_cpServices->ExecQuery(bstrLanguage,
                                                        bstrQuery,
                                                        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                                                        nullptr,
                                                        &cpEnumerator);
        if (FAILED(hrQuery))
        {
            return std::nullopt;
        }

        std::vector<CWmiObject> vObjects;
        for (;;)
        {
            Microsoft::WRL::ComPtr<IWbemClassObject> cpObject;
            ULONG uReturned = 0;
            const HRESULT hrNext = cpEnumerator->Next(k_queryTimeoutMs, 1, &cpObject, &uReturned);
            if (hrNext == WBEM_S_TIMEDOUT || FAILED(hrNext))
            {
                return std::nullopt;
            }

            if (hrNext != WBEM_S_NO_ERROR || uReturned == 0)
            {
                break;
            }

            vObjects.emplace_back(std::move(cpObject));
        }

        return vObjects;
    }
}
