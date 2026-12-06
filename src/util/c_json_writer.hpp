#pragma once
#ifndef CHECKER_UTIL_C_JSON_WRITER_HPP
#define CHECKER_UTIL_C_JSON_WRITER_HPP

#include <string>
#include <string_view>
#include <vector>

namespace checker::util
{
    class CJsonWriter
    {
    public:
        void BeginObject();
        void EndObject();
        void BeginArray();
        void EndArray();

        void Key(std::string_view key);
        void String(std::string_view value);
        void Number(double fValue);

        [[nodiscard]] const std::string &GetBuffer() const noexcept
        {
            return m_strBuffer;
        }

    private:
        void Separate();
        void Push(char cOpen);
        void Pop(char cClose);

        std::string m_strBuffer;
        std::vector<bool> m_vHasItems;
        bool m_bAfterKey = false;
    };
}

#endif
