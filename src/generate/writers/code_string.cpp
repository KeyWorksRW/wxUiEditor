/////////////////////////////////////////////////////////////////////////////
// Purpose:   String and quote handling for code generation
// Author:    Ralph Walden
// Copyright: Copyright (c) 2022-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-29-2026]

#include <algorithm>

#include "code.h"

#include "project_handler.h"             // ProjectHandler class
#include "wxue_namespace/wxue_string.h"  // wxue::is_whitespace

using namespace code;

Code& Code::as_string(PropName prop_name)
{
    if (prop_name == prop_id)
    {
        if (is_typescript() || is_julia() || is_fortran() || is_go() || is_luajit())
        {
            // A node can carry an explicit numeric assignment (id="NAME=number"). The generated
            // form has no table emitting the sample's constants, so TypeScript, Julia, Fortran,
            // Go and LuaJIT use the number.
            const std::string raw_id(m_node->as_string(prop_id));
            if (const auto equal_pos = raw_id.find('='); equal_pos != std::string::npos)
            {
                std::string_view numeric(raw_id);
                numeric.remove_prefix(equal_pos + 1);
                while (!numeric.empty() && wxue::is_whitespace(numeric.front()))
                {
                    numeric.remove_prefix(1);
                }
                while (!numeric.empty() && wxue::is_whitespace(numeric.back()))
                {
                    numeric.remove_suffix(1);
                }
                const bool is_numeric =
                    !numeric.empty() && std::ranges::all_of(numeric,
                                                            [](char character)
                                                            {
                                                                return character >= '0' &&
                                                                       character <= '9';
                                                            });
                if (is_numeric)
                {
                    CheckLineLength(numeric.size());
                    *this += numeric;
                    return *this;
                }
            }
        }

        wxue::string result = m_node->get_PropId();
        CheckLineLength(result.size());

        // For Ruby, if it doesn't start with 'wx' then assume it is a global with a '$' prefix
        if (is_ruby() && !result.is_sameprefix("wx"))
        {
            *this << '$' << result;
            return *this;
        }
        if (is_fortran())
        {
            // kwxFortran exports every constant as a zero-argument function with the `wx` prefix
            // (wxID_ANY(), wxEXPAND()). m_language_wxPrefix is "wx_" (the module/type prefix), so
            // the generic Replace() below would spell wx_ID_ANY(), which the binding does not
            // declare.
            CheckLineLength(result.size() + 2);
            *this << result << "()";
            return *this;
        }
        if (!is_cpp())
        {
            std::ignore = result.Replace("wx", m_language_wxPrefix);
            if (is_julia())
            {
                // Every kwxJulia constant is a zero-argument function in the KwxFFI submodule.
                result += "()";
            }
        }
        *this += result;
        return *this;
    }

    return Add(m_node->as_string(prop_name));
}

Code& Code::QuotedString(GenEnum::PropName prop_name)
{
    if (!m_node->HasValue(prop_name))
    {
        if (is_cpp())
        {
            CheckLineLength(sizeof("wxEmptyString"));
            *this += "wxEmptyString";
        }
        else if (is_ruby())
        {
            *this += "''";
        }
        else
        {
            *this += "\"\"";
        }
        return *this;
    }

    // A window name is an internal identifier, not user-visible text, so it must never be wrapped
    // in a translation function. Translating it would make GetName() and FindWindowByName()
    // locale-dependent. See issue #1876.
    if (prop_name == prop_window_name)
    {
        return AddQuotedText(m_node->as_string(prop_name), false);
    }

    return QuotedString(m_node->as_string(prop_name));
}

void Code::ProcessEscapedChar(char char_val, bool& has_escape)
{
    if (is_fortran())
    {
        // Fortran has no backslash escape sequences: a quote inside a literal is doubled, and a
        // control character is composed with achar() by AddQuotedText(). Nothing here sets
        // has_escape, which only the Ruby quote closing reads.
        if (char_val == '"')
        {
            *this += "\"\"";
            return;
        }
        if (char_val == '\t' || char_val == '\n' || char_val == '\r')
        {
            return;
        }
        *this += char_val;
        return;
    }

    switch (char_val)
    {
        case '"':
            *this += "\\\"";
            has_escape = true;
            break;

        case '\'':
            *this += "\\'";
            has_escape = true;
            break;

        case '\\':
            *this += "\\\\";
            has_escape = true;
            break;

        case '\t':
            *this += "\\t";
            has_escape = true;
            break;

        case '\n':
            *this += "\\n";
            has_escape = true;
            break;

        case '\r':
            *this += "\\r";
            has_escape = true;
            break;

        default:
            *this += char_val;
            break;
    }
}

[[nodiscard]] bool Code::HasUtf8Char(wxue::string_view text)
{
    return std::ranges::any_of(text,
                               [](auto iter)
                               {
                                   return iter < 0;
                               });
}

void Code::AddQuoteClosing(bool has_escape, size_t begin_quote, bool has_utf_char)
{
    if (is_ruby() && has_escape)
    {
        at(begin_quote) = '"';
        *this += '"';
        return;
    }

    if (is_ruby())
    {
        *this += '\'';
    }
    else
    {
        *this += '"';
    }

    if (has_utf_char)
    {
        *this += ')';
    }
}

Code& Code::QuotedString(wxue::string_view text)
{
    return AddQuotedText(text, true);
}

Code& Code::AddQuotedText(wxue::string_view text, bool translate)
{
    const size_t cur_pos = this->size();

    if (is_fortran())
    {
        // Fortran string literals have no escape sequences, so a tab/newline/CR is composed as
        // concatenation with achar(): "line one" // achar(10) // "line two". Each run of other
        // characters stays one literal, with any quote doubled by ProcessEscapedChar().
        std::string segment;
        bool has_segment = false;
        for (const char char_val: text)
        {
            if (char_val == '\t' || char_val == '\n' || char_val == '\r')
            {
                if (has_segment)
                {
                    *this += '"' + segment + '"';
                    *this += " // ";
                    segment.clear();
                    has_segment = false;
                }
                const int code_point = (char_val == '\t') ? 9 : ((char_val == '\n') ? 10 : 13);
                *this += "achar(" + std::to_string(code_point) + ") // ";
                continue;
            }
            if (char_val == '"')
            {
                segment += "\"\"";
            }
            else
            {
                segment += char_val;
            }
            has_segment = true;
        }
        if (has_segment)
        {
            *this += '"' + segment + '"';
        }
        else if (text.empty())
        {
            *this += "\"\"";
        }
        else
        {
            // The text ended with a control character, so the trailing ` // ` would dangle.
            resize(size() - 4);
        }

        if (m_auto_break && size() > m_break_at)
        {
            InsertLineBreak(cur_pos);
        }

        return *this;
    }

    // Only C++, Python and Ruby have a runtime translation wrapper. FFI languages have no
    // equivalent, so the raw quoted string is emitted instead.
    const bool supports_translation = is_cpp() || is_python() || is_ruby();
    const bool internationalize = translate && supports_translation &&
                                  Project.as_bool(prop_internationalize) && wxue::has_alpha(text);
    const bool has_utf_char = is_cpp() && HasUtf8Char(text);
    if (internationalize)
    {
        if (is_cpp())
        {
            // wxWidgets 3.3's _() only accepts a string literal, so a string that also needs
            // wxString::FromUTF8() must be translated with wxGetTranslation() instead.
            if (has_utf_char)
            {
                *this += "wxGetTranslation(";
            }
            else
            {
                *this += "_(";
            }
        }
        else if (is_ruby())
        {
            // wxRuby3 does not bind wxGetTranslation as a module function (Wx.get_translation
            // raises NoMethodError). wxLocale#get_string() is the documented equivalent -- it
            // calls wxGetTranslation() internally.
            *this += "Wx::Locale.new.get_string(";
        }
        else
        {
            // Python free function: pass the trailing '(' and disable the operator so the
            // closing ')' appended below completes the call.
            Function("wxGetTranslation(", false);
        }
    }

    if (has_utf_char)
    {
        *this += "wxString::FromUTF8(";
    }

    const size_t begin_quote = this->size();
    bool has_escape = false;

    if (is_ruby())
    {
        *this += '\'';
    }
    else
    {
        *this += '"';
    }

    for (auto char_val: text)
    {
        ProcessEscapedChar(char_val, has_escape);
    }

    AddQuoteClosing(has_escape, begin_quote, has_utf_char);

    if (internationalize)
    {
        *this += ')';
    }

    if (m_auto_break && size() > m_break_at)
    {
        InsertLineBreak(cur_pos);
    }

    return *this;
}
