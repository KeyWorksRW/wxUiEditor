/////////////////////////////////////////////////////////////////////////////
// Purpose:   Helper class for generating code
// Author:    Ralph Walden
// Copyright: Copyright (c) 2022-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [12-27-2026]

/*

    Notes:

    The Eol() function will automatically append tabs if m_indent is greater than 0. That means you
    should *not* append tabs using += '/t', and you should be very cautious about using += '\n'
    instead of Eol() since the Eol() call will automatically append tabs if needed.

    code_add.cpp contains the Code::Add...() functions
    code_gen.cpp contains the Code::Gen...() functions
    code_pos_style.cpp contains the Code::Pos()/Style() functions
    code_size_pos.cpp contains WxSize() and WxPoint() functions
    code_string.cpp contains QuotedString() and string escaping functions

*/

#include <frozen/map.h>
#include <frozen/set.h>

#include <cctype>
#include <cstddef>

#include "code.h"

#include "ffi_names.h"                          // GetGoParentRef, FfiLocalName
#include "image_gen.h"                          // Functions for generating embedded images
#include "node.h"                               // Node class
#include "project_handler.h"                    // ProjectHandler class
#include "utils.h"                              // Miscellaneous utilities
#include "wxue_namespace/wxue_string.h"         // wxue::string, wxue::is_whitespace
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

using namespace code;

// clang-format off

// This maps just the prefix
const view_map g_map_python_const_prefix
{
    { "wxAUI_", "wx.aui."},
    { "wxCAL_", "wx.adv."},
    { "wxEL_", "wx.adv."},
    { "wxDATAVIEW_", "wx.dataview."},
    { "wxDV_", "wx.dataview."},
    { "wxPG_", "wx.propgrid."},
    { "wxRE_", "wx.richtext."},
    { "wxRIBBON", "wx.ribbon."},
    { "wxSTC_", "wx.stc."},
    { "wxWIZARD_", "wx.adv."},
    { "wxGRID_", "wx.grid."},
    { "wxAC_", "wx.adv."},
    { "wxNullAnimation", "wx.adv."},

    { "wxEVT_DATAVIEW_", "wx.dataview."},
    { "wxEVT_TREELIST_", "wx.dataview." },
    { "wxTL_", "wx.dataview." },

    { "wxEVT_DATE_", "wx.adv."},
    { "wxEVT_GRID_", "wx.grid." },
    { "wxEVT_RIBBON", "wx.ribbon." },
    { "wxEVT_STC_", "wx.stc." },
    { "wxEVT_TIME_", "wx.adv."},
    { "wxEVT_WIZARD_", "wx.adv."},
};

const view_map g_map_python_prefix
{
    { "wxAnimationCtrl",        "wx.adv."},
    { "wxAuiNotebook",          "wx.aui."},
    { "wxAuiToolBar",           "wx.aui."},
    { "wxAuiToolBarItem",       "wx.aui."},
    { "wxBannerWindow",         "wx.adv."},
    { "wxCalendarCtrl",         "wx.adv."},
    { "wxCommandLinkButton",    "wx.adv."},
    { "wxDatePickerCtrl",       "wx.adv."},
    { "wxEditableListBox",      "wx.adv."},
    { "wxGenericAnimationCtrl", "wx.adv."},
    { "wxHtmlWindow",           "wx.html."},
    { "wxSimpleHtmlListBox",    "wx.html."},
    { "wxHyperlinkCtrl",        "wx.adv."},
    { "wxRichTextCtrl",         "wx.richtext."},
    { "wxStyledTextCtrl",       "wx.stc."},
    { "wxTimePickerCtrl",       "wx.adv."},
    { "wxWebView",              "wx.html2."},
    { "wxWizard",               "wx.adv."},
    { "wxWizardPageSimple",     "wx.adv."},
    { "wxRibbonBar",            "wx.ribbon."},
    { "wxRibbonButtonBar",      "wx.ribbon."},
    { "wxRibbonPage",           "wx.ribbon."},
    { "wxRibbonPanel",          "wx.ribbon."},
    { "wxRibbonToolBar",        "wx.ribbon."},
    { "wxRibbonGallery",        "wx.ribbon."},
    { "wxBitmapComboBox",       "wx.adv."},
    { "wxDataViewCtrl",         "wx.dataview."},
    { "wxDataViewListCtrl",     "wx.dataview."},
    { "wxDataViewTreeCtrl",     "wx.dataview."},
    { "wxTreeListCtrl",         "wx.dataview."},
    { "wxGrid",                 "wx.grid."},
    { "wxPropertyGridManager",  "wx.propgrid."},
    { "wxPropertyGrid",         "wx.propgrid."},
    { "wxPropertySheetDialog",  "wx.adv."},
    { "wxNullAnimation",        "wx.adv."},

    { "wxEL_ALLOW_NEW",         "wx.adv."},
    { "wxEL_ALLOW_EDIT",        "wx.adv."},
    { "wxEL_ALLOW_DELETE",      "wx.adv."},
    { "wxEL_NO_REORDER",        "wx.adv."},
    { "wxHL_DEFAULT_STYLE",     "wx.adv."},
    { "wxHL_ALIGN_LEFT",        "wx.adv."},
    { "wxHL_ALIGN_RIGHT",       "wx.adv."},
    { "wxHL_ALIGN_CENTRE",      "wx.adv."},
    { "wxHL_CONTEXTMENU",       "wx.adv."},
    { "wxAC_DEFAULT_STYLE",     "wx.adv."},
    { "wxAC_NO_AUTORESIZE",     "wx.adv."},

    { "wxHLB_DEFAULT_STYLE", "wx.html."},
    { "wxHLB_MULTIPLE", "wx.html."},

    { "wxHW_SCROLLBAR_AUTO", "wx.html."},
    { "wxHW_NO_SELECTION", "wx.html."},

    { "wxEVT_PG_CHANGED", "wx.propgrid." },
    { "wxEVT_PG_CHANGING", "wx.propgrid." },
    { "wxEVT_PG_SELECTED", "wx.propgrid." },
    { "wxEVT_PG_HIGHLIGHTED", "wx.propgrid." },
    { "wxEVT_PG_RIGHT_CLICK", "wx.propgrid." },
    { "wxEVT_PG_DOUBLE_CLICK", "wx.propgrid." },
    { "wxEVT_PG_ITEM_COLLAPSED", "wx.propgrid." },
    { "wxEVT_PG_ITEM_EXPANDED", "wx.propgrid." },
    { "wxEVT_PG_LABEL_EDIT_BEGIN", "wx.propgrid." },
    { "wxEVT_PG_LABEL_EDIT_ENDING", "wx.propgrid." },
    { "wxEVT_PG_COL_BEGIN_DRAG", "wx.propgrid." },
    { "wxEVT_PG_COL_DRAGGING", "wx.propgrid." },
    { "wxEVT_PG_COL_END_DRAG", "wx.propgrid." },

    { "wxPropertyCategory", "wx.propgrid." },
    { "wxBoolProperty", "wx.propgrid." },
    { "wxColourProperty", "wx.propgrid." },
    { "wxCursorProperty", "wx.propgrid." },
    { "wxDateProperty", "wx.propgrid." },
    { "wxDirProperty", "wx.propgrid." },
    { "wxEditEnumProperty", "wx.propgrid." },
    { "wxEnumProperty", "wx.propgrid." },
    { "wxFileProperty", "wx.propgrid." },
    { "wxFlagsProperty", "wx.propgrid." },
    { "wxFloatProperty", "wx.propgrid." },
    { "wxFontProperty", "wx.propgrid." },
    { "wxImageFileProperty", "wx.propgrid." },
    { "wxIntProperty", "wx.propgrid." },
    { "wxLongStringProperty", "wx.propgrid." },
    { "wxMultiChoiceProperty", "wx.propgrid." },
    { "wxStringProperty", "wx.propgrid." },
    { "wxSystemColourProperty", "wx.propgrid." },
    { "wxUIntProperty", "wx.propgrid." },

    { "wxRibbonAUIArtProvider", "wx.ribbon." },
    { "wxRibbonDefaultArtProvider", "wx.ribbon." },
    { "wxRibbonMSWArtProvider", "wx.ribbon." },

    // This doesn't get created as a class, so we have to add it as if it was a constant.
    { "wxWebView", "wx.html2."},
    { "wxWebViewBackendDefault", "wx.html2."},


};

static const view_map s_short_ruby_map
{
    { "wxAUI_", "Wx::AUI::"},
    { "wxPG_", "Wx::PG::"},
    { "wxRE_", "Wx::RTC::"},
    { "wxRIBBON", "Wx::RBN::"},
    { "wxSTC_", "Wx::STC::"},
    { "wxGRID_", "Wx::GRID::"},

};

const view_map g_map_ruby_prefix
{
    { "wxAuiNotebook",    "Wx::AUI::" },
    { "wxAuiToolBar",     "Wx::AUI::" },
    { "wxAuiToolBarItem", "Wx::AUI::" },

    { "wxGrid", "Wx::GRID::"},

    { "wxSimpleHtmlListBox", "Wx::HTML::"},
    { "wxHtmlWindow",        "Wx::HTML::"},

    { "wxEVT_PG_CHANGED",           "Wx::PG::" },
    { "wxEVT_PG_CHANGING",          "Wx::PG::" },
    { "wxEVT_PG_SELECTED",          "Wx::PG::" },
    { "wxEVT_PG_HIGHLIGHTED",       "Wx::PG::" },
    { "wxEVT_PG_RIGHT_CLICK",       "Wx::PG::" },
    { "wxEVT_PG_DOUBLE_CLICK",      "Wx::PG::" },
    { "wxEVT_PG_ITEM_COLLAPSED",    "Wx::PG::" },
    { "wxEVT_PG_ITEM_EXPANDED",     "Wx::PG::" },
    { "wxEVT_PG_LABEL_EDIT_BEGIN",  "Wx::PG::" },
    { "wxEVT_PG_LABEL_EDIT_ENDING", "Wx::PG::" },
    { "wxEVT_PG_COL_BEGIN_DRAG",    "Wx::PG::" },
    { "wxEVT_PG_COL_DRAGGING",      "Wx::PG::" },
    { "wxEVT_PG_COL_END_DRAG",      "Wx::PG::" },

    { "wxPropertyCategory",     "Wx::PG::" },
    { "wxBoolProperty",         "Wx::PG::" },
    { "wxColourProperty",       "Wx::PG::" },
    { "wxCursorProperty",       "Wx::PG::" },
    { "wxDateProperty",         "Wx::PG::" },
    { "wxDirProperty",          "Wx::PG::" },
    { "wxEditEnumProperty",     "Wx::PG::" },
    { "wxEnumProperty",         "Wx::PG::" },
    { "wxFileProperty",         "Wx::PG::" },
    { "wxFlagsProperty",        "Wx::PG::" },
    { "wxFloatProperty",        "Wx::PG::" },
    { "wxFontProperty",         "Wx::PG::" },
    { "wxImageFileProperty",    "Wx::PG::" },
    { "wxIntProperty",          "Wx::PG::" },
    { "wxLongStringProperty",   "Wx::PG::" },
    { "wxMultiChoiceProperty",  "Wx::PG::" },
    { "wxStringProperty",       "Wx::PG::" },
    { "wxSystemColourProperty", "Wx::PG::" },
    { "wxUIntProperty",         "Wx::PG::" },

    { "wxRibbonBar",                "Wx::RBN::"},
    { "wxRibbonButtonBar",          "Wx::RBN::"},
    { "wxRibbonPage",               "Wx::RBN::"},
    { "wxRibbonPanel",              "Wx::RBN::"},
    { "wxRibbonToolBar",            "Wx::RBN::"},
    { "wxRibbonGallery",            "Wx::RBN::"},
    { "wxRibbonAUIArtProvider",     "Wx::RBN::"},
    { "wxRibbonArtProvider",        "Wx::RBN::"},
    { "wxRibbonMSWArtProvider",     "Wx::RBN::"},
    { "wxRibbonDefaultArtProvider", "Wx::RBN::"},

    { "wxRichTextCtrl",   "Wx::RTC::"},
    { "wxStyledTextCtrl", "Wx::STC::"},

};

// clang-format on

constexpr size_t MIN_VALID_LINE_LENGTH_INIT = 50;  // NOLINT (magic number)
constexpr size_t XRC_LINE_LENGTH = 500;            // NOLINT (magic number)
constexpr size_t DEFAULT_LINE_LENGTH = 90;         // NOLINT (magic number)

[[nodiscard]] size_t Code::GetLineBreakLength(GenLang language)
{
    switch (language)
    {
        case GenLang::cplusplus:
            return Project.as_size_t(prop_cpp_line_length);

        case GenLang::python:
            return Project.as_size_t(prop_python_line_length);
        case GenLang::ruby:
            return Project.as_size_t(prop_ruby_line_length);
        case GenLang::fortran:
            return Project.as_size_t(prop_fortran_line_length);
        case GenLang::go:
            return Project.as_size_t(prop_go_line_length);
        case GenLang::julia:
            return Project.as_size_t(prop_julia_line_length);
        case GenLang::luajit:
            return Project.as_size_t(prop_lua_line_length);
        case GenLang::rust:
            return Project.as_size_t(prop_rust_line_length);
        case GenLang::typescript:
            return Project.as_size_t(prop_typescript_line_length);
        case GenLang::xrc:
            return XRC_LINE_LENGTH;
        default:
            return DEFAULT_LINE_LENGTH;
    }
}

Code::Code(Node* node, GenLang language)  // NOLINT (doesn't initialize all members) //
                                          // cppcheck-suppress uninitMemberVar
{
    Init(node, language);
}

void Code::Init(Node* node, GenLang language)
{
    m_node = node;
    m_language = language;
    m_traits = GetLanguageTraits(language);

    if (m_traits)
    {
        m_language_wxPrefix = m_traits->wx_prefix;

        // Class/type names may use a different prefix than constants -- TypeScript emits bare
        // constants ("") but keeps the "wx" prefix on wrapper class names, and Julia's wrapper
        // types are named after the wx class with no prefix at all (`wxFrame`, `wxStaticText`).
        // Every trait table sets class_prefix explicitly, so an empty value is meaningful.
        m_language_classPrefix = m_traits->class_prefix;
    }

    m_indent_size = GetLanguageIndentSize(language);
    m_method_case = GetLanguageMethodCase(language);

    m_break_length = GetLineBreakLength(language);

    const size_t line_offset = m_traits ? m_traits->line_offset : 1;
    m_break_length -= (static_cast<size_t>(m_indent_size) * line_offset);

    if (m_break_length < MIN_VALID_LINE_LENGTH_INIT)
    {
        FAIL_MSG("Configured line length is too short");
    }

    m_break_at = m_break_length;

    // Reserve large enough for multiple lines -- goal is to avoid multiple reallocations
    reserve(256);  // NOLINT (magic number) // cppcheck-suppress constLiteral

    // Go has no line-length limit and gofmt owns wrapping; an automatic break inserted inside
    // an expression produces a layout gofmt rewrites, so the generated file fails `gofmt -l`.
    // Fortran free form cannot break a statement without a trailing `&`, so an inserted break
    // would split one statement into two invalid lines.
    // Lua has no line-length limit either, and a break inserted directly after `local x =`
    // leaves the assignment expression on the following line -- legal but unreadable, and it
    // makes every emitted statement span several lines.
    // Rust's emitted statements are short enough that an inserted break only splits an argument
    // list mid-call, which rustfmt would rejoin.
    if (language == GenLang::go || language == GenLang::fortran || language == GenLang::luajit ||
        language == GenLang::rust || language == GenLang::typescript)
    {
        m_auto_break = false;
    }
}

bool Code::is_in_line_comment(size_t pos) const
{
    if (!m_traits || m_traits->line_comment.empty() || pos == 0 || pos > size())
    {
        return false;
    }

    // Traits store the comment prefix with a trailing space (e.g. "// ") -- only the marker
    // itself is needed here.
    std::string_view marker = m_traits->line_comment;
    while (!marker.empty() && wxue::is_whitespace(marker.back()))
    {
        marker.remove_suffix(1);
    }
    if (marker.empty())
    {
        return false;
    }

    // Walk back to the start of the line containing pos.
    size_t line_start = pos;
    while (line_start > 0 && at(line_start - 1) != '\n')
    {
        --line_start;
    }

    char quote = '\0';
    for (size_t i = line_start; i < pos; ++i)
    {
        const char ch = at(i);
        if (quote != '\0')
        {
            if (ch == '\\')
            {
                ++i;  // skip the escaped character
            }
            else if (ch == quote)
            {
                quote = '\0';
            }
            continue;
        }
        if (ch == '\'' || ch == '"')
        {
            quote = ch;
            continue;
        }
        // Only a complete marker that ends at or before pos counts as a comment.
        if (marker.size() <= (pos - i) && compare(i, marker.size(), marker) == 0)
        {
            return true;
        }
    }

    return false;
}

Code& Code::CheckLineLength(size_t next_str_size)
{
    if (m_indent)
    {
        next_str_size += (static_cast<size_t>(m_indent * m_indent_size));
    }

    if (m_auto_break && size() > m_minimum_length && size() + next_str_size > m_break_at)
    {
        // Never wrap inside a single-line comment: the continuation would be emitted without
        // a comment marker, making it code instead of a comment in every target language.
        if (is_in_line_comment(size()))
        {
            return *this;
        }
        if (back() == ' ')
        {
            pop_back();
        }
        Eol().Tab();
    }
    return *this;
}

Code& Code::CheckLineLength(GenEnum::PropName next_prop_name)
{
    return CheckLineLength(m_node->as_string(next_prop_name).size());
}

Code& Code::Eol(int flag)
{
    if (flag == eol_if_empty)
    {
        if (!empty())
        {
            *this += '\n';
        }
    }
    else if (flag == eol_if_needed)
    {
        if (!empty() && back() != '\n')
        {
            // Check for single and nested indents
            if (!ends_with("\n\t") && !ends_with("\n\t\t"))
            {
                return Eol();
            }
        }
    }
    else
    {
        if (!empty() && back() == ' ')
        {
            pop_back();
        }
        *this += '\n';
    }

#if 0  // NOLINT (always false) // cppcheck-suppress constConditionTrueFalse
    // REVIEW: [Randalphwa - 08-26-2024] m_within_braces is no longer set to true in OpenBrace()
    if (m_within_braces && is_cpp() && size() && back() != '\t')
    {
        *this += '\t';
        if (m_within_font_braces)
            *this += '\t';
    }
    else if (m_indent > 0 && (empty() || back() != '\t'))
    {
        Tab(m_indent);
    }
#else
    if (m_indent > 0 && (empty() || back() != '\t'))
    {
        Tab(m_indent);
    }
#endif

    if (m_auto_break)
    {
        m_break_at = size() + m_break_length;
        m_minimum_length = size() + MIN_BREAK_LENGTH;
    }
    return *this;
}

Code& Code::OpenBrace(bool all_languages)
{
    if (!all_languages && !is_cpp())
    {
        return *this;
    }

    if (is_cpp())
    {
        // Place the brace on the following line for C++ code to follow
        // the project's guideline.
        Eol(eol_if_needed);
        *this += "{";
        Indent();
        Eol();
    }
    else
    {
        // Python and Ruby have no block delimiters, so the block is expressed purely by
        // indentation: the body must start on its own line, one level deeper. Indent before
        // Eol() so that the tab for the deeper level is emitted for the new body line.
        Indent();
        Eol(eol_if_needed);
    }

    return *this;
}

Code& Code::CloseBrace(bool all_languages, bool close_ruby)
{
    if (!all_languages && !is_cpp())
    {
        return *this;
    }

    // Ensure there are no trailing tabs
    while (!empty() && wxue::is_whitespace(back()))
    {
        pop_back();
    }
    Unindent();

    if (is_cpp())
    {
        m_within_braces = false;
        Eol();
        *this += "}";
    }
    if (all_languages && is_ruby() && close_ruby)
    {
        Eol();
        *this += "end";
    }

    return *this;
}

void Code::OpenFontBrace()
{
    if (is_cpp())
    {
        m_within_font_braces = true;
        Eol(eol_if_needed);
        *this += '{';
        Indent();
        Eol();
    }
}

void Code::CloseFontBrace()
{
    if (is_cpp())
    {
        while (!empty() && wxue::is_whitespace(back()))
        {
            pop_back();
        }
        Unindent();
        m_within_font_braces = false;
        Eol().Str("}").Eol();
    }
}

void Code::InsertLineBreak(size_t cur_pos)
{
    ASSERT(cur_pos > 1 && cur_pos <= size());
    // Breaking inside a single-line comment would emit the continuation as code, so leave the
    // line intact even if it exceeds the configured length.
    if (is_in_line_comment(cur_pos))
    {
        return;
    }
    // Eol().Tab() -- the break CheckLineLength() emits -- adds m_indent tabs plus one, so an
    // insertion-only break has to produce the same indentation or wrapped argument lists
    // would not line up. If a break already begins at cur_pos (CheckLineLength() wrapped this
    // same position first), that newline is reused rather than duplicated -- inserting a second
    // one would leave a tab-only blank line ahead of the wrapped argument.
    const std::string indentation(static_cast<size_t>(m_indent) + 1, '\t');

    // Walk back over the leading tabs of the current line to determine whether cur_pos is
    // already the first character of that line.
    size_t line_start = cur_pos;
    while (line_start > 0 && at(line_start - 1) == '\t')
    {
        --line_start;
    }
    const bool is_at_line_start = (line_start == 0 || at(line_start - 1) == '\n');

    if (at(cur_pos - 1) == ' ')
    {
        at(cur_pos - 1) = '\n';
        insert(cur_pos, indentation);
    }
    else if (is_at_line_start)
    {
        // The break already exists -- normalize the indentation run instead of adding a
        // second newline.
        replace(line_start, cur_pos - line_start, indentation);
        cur_pos = line_start + indentation.size();
    }
    else
    {
        insert(cur_pos, "\n" + indentation);
    }
    m_break_at = cur_pos + m_break_length;
    m_minimum_length = cur_pos + 10;  // NOLINT (magic number) // cppcheck-suppress magicLiteral
}

Code& Code::Tab(int tabs)
{
    while (tabs)
    {
        *this += '\t';
        --tabs;
    }
    return *this;
}

Code& Code::TrueFalseIf(GenEnum::PropName prop_name)
{
    if (m_node->as_bool(prop_name))
    {
        return True();
    }
    return False();
}

Code& Code::Function(wxue::string_view text, bool add_operator)
{
    if (!add_operator)
    {
        if (text.is_sameprefix("wx") && !is_cpp())
        {
            AddFunctionNoOperatorWithWx(text);
        }
        else
        {
            *this += text;
        }
    }
    else if (is_cpp())
    {
        *this << "->" << text;
    }
    else if (is_ruby())
    {
        AddFunctionWithOperatorRuby(text);
    }
    else if (is_python())
    {
        AddFunctionWithOperatorPython(text);
    }
    else if (is_fortran())
    {
        AddFunctionWithOperatorFortran(text);
    }
    else if (is_go())
    {
        AddFunctionWithOperatorGo(text);
    }
    else if (is_julia())
    {
        AddFunctionWithOperatorJulia(text);
    }
    else if (is_luajit())
    {
        AddFunctionWithOperatorLua(text);
    }
    else if (is_typescript())
    {
        AddFunctionWithOperatorTypeScript(text);
    }
    else if (is_rust())
    {
        AddFunctionWithOperatorRust(text);
    }

    return *this;
}

Code& Code::ClassMethod(wxue::string_view function_name)
{
    ASSERT(m_traits);
    ASSERT_MSG(!function_name.empty(), "function_name must not be empty");
    *this += m_traits->scope_operator;
    switch (m_method_case)
    {
        case LanguageTraits::MethodCase::snake_case:
            *this += ConvertToSnakeCase(function_name);
            break;

        case LanguageTraits::MethodCase::camel_case:
            {
                std::string camel_name(function_name);
                camel_name[0] =
                    static_cast<char>(std::tolower(static_cast<unsigned char>(camel_name[0])));
                *this += camel_name;
            }
            break;

        case LanguageTraits::MethodCase::pascal_case:
            ASSERT_MSG(m_method_case == LanguageTraits::MethodCase::pascal_case,
                       "expected pascal_case");
            *this += function_name;
            break;
    }

    return *this;
}

Code& Code::VariableMethod(wxue::string_view function_name)
{
    ASSERT(m_traits);
    ASSERT_MSG(!function_name.empty(), "function_name must not be empty");
    *this += '.';
    switch (m_method_case)
    {
        case LanguageTraits::MethodCase::snake_case:
            *this += ConvertToSnakeCase(function_name);
            break;

        case LanguageTraits::MethodCase::camel_case:
            {
                std::string camel_name(function_name);
                camel_name[0] =
                    static_cast<char>(std::tolower(static_cast<unsigned char>(camel_name[0])));
                *this += camel_name;
            }
            break;

        case LanguageTraits::MethodCase::pascal_case:
            ASSERT_MSG(m_method_case == LanguageTraits::MethodCase::pascal_case,
                       "expected pascal_case");
            *this += function_name;
            break;
    }

    return *this;
}

Code& Code::FormFunction(wxue::string_view text)
{
    ASSERT(m_traits);
    ASSERT_MSG(!text.empty(), "text must not be empty");
    if (is_python())
    {
        *this += "self.";
    }
    switch (m_method_case)
    {
        case LanguageTraits::MethodCase::snake_case:
            *this += ConvertToSnakeCase(text);
            break;
        case LanguageTraits::MethodCase::camel_case:
            {
                std::string camel_name(text);
                camel_name[0] =
                    static_cast<char>(std::tolower(static_cast<unsigned char>(camel_name[0])));
                *this += camel_name;
            }
            break;
        case LanguageTraits::MethodCase::pascal_case:
            ASSERT_MSG(m_method_case == LanguageTraits::MethodCase::pascal_case,
                       "expected pascal_case");
            *this += text;
            break;
    }

    return *this;
}

Code& Code::FormParent()
{
    ASSERT(m_traits);
    *this += m_traits->self_reference;
    return *this;
}

Code& Code::Class(wxue::string_view text)
{
    if (is_cpp())
    {
        *this += text;
    }
    else if (is_python())
    {
        if (text.is_sameprefix("wx"))
        {
            *this << "wx." << text.substr(2);
        }
        else
        {
            *this += text;
        }
    }
    else if (is_ruby())
    {
        if (text.is_sameprefix("wx"))
        {
            *this << "Wx::" << text.substr(2);
        }
        else
        {
            *this += text;
        }
    }
    else if (is_ffi())
    {
        if (text.is_sameprefix("wx"))
        {
            *this << m_language_classPrefix << text.substr(2);
        }
        else
        {
            *this += text;
        }
    }

    return *this;
}

Code& Code::Object(wxue::string_view class_name)
{
    if (is_cpp())
    {
        *this += class_name;
    }

    else if (is_python())
    {
        if (class_name.is_sameprefix("wx"))
        {
            *this << "wx." << class_name.substr(2);
        }
        else
        {
            *this += class_name;
        }
    }
    else if (is_ruby())
    {
        if (class_name.is_sameprefix("wx"))
        {
            *this << "Wx::" << class_name.substr(2);
        }
        else
        {
            *this += class_name;
        }
    }
    else if (is_ffi())
    {
        if (class_name.is_sameprefix("wx"))
        {
            *this << m_language_classPrefix << class_name.substr(2);
        }
        else
        {
            *this += class_name;
        }
    }
    if (m_traits && !m_traits->construction_suffix.empty())
    {
        *this += m_traits->construction_suffix;
    }
    *this << '(';

    return *this;
}

Code& Code::CreateClass(bool use_generic, wxue::string_view override_name, bool assign)
{
    if (assign)
    {
        // Go declares a new local with `:=`; every other language assigns with `=`.
        *this += is_go() ? " := " : " = ";
    }

    if (is_cpp())
    {
        *this += "new ";
        if (HandleCppSubclass())
        {
            return *this;
        }
    }

    const std::string class_name = DetermineClassName(use_generic, override_name);

    if (is_go())
    {
        // kwxGO constructs through package-level factories: wx.NewStaticText(...), not
        // wx.StaticText(...). The wrapper type drops the wx prefix and the factory prefixes New.
        if (class_name.starts_with("wx"))
        {
            *this << "wx.New" << class_name.substr(2) << '(';
        }
        else
        {
            *this << class_name << '(';
        }
        AddSubclassParams();
        return *this;
    }

    AddClassNameForLanguage(class_name);

    *this += '(';
    AddSubclassParams();

    return *this;
}

// ==================== kwxFFI literal spellings ====================

// TypeScript wrapper parameters declared `bigint` (the C i64/usize parameters) reject a `number`
// literal, while the constants and sizes the emitters pass are numbers. Wrap the value explicitly.
// Every other language takes it unchanged.
static std::string CoerceParam(GenLang language, std::string_view param_type,
                               std::string_view value)
{
    if (language == GenLang::typescript && param_type == "bigint" && !value.empty() &&
        !std::string_view(value).starts_with("BigInt("))
    {
        return "BigInt(" + std::string(value) + ")";
    }
    if (language == GenLang::fortran && param_type.starts_with("integer(c_long)") &&
        !value.empty() && !std::string_view(value).starts_with("int("))
    {
        // Constants are declared integer(c_int); the wrapper's c_long dummy needs the explicit
        // conversion when the two kinds differ (LP64 platforms).
        return "int(" + std::string(value) + ", kind=c_long)";
    }
    if (language == GenLang::rust && param_type.starts_with('&') && !value.empty() &&
        !std::string_view(value).starts_with('&'))
    {
        // The kwxRust wrapper takes the wrapper object itself (`&impl WxWindow`, `&impl
        // WxBitmap`), not the native handle the pointer-oriented ports pass.
        return "&" + std::string(value);
    }
    return std::string(value);
}

std::string Code::FfiConstant(std::string_view name) const
{
    switch (m_language)
    {
        case GenLang::go:
        case GenLang::luajit:
            return "wx." + std::string(name);
        case GenLang::typescript:
            // kwx_constants_gen.ts exports the bare constant name (EXPAND, ID_ANY, ...).
            return std::string(name);
        case GenLang::julia:
            // Constants live in the KwxFFI submodule (the wrapper exports the module, not the
            // 800-odd constant functions); samples spell them `KwxFFI.ID_ANY()`.
            return "KwxFFI." + std::string(name) + "()";
        case GenLang::fortran:
            // Every control constant is exported with the `wx` prefix (wxEXPAND, wxALL,
            // wxCHB_DEFAULT, wxID_ANY). CP_DEFAULT_STYLE, CP_NO_TLW_RESIZE,
            // RIBBON_BAR_DEFAULT_STYLE and RIBBON_PANEL_DEFAULT_STYLE are the exceptions --
            // kwxFortran declares them unprefixed (kwxffi_global.f90:2699/2704 and
            // kwxffi_global.f90:2823/2888), so prefixing them yields a name the binding does not
            // export.
            if (name == "CP_DEFAULT_STYLE" || name == "CP_NO_TLW_RESIZE" ||
                name == "RIBBON_BAR_DEFAULT_STYLE" || name == "RIBBON_PANEL_DEFAULT_STYLE")
            {
                return std::string(name) + "()";
            }
            return "wx" + std::string(name) + "()";
        case GenLang::rust:
            // Events live in `wx::events`; every other constant in `wx::constants`. Both
            // modules expose accessor functions rather than consts, so the call needs `()`.
            if (std::string_view(name).starts_with("EVT_"))
            {
                return "events::" + std::string(name) + "()";
            }
            return "constants::" + std::string(name) + "()";
        default:
            return "wx" + std::string(name);
    }
}

std::string Code::FfiCoerceParam(std::string_view param_type, std::string_view value) const
{
    return CoerceParam(m_language, param_type, value);
}

std::string Code::FfiStringLiteral(std::string_view text) const
{
    std::string result("\"");
    for (const char character: text)
    {
        if (character == '\\' || character == '"')
        {
            result += '\\';
        }
        result += character;
    }
    result += '"';
    return result;
}

bool Code::FfiStringTakesPointer() const
{
    return m_language == GenLang::typescript;
}

std::string Code::FfiNullLiteral() const
{
    switch (m_language)
    {
        case GenLang::go:
        case GenLang::luajit:
            return "nil";
        case GenLang::typescript:
            return "null";
        case GenLang::julia:
            return "C_NULL";
        case GenLang::rust:
            return "std::ptr::null_mut()";
        case GenLang::fortran:
            return "c_null_ptr";
        default:
            return "nullptr";
    }
}

std::string Code::FfiBoolLiteral(bool value) const
{
    if (m_language == GenLang::fortran)
    {
        return value ? ".true." : ".false.";
    }
    return value ? "true" : "false";
}

bool Code::HandleCppSubclass()
{
    if (m_node->HasValue(prop_subclass) &&
        !m_node->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        *this += m_node->as_string(prop_subclass);
        *this += '(';
        AddSubclassParams();
        return true;
    }
    return false;
}

std::string Code::DetermineClassName(bool use_generic, wxue::string_view override_name) const
{
    wxue::string class_name;
    if (override_name.empty())
    {
        class_name = m_node->get_DeclName();
    }
    else
    {
        class_name = override_name;
    }

    if (use_generic)
    {
        std::ignore = class_name.Replace("wx", "wxGeneric");
        return std::string(class_name);
    }

    if (m_node->is_Gen(gen_BookPage) || m_node->is_Gen(gen_TreePage))
    {
        return "wxPanel";
    }

    return std::string(class_name);
}

Code& Code::Assign(wxue::string_view class_name)
{
    *this += " = ";
    if (class_name.empty())
    {
        return *this;
    }

    ASSERT(m_traits);
    if (m_traits->is_cpp_family())
    {
        *this << "new " << class_name << ';';
    }
    else
    {
        *this << m_language_classPrefix << class_name.substr(2);
        if (!m_traits->construction_suffix.empty())
        {
            *this += m_traits->construction_suffix;
        }
    }

    return *this;
}

Code& Code::EndFunction()
{
    ASSERT(m_traits);
    if (m_traits->removes_empty_parens && back() == '(')
    {
        // Ruby style guidelines recommend not using empty parentheses
        pop_back();
    }
    else
    {
        *this += ')';
    }

    if (!m_traits->stmt_end.empty())
    {
        *this += m_traits->stmt_end;
    }
    return *this;
}

Code& Code::NodeName(Node* node)
{
    if (!node)
    {
        node = m_node;
    }
    const std::string_view node_name = node->get_NodeName(get_language());
    if (is_ffi())
    {
        // Every kwx lane writes one function scope, so two nodes sharing a default `var_name`
        // (every wxStaticText is `m_staticText`) would redeclare the same local. FfiLocalName()
        // resolves the name once, in emission order, so a construction line and every later
        // reference agree. This also supplies Rust's snake_case respelling, replacing the
        // language-specific branch that used to sit here.
        *this += FfiLocalName(node, get_language());
        return *this;
    }
    if (is_python())
    {
        if (!node->is_Form() && node->as_string(prop_class_access) != "none" &&
            node->as_string(prop_class_access) != "public")
        {
            *this += "self.";
        }
    }
    else if (is_ruby() && node->is_Form())
    {
        // A Ruby class name must be a constant. A project class name such as `kwxMainFrame`
        // would otherwise emit `class kwxMainFrame < Wx::Frame`, which is a SyntaxError.
        if (!node_name.empty() && node_name.front() >= 'a' && node_name.front() <= 'z')
        {
            *this += static_cast<char>(std::toupper(static_cast<unsigned char>(node_name.front())));
            *this += node_name.substr(1);
            return *this;
        }
    }
    else if (is_ruby() && !node->is_Local() && node_name[0] != '@')
    {
        *this += "@";
    }

    *this += node_name;
    return *this;
}

Code& Code::VarName(wxue::string_view var_name, bool class_access)
{
    if (is_cpp())
    {
        // If a Ruby user added this, then it must be removed for valid C++ code
        if (var_name.is_sameprefix("@"))
        {
            *this += var_name.subview(1);
        }
        else
        {
            *this += var_name;
        }
        return *this;
    }

    if (class_access)
    {
        if (is_python())
        {
            *this += "self.";
        }
        else if (is_ruby())
        {
            *this += "@";
        }
    }

    if (var_name.is_sameprefix("m_"))
    {
        *this += var_name.subview(2);
    }
    else
    {
        *this += var_name;
    }

    return *this;
}

Code& Code::ParentName()
{
    NodeName(m_node->get_Parent());
    return *this;
}

[[nodiscard]] bool Code::is_local_var() const
{
    return m_node->is_Local();
}

[[nodiscard]] bool Code::HasValue(GenEnum::PropName prop_name) const
{
    return m_node->HasValue(prop_name);
}

[[nodiscard]] int Code::IntValue(GenEnum::PropName prop_name) const
{
    return m_node->as_int(prop_name);
}

[[nodiscard]] bool Code::PropContains(GenEnum::PropName prop_name, wxue::string_view text) const
{
    return m_node->as_string(prop_name).contains(text);
}

[[nodiscard]] size_t Code::PropSize(GenEnum::PropName prop_name) const
{
    return m_node->as_string(prop_name).size();
}

// List of valid component parent types
constexpr auto s_GenParentTypes = std::to_array<GenType>(
    { type_aui_toolbar, type_auinotebook, type_bookpage, type_choicebook, type_container,
      type_listbook, type_notebook, type_panel, type_propgridpage, type_ribbonbar,
      type_ribbonbar_form, type_ribbonpanel, type_simplebook, type_splitter, type_statusbar,
      type_toolbar, type_treepage, type_wizardpagesimple });

void Code::AddFormParentName()
{
    ASSERT(m_traits);
    *this += m_traits->self_reference;
}

Code& Code::ValidParentName()
{
    if (is_go())
    {
        // kwxGO factories take the parent's native handle, not the wrapper: state.frame.Ptr().
        *this += GetGoParentRef(m_node);
        return *this;
    }

    Node* parent = m_node->get_Parent();
    while (parent)
    {
        if (parent->is_Sizer() && parent->is_StaticBoxSizer())
        {
            NodeName(parent);
            if (m_traits && m_traits->removes_empty_parens)
            {
                Function("GetStaticBox");
            }
            else
            {
                Function("GetStaticBox()");
            }
            return *this;
        }

        if (parent->is_Form())
        {
            AddFormParentName();
            return *this;
        }

        for (auto iter: s_GenParentTypes)
        {
            if (parent->is_Type(iter))
            {
                NodeName(parent);
                if (parent->is_Gen(gen_wxCollapsiblePane))
                {
                    Function("GetPane()");
                }
                return *this;
            }
        }
        parent = parent->get_Parent();
    }

    FAIL_MSG(wxue::string() << m_node->get_NodeName() << " has no parent!");
    return *this;
}

[[nodiscard]] bool Code::IsDefaultPosSizeFlags(wxue::string_view def_style) const
{
    if (m_node->HasValue(prop_window_name))
    {
        return false;
    }

    if ((m_node->HasValue(prop_style) && m_node->as_string(prop_style) != def_style))
    {
        return false;
    }
    if (m_node->HasValue(prop_window_style))
    {
        return false;
    }
    if (m_node->HasValue(prop_orientation) &&
        !m_node->as_string(prop_orientation).is_sameas("wxGA_HORIZONTAL") &&
        !m_node->as_string(prop_orientation).is_sameas("wxSL_HORIZONTAL"))
    {
        return false;
    }
    if (m_node->HasValue(prop_tab_position) &&
        !m_node->as_string(prop_tab_position).is_sameas("wxBK_DEFAULT"))
    {
        return false;
    }
    if (m_node->is_Gen(gen_wxRichTextCtrl) || m_node->is_Gen(gen_wxListView))
    {
        return false;
    }

    if (m_node->as_wxPoint(prop_pos) != wxDefaultPosition)
    {
        return false;
    }
    if (m_node->as_wxSize(prop_size) != wxDefaultSize)
    {
        return false;  // These always need non-default values
    }

    return true;
}

[[nodiscard]] int Code::WhatParamsNeeded(wxue::string_view default_style) const
{
    if (m_node->HasValue(prop_window_name))
    {
        return (pos_needed | size_needed | style_needed | window_name_needed);
    }

    // This could be done as a single if statement, but it is easier to read this way.
    if ((m_node->HasValue(prop_style) && m_node->as_string(prop_style) != default_style))
    {
        return (pos_needed | size_needed | style_needed);
    }
    if (m_node->HasValue(prop_window_style))
    {
        return (pos_needed | size_needed | style_needed);
    }
    if (m_node->HasValue(prop_orientation) &&
        !m_node->as_string(prop_orientation).is_sameas("wxGA_HORIZONTAL") &&
        !m_node->as_string(prop_orientation).is_sameas("wxSL_HORIZONTAL"))
    {
        return (pos_needed | size_needed | style_needed);
    }
    if (m_node->HasValue(prop_tab_position) &&
        !m_node->as_string(prop_tab_position).is_sameas("wxBK_DEFAULT"))
    {
        return (pos_needed | size_needed | style_needed);
    }
    if (m_node->is_Gen(gen_wxRichTextCtrl) || m_node->is_Gen(gen_wxListView))
    {
        return (pos_needed | size_needed | style_needed);
    }

    if (m_node->as_wxSize(prop_size) != wxDefaultSize)
    {
        return (pos_needed | size_needed);
    }
    if (m_node->as_wxPoint(prop_pos) != wxDefaultPosition)
    {
        return pos_needed;
    }

    return nothing_needed;
}

Code& Code::SizerFlagsFunction(wxue::string_view function_name)
{
    *this += '.';
    switch (m_method_case)
    {
        case LanguageTraits::MethodCase::snake_case:
            *this += ConvertToSnakeCase(function_name);
            break;
        case LanguageTraits::MethodCase::camel_case:
            {
                std::string camel_name(function_name);
                if (!camel_name.empty())
                {
                    camel_name[0] =
                        static_cast<char>(std::tolower(static_cast<unsigned char>(camel_name[0])));
                }
                *this += camel_name;
            }
            break;
        default:
            *this += function_name;
            break;
    }
    *this += '(';
    return *this;
}

constexpr int DEFAULT_BORDER_SIZE = 5;

Code& Code::BorderSize(GenEnum::PropName prop_name)
{
    const int border_size = m_node->as_int(prop_name);
    const bool is_scalable_border =
        (border_size > 0 && border_size != DEFAULT_BORDER_SIZE &&
         border_size != DEFAULT_BORDER_SIZE * 2 && border_size != DEFAULT_BORDER_SIZE * 3);
    if ((prop_name == prop_border_size && m_node->as_bool(prop_scale_border_size)) &&
        is_scalable_border)
    {
        if (is_ruby())
        {
            Str("from_dip(").Add("wxSize.new");
        }
        else
        {
            FormFunction("FromDIP(").Add("wxSize");
        }
        Str("(").itoa(border_size).Comma().Str("-1)).x");
    }
    else
    {
        *this += std::to_string(border_size);
    }
    return *this;
}

Code& Code::ColourCode(GenEnum::PropName prop_name)
{
    if (!HasValue(prop_name))
    {
        Add("wxNullColour");
    }
    else
    {
        const wxColour colour = m_node->as_wxColour(prop_name);
        Object("wxColour").QuotedString(colour) += ')';
    }

    return *this;
}

bool Code::is_ScalingEnabled(GenEnum::PropName prop_name, int enable_dpi_scaling) const
{
    if (enable_dpi_scaling == code::no_dpi_scaling ||
        wxue::contains(m_node->as_string(prop_name), 'n', wxue::CASE::either))
    {
        return false;
    }

    if (enable_dpi_scaling == code::conditional_scaling && m_node->is_Form())
    {
        return false;
    }

    return true;
}

Code& Code::BeginConditional()
{
    ASSERT(m_traits);
    *this << m_traits->conditional_begin;
    return *this;
}

Code& Code::EndConditional()
{
    ASSERT(m_traits);
    *this << m_traits->conditional_end;
    return *this;
}

Code& Code::True()
{
    ASSERT(m_traits);
    *this << m_traits->true_literal;
    return *this;
}

Code& Code::False()
{
    ASSERT(m_traits);
    *this << m_traits->false_literal;
    return *this;
}

// Returns the number of leading space or tab characters in the line.
static size_t GetLeadingWhitespace(const wxue::string& line)
{
    size_t count = 0;
    while (count < line.size() && (line[count] == ' ' || line[count] == '\t'))
    {
        ++count;
    }
    return count;
}

// Removes the indentation that is common to every non-blank line of a lambda function's body. Any
// additional indentation is preserved so that nested code stays readable.
static void RemoveCommonIndentation(wxue::string& lambda)
{
    wxue::StringVector lines(lambda, '\n');

    size_t open_brace = lines.size();
    size_t close_brace = 0;
    for (size_t pos = 0; pos < lines.size(); ++pos)
    {
        if (lines[pos].contains("{"))
        {
            // The first line containing an opening brace starts the lambda body
            open_brace = pos;
            break;
        }
    }
    for (size_t pos = 0; pos < lines.size(); ++pos)
    {
        if (lines[pos].contains("}"))
        {
            // The last line containing a closing brace ends the lambda body
            close_brace = pos;
        }
    }

    if (open_brace == lines.size() || open_brace + 1 >= close_brace)
    {
        // Single-line lambda, or a body with no lines to de-indent
        return;
    }

    size_t common = 0;
    bool first_line = true;
    for (size_t pos = open_brace + 1; pos < close_brace; ++pos)
    {
        const size_t leading = GetLeadingWhitespace(lines[pos]);
        if (leading == lines[pos].size())
        {
            // Blank line -- ignore it when calculating the common indentation
            continue;
        }
        if (first_line)
        {
            common = leading;
            first_line = false;
        }
        else if (leading < common)
        {
            common = leading;
        }
    }

    if (first_line || common == 0)
    {
        return;
    }

    for (size_t pos = open_brace + 1; pos < close_brace; ++pos)
    {
        lines[pos].erase(0, common);
    }

    lambda.clear();
    for (size_t pos = 0; pos < lines.size(); ++pos)
    {
        if (pos > 0)
        {
            lambda += '\n';
        }
        lambda += lines[pos];
    }
}

Code& Code::ExpandEventLambda(wxue::string lambda)
{
    lambda.LeftTrim();
    std::ignore = lambda.Replace("@@", "\n", wxue::REPLACE::all);
    lambda.RightTrim();

    if (is_cpp())
    {
        RemoveCommonIndentation(lambda);

        // WriteLambdaEventLines() now preserves the leading whitespace of every line, so no tabs
        // may be added here. The string handed to it must contain only the user's own
        // (de-indented) whitespace.
        const int saved_indent = get_Indentation();
        ResetIndent();
        Eol();
        const wxue::StringVector lines(lambda, '\n');

        for (auto& line: lines)
        {
            Str(line);
            Eol();
        }
        Indent(saved_indent);

        // The caller will be adding a comma, which should appear after the closing brace
        while (back() == '\t')
        {
            pop_back();
        }
        while (back() == '\n')
        {
            pop_back();
        }
    }

    return *this;
}
