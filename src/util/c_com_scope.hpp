#pragma once
#ifndef CHECKER_UTIL_C_COM_SCOPE_HPP
#define CHECKER_UTIL_C_COM_SCOPE_HPP

#include <Windows.h>
#include <objbase.h>

namespace checker::util
{
    class CComScope
    {
    public:
        explicit CComScope(DWORD uModel = COINIT_MULTITHREADED) noexcept :
            m_bOwned{SUCCEEDED(CoInitializeEx(nullptr, uModel))}
        {
        }

        CComScope(const CComScope &) = delete;
        CComScope &operator=(const CComScope &) = delete;

        ~CComScope()
        {
            if (m_bOwned)
            {
                CoUninitialize();
            }
        }

    private:
        bool m_bOwned = false;
    };
}

#endif
