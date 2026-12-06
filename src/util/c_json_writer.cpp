#include "util/c_json_writer.hpp"

#include <format>

namespace checker::util
{
    void CJsonWriter::BeginObject()
    {
        Push('{');
    }

    void CJsonWriter::EndObject()
    {
        Pop('}');
    }

    void CJsonWriter::BeginArray()
    {
        Push('[');
    }

    void CJsonWriter::EndArray()
    {
        Pop(']');
    }

    void CJsonWriter::Key(std::string_view key)
    {
        String(key);
        m_strBuffer += ':';
        m_bAfterKey = true;
    }

    void CJsonWriter::String(std::string_view value)
    {
        Separate();
        m_strBuffer += '"';

        for (const char cChar : value)
        {
            switch (cChar)
            {
            case '"':
                m_strBuffer += "\\\"";
                break;
            case '\\':
                m_strBuffer += "\\\\";
                break;
            case '\n':
                m_strBuffer += "\\n";
                break;
            case '\r':
                m_strBuffer += "\\r";
                break;
            case '\t':
                m_strBuffer += "\\t";
                break;
            default:
                if (static_cast<unsigned char>(cChar) < 0x20)
                {
                    m_strBuffer += std::format("\\u{:04x}", static_cast<unsigned char>(cChar));
                }
                else
                {
                    m_strBuffer += cChar;
                }
                break;
            }
        }

        m_strBuffer += '"';
    }

    void CJsonWriter::Number(double fValue)
    {
        Separate();
        m_strBuffer += std::format("{:.3f}", fValue);
    }

    void CJsonWriter::Separate()
    {
        if (m_bAfterKey)
        {
            m_bAfterKey = false;
            return;
        }

        if (m_vHasItems.empty())
        {
            return;
        }

        if (m_vHasItems.back())
        {
            m_strBuffer += ',';
        }

        m_vHasItems.back() = true;
    }

    void CJsonWriter::Push(char cOpen)
    {
        Separate();
        m_strBuffer += cOpen;
        m_vHasItems.push_back(false);
    }

    void CJsonWriter::Pop(char cClose)
    {
        m_vHasItems.pop_back();
        m_strBuffer += cClose;
    }
}
