#pragma once
#ifndef CHECKER_UTIL_C_UNIQUE_RESOURCE_HPP
#define CHECKER_UTIL_C_UNIQUE_RESOURCE_HPP

#include <Windows.h>
#include <SetupAPI.h>
#include <ncrypt.h>

#include <concepts>
#include <utility>

namespace checker::util
{
    template<typename Traits>
    concept ResourceTraits = requires(typename Traits::Handle handle)
    {
        { Traits::Invalid() } -> std::same_as<typename Traits::Handle>;
        { Traits::IsValid(handle) } -> std::same_as<bool>;
        Traits::Close(handle);
    };

    template<ResourceTraits Traits>
    class CUniqueResource
    {
    public:
        using Handle = typename Traits::Handle;

        CUniqueResource() noexcept = default;

        explicit CUniqueResource(Handle handle) noexcept :
            m_handle{handle}
        {
        }

        CUniqueResource(const CUniqueResource &) = delete;
        CUniqueResource &operator=(const CUniqueResource &) = delete;

        CUniqueResource(CUniqueResource &&rOther) noexcept :
            m_handle{std::exchange(rOther.m_handle, Traits::Invalid())}
        {
        }

        CUniqueResource &operator=(CUniqueResource &&rOther) noexcept
        {
            if (this != &rOther)
            {
                Reset(std::exchange(rOther.m_handle, Traits::Invalid()));
            }

            return *this;
        }

        ~CUniqueResource()
        {
            Reset();
        }

        [[nodiscard]] Handle Get() const noexcept
        {
            return m_handle;
        }

        [[nodiscard]] bool IsValid() const noexcept
        {
            return Traits::IsValid(m_handle);
        }

        void Reset(Handle handle = Traits::Invalid()) noexcept
        {
            if (IsValid())
            {
                Traits::Close(m_handle);
            }

            m_handle = handle;
        }

    private:
        Handle m_handle = Traits::Invalid();
    };

    struct CKernelHandleTraits
    {
        using Handle = HANDLE;

        static HANDLE Invalid() noexcept
        {
            return INVALID_HANDLE_VALUE;
        }

        static bool IsValid(HANDLE hHandle) noexcept
        {
            return hHandle != nullptr && hHandle != INVALID_HANDLE_VALUE;
        }

        static void Close(HANDLE hHandle) noexcept
        {
            CloseHandle(hHandle);
        }
    };

    struct CServiceHandleTraits
    {
        using Handle = SC_HANDLE;

        static SC_HANDLE Invalid() noexcept
        {
            return nullptr;
        }

        static bool IsValid(SC_HANDLE hHandle) noexcept
        {
            return hHandle != nullptr;
        }

        static void Close(SC_HANDLE hHandle) noexcept
        {
            CloseServiceHandle(hHandle);
        }
    };

    struct CDeviceInfoSetTraits
    {
        using Handle = HDEVINFO;

        static HDEVINFO Invalid() noexcept
        {
            return INVALID_HANDLE_VALUE;
        }

        static bool IsValid(HDEVINFO hSet) noexcept
        {
            return hSet != INVALID_HANDLE_VALUE;
        }

        static void Close(HDEVINFO hSet) noexcept
        {
            SetupDiDestroyDeviceInfoList(hSet);
        }
    };

    struct CNcryptHandleTraits
    {
        using Handle = NCRYPT_HANDLE;

        static NCRYPT_HANDLE Invalid() noexcept
        {
            return 0;
        }

        static bool IsValid(NCRYPT_HANDLE hObject) noexcept
        {
            return hObject != 0;
        }

        static void Close(NCRYPT_HANDLE hObject) noexcept
        {
            NCryptFreeObject(hObject);
        }
    };

    using CUniqueHandle = CUniqueResource<CKernelHandleTraits>;
    using CUniqueServiceHandle = CUniqueResource<CServiceHandleTraits>;
    using CUniqueDeviceInfoSet = CUniqueResource<CDeviceInfoSetTraits>;
    using CUniqueNcryptHandle = CUniqueResource<CNcryptHandleTraits>;
}

#endif
