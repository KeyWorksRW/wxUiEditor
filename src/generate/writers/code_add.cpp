/////////////////////////////////////////////////////////////////////////////
// Purpose:   Code class Add functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2022-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [12-11-2026]

#include <frozen/map.h>
#include <frozen/set.h>

#include "code.h"

#include "project_handler.h"  // ProjectHandler class
#include "utils.h"            // Miscellaneous utilities

#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

// clang-format off

// clang-format on

// Returns the Python submodule prefix that owns a wx constant family (wxRE_ -> wx.richtext.),
// or an empty view when the constant is exposed directly on the wx module.
[[nodiscard]] static std::string_view GetPythonConstantPrefix(wxue::string_view text)
{
    for (const auto& [prefix, module_prefix]: g_map_python_const_prefix)
    {
        if (text.starts_with(prefix))
        {
            return module_prefix;
        }
    }
    return {};
}

void Code::AddClassNameForLanguage(const std::string& class_name)
{
    if (is_cpp())
    {
        *this += class_name;
        return;
    }

    // Handle non-C++ languages
    if (class_name.starts_with("wx"))
    {
        // Python keeps several classes in a submodule (wx.richtext.RichTextCtrl) and generates the
        // matching import from the same map. Emitting the top-level `wx.` prefix there raises
        // AttributeError when the generated form is run.
        const view_map::const_iterator python_prefix = g_map_python_prefix.find(class_name);
        if (is_python() && python_prefix != g_map_python_prefix.end())
        {
            *this << python_prefix->second << class_name.substr(2);
        }
        else
        {
            *this << m_language_classPrefix << class_name.substr(2);
        }
    }
    else
    {
        *this += class_name;
    }

    // Add language-specific instantiation suffix (e.g., ".new" for Ruby)
    ASSERT(m_traits);
    if (!m_traits->construction_suffix.empty())
    {
        *this += m_traits->construction_suffix;
    }
}

void Code::AddSubclassParams()
{
    if (m_node->HasValue(prop_subclass_params))
    {
        *this += m_node->as_string(prop_subclass_params);
        RightTrim();
        if (back() != ',')
        {
            Comma();
        }
        else
        {
            *this += ' ';
        }
    }
}

void Code::AddFunctionNoOperatorWithWx(wxue::string_view text)
{
    if (is_ruby())
    {
        *this << "Wx::" << ConvertToSnakeCase(text.substr(sizeof("wx") - 1));
    }
    else if (is_fortran() || is_julia() || is_luajit())
    {
        // wxGetStockLabel( → wx_get_stock_label(
        *this << "wx_" << ConvertToSnakeCase(text.substr(sizeof("wx") - 1));
    }
    else if (is_typescript())
    {
        // TypeScript imports the wrapper functions by name with the "wx" prefix removed:
        // wxGetStockLabel -> GetStockLabel
        *this << text.substr(sizeof("wx") - 1);
    }
    else
    {
        // Python, Go: wx.GetStockLabel(
        *this << "wx." << text.substr(sizeof("wx") - 1);
    }
}

void Code::AddFunctionWithOperatorRuby(wxue::string_view text)
{
    // Check for a preceding empty "()" and remove it if found
    if (ends_with("())"))
    {
        resize(size() - 2);
    }

    *this << '.';
    if (text.is_sameprefix("wx"))
    {
        *this << "Wx::" << text.substr(sizeof("wx") - 1);
    }
    else
    {
        *this += ConvertToSnakeCase(text);
    }
}

void Code::AddFunctionWithOperatorPython(wxue::string_view text)
{
    *this << '.';
    if (text.is_sameprefix("wx"))
    {
        *this << "wx." << text.substr(sizeof("wx") - 1);
    }
    else
    {
        *this += text;
    }
}

void Code::AddFunctionWithOperatorFortran(wxue::string_view text)
{
    // Fortran uses the C-wrapper calling convention: wx_button_set_label(button, ...)
    // The underscore connects to the preceding variable name (e.g., wx_button +
    // _set_label = wx_button_set_label)
    *this << '_' << ConvertToSnakeCase(text);
}

void Code::AddFunctionWithOperatorGo(wxue::string_view text)
{
    // Go uses .PascalCase method calls: button.SetLabel(...)
    *this << '.' << text;
}

void Code::AddFunctionWithOperatorJulia(wxue::string_view text)
{
    // Julia uses standalone snake_case functions with object as first argument:
    // set_status_text(frame, "Ready"). No operator prefix — the function name
    // stands alone.
    *this += ConvertToSnakeCase(text);
}

void Code::AddFunctionWithOperatorLua(wxue::string_view text)
{
    // LuaJIT calls a module-table member with the colon operator: `frame:SetTitle(text)`
    // (wxframe_gen.lua:79). Every one of the wrapper's 14,000-odd members is spelled in
    // PascalCase, so the text is emitted unchanged — the project's function_case setting cannot
    // be honored here because no snake_case member exists to call.
    *this << ':' << text;
}

void Code::AddFunctionWithOperatorTypeScript(wxue::string_view text)
{
    // TypeScript uses .PascalCase method calls: button.SetLabel(...)
    *this << '.' << text;
}

void Code::AddFunctionWithOperatorRust(wxue::string_view text)
{
    // kwxRust methods are inherent snake_case members invoked with '.' (frame.rs:107
    // `pub fn set_title`), so `button.SetLabel(` becomes `button.set_label(`. The caller's text
    // carries the trailing '(' (or the whole `Name(args)` tail), which ConvertToSnakeCase() would
    // drop, so only the identifier is converted and the remainder is appended unchanged.
    const size_t paren_pos = text.find('(');
    const wxue::string_view method = paren_pos == wxue::npos ? text : text.substr(0, paren_pos);
    *this << '.' << ConvertToSnakeCase(method);
    if (paren_pos != wxue::npos)
    {
        *this << text.substr(paren_pos);
    }
}

Code& Code::Add(wxue::string_view text)
{
    bool old_linebreak = m_auto_break;
    // Ruby changes the prefix to "Wx::", and Python changes it to "wx."
    // C++ uses the constant unmodified.
    //
    // "wx" is the shortest string that could be changed -- no single letter will ever be changed by
    // this function.
    if (is_cpp() || text.size() < (sizeof("wx") - 1))
    {
        CheckLineLength(text.size());
        *this += text;
        return *this;
    }

    // Handle language-specific transformations for Ruby and Python

    if (is_ruby())
    {
        if (!text.empty())
        {
            // Ruby doesn't like breaking the parenthesis for a function call onto the next
            // line, or the .new function
            if (text.front() == '.' || text.front() == '(')
            {
                old_linebreak = m_auto_break;
                m_auto_break = false;
            }
        }

        // Check for Ruby-specific constant mappings
        if (AddRubyConstant(text))
        {
            return *this;
        }
    }

    // Handle combined values separated by pipes
    if (text.find('|') != wxue::npos)
    {
        AddCombinedValues(text);
    }
    // Handle single wx-prefixed constants
    else if (text.is_sameprefix("wx") && !is_cpp())
    {
        AddWxPrefixedConstant(text);
    }
    else
    {
        CheckLineLength(text.size());
        *this += text;
    }

    // In case linebreak was shut off
    m_auto_break = old_linebreak;

    return *this;
}

// Helper method: Check if text matches a Ruby constant mapping
[[nodiscard]] bool Code::AddRubyConstant(wxue::string_view text)
{
    // Handle Ruby-specific constant mappings
    //
    // A wx constant whose C++ spelling is mixed-case (wxDefaultSize) has no such member in
    // wxRuby3 -- it is only defined under its upper-snake-case name -- so every one of them needs
    // an entry here. wxRuby3 defines DIR_DIALOG_DEFAULT_FOLDER_STR on Wx (dir_dialog.rb:29), and
    // Wx::DirDialogDefaultFolderStr raises NameError through Wx.const_missing.
    // wxRuby3 declares the ribbon constants only as scoped enum values nested in Wx::RBN
    // (RibbonButtonKind, RibbonBarOption, RibbonPanelOption); the flat `Wx::RIBBON_BUTTON_NORMAL`
    // spelling is not a real constant and resolves only through WxGlobalConstants.const_missing
    // when WX_GLOBAL_CONSTANTS is set. Emit the documented enum spellings instead.
    static constexpr frozen::map<std::string_view, std::string_view, 27> ruby_constant_map =
        frozen::make_map<std::string_view, std::string_view>(
            { { "wxEmptyString", "''" },
              { "wxDefaultCoord", "Wx::DEFAULT_COORD" },
              { "wxDefaultSize", "Wx::DEFAULT_SIZE" },
              { "wxDefaultPosition", "Wx::DEFAULT_POSITION" },
              { "wxNullBitmap", "Wx::NULL_BITMAP" },
              { "wxNullAnimation", "Wx::NULL_ANIMATION" },
              { "wxDirDialogDefaultFolderStr", "Wx::DIR_DIALOG_DEFAULT_FOLDER_STR" },
              { "wxRIBBON_BUTTON_NORMAL", "Wx::RBN::RibbonButtonKind::RIBBON_BUTTON_NORMAL" },
              { "wxRIBBON_BUTTON_DROPDOWN", "Wx::RBN::RibbonButtonKind::RIBBON_BUTTON_DROPDOWN" },
              { "wxRIBBON_BUTTON_HYBRID", "Wx::RBN::RibbonButtonKind::RIBBON_BUTTON_HYBRID" },
              { "wxRIBBON_BUTTON_TOGGLE", "Wx::RBN::RibbonButtonKind::RIBBON_BUTTON_TOGGLE" },
              { "wxRIBBON_BAR_DEFAULT_STYLE",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_DEFAULT_STYLE" },
              { "wxRIBBON_BAR_FOLDBAR_STYLE",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_FOLDBAR_STYLE" },
              { "wxRIBBON_BAR_SHOW_PAGE_LABELS",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_SHOW_PAGE_LABELS" },
              { "wxRIBBON_BAR_SHOW_PAGE_ICONS",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_SHOW_PAGE_ICONS" },
              { "wxRIBBON_BAR_FLOW_HORIZONTAL",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_FLOW_HORIZONTAL" },
              { "wxRIBBON_BAR_FLOW_VERTICAL",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_FLOW_VERTICAL" },
              { "wxRIBBON_BAR_SHOW_PANEL_EXT_BUTTONS",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_SHOW_PANEL_EXT_BUTTONS" },
              { "wxRIBBON_BAR_SHOW_PANEL_MINIMISE_BUTTONS",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_SHOW_PANEL_MINIMISE_BUTTONS" },
              { "wxRIBBON_BAR_SHOW_TOGGLE_BUTTON",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_SHOW_TOGGLE_BUTTON" },
              { "wxRIBBON_BAR_SHOW_HELP_BUTTON",
                "Wx::RBN::RibbonBarOption::RIBBON_BAR_SHOW_HELP_BUTTON" },
              { "wxRIBBON_PANEL_DEFAULT_STYLE",
                "Wx::RBN::RibbonPanelOption::RIBBON_PANEL_DEFAULT_STYLE" },
              { "wxRIBBON_PANEL_NO_AUTO_MINIMISE",
                "Wx::RBN::RibbonPanelOption::RIBBON_PANEL_NO_AUTO_MINIMISE" },
              { "wxRIBBON_PANEL_EXT_BUTTON",
                "Wx::RBN::RibbonPanelOption::RIBBON_PANEL_EXT_BUTTON" },
              { "wxRIBBON_PANEL_MINIMISE_BUTTON",
                "Wx::RBN::RibbonPanelOption::RIBBON_PANEL_MINIMISE_BUTTON" },
              { "wxRIBBON_PANEL_STRETCH", "Wx::RBN::RibbonPanelOption::RIBBON_PANEL_STRETCH" },
              { "wxRIBBON_PANEL_FLEXIBLE", "Wx::RBN::RibbonPanelOption::RIBBON_PANEL_FLEXIBLE" } });

    if (const auto* iter = ruby_constant_map.find(text); iter != ruby_constant_map.end())
    {
        *this += iter->second;
        return true;
    }
    return false;
}

// Helper method: Handle combined values separated by pipes (|)
Code& Code::AddCombinedValues(wxue::string_view text)
{
    // Lua has no bitwise-or operator, so a mask is the sum of its constants (`wx.EXPAND + wx.ALL`).
    // This is the shared path every `code.Add("wxA|wxB")` goes through, so the join must agree with
    // GenLuaJITFlagExpression() and with Code::Style(), which both use '+' for LuaJIT.
    const std::string_view separator = is_luajit() ? " + " : "|";
    bool initial_combined_value_set = false;
    const wxue::ViewVector multistr(text, "|", wxue::TRIM::both);
    for (auto& iter: multistr)
    {
        if (iter.empty())
        {
            continue;
        }
        if (initial_combined_value_set)
        {
            *this += separator;
        }
        if (iter.is_sameprefix("wx") && !is_cpp())
        {
            if (is_ruby() && AddRubyConstant(iter))
            {
                initial_combined_value_set = true;
                continue;
            }
            const std::string_view module_prefix =
                is_python() ? GetPythonConstantPrefix(iter) : std::string_view {};
            if (!module_prefix.empty())
            {
                CheckLineLength(module_prefix.size() + iter.size() - 2);
                *this << module_prefix << iter.substr(2);
            }
            else
            {
                CheckLineLength(m_language_wxPrefix.size() + iter.size() - 2);
                *this << m_language_wxPrefix << iter.substr(2);
                if (is_julia())
                {
                    // Every kwxJulia constant is a zero-argument function in the KwxFFI
                    // submodule, so each piece of a combined value is called.
                    *this += "()";
                }
            }
        }
        else
        {
            CheckLineLength(iter.size());
            *this += iter;
        }
        initial_combined_value_set = true;
    }
    return *this;
}

// Helper method: Handle wx-prefixed constants with language transformations
Code& Code::AddWxPrefixedConstant(wxue::string_view text)
{
    if (is_python())
    {
        const std::string_view module_prefix = GetPythonConstantPrefix(text);
        if (!module_prefix.empty())
        {
            CheckLineLength(module_prefix.size() + text.size() - 2);
            *this << module_prefix << text.substr(2);
            return *this;
        }
    }
    CheckLineLength(m_language_wxPrefix.size() + text.size() - 2);
    *this << m_language_wxPrefix << text.substr(2);
    if (is_julia())
    {
        // Every kwxJulia constant is a zero-argument function in the KwxFFI submodule
        // (constants_gen.jl: `ID_ANY() = ...`), so the member is called, not referenced.
        *this += "()";
    }
    return *this;
}

Code& Code::AddComment(std::string_view comment, bool force)
{
    if (!Project.AddOptionalComments() && !force)
    {
        return *this;
    }
    ASSERT(m_traits);
    Eol(eol_if_needed);
    *this << m_traits->line_comment << comment;
    Eol(eol_if_needed);

    return *this;
}

Code& Code::AddAuto()
{
    ASSERT(m_traits);
    // LuaJIT has no module-level member mechanism: a generated form is one chunk whose only export
    // is `M`, so every wrapper the form constructs is a local. A global would leak into the shared
    // `_G` and collide with the same-named control of another generated form loaded beside it.
    if (is_luajit() && !m_traits->local_var_keyword.empty())
    {
        *this += m_traits->local_var_keyword;
        return *this;
    }
    if (is_local_var() && !m_traits->local_var_keyword.empty())
    {
        *this += m_traits->local_var_keyword;
    }
    return *this;
}

Code& Code::AddConditionalAnd()
{
    ASSERT(m_traits);
    *this << m_traits->logical_and;
    return *this;
}

Code& Code::AddConditionalOr()
{
    ASSERT(m_traits);
    *this << m_traits->logical_or;
    return *this;
}

Code& Code::AddConstant(GenEnum::PropName prop_name, wxue::string_view short_name)
{
    return Add(m_node->as_constant(prop_name, short_name));
}

Code& Code::AddConstant(wxue::string_view text)
{
    if (is_cpp())
    {
        CheckLineLength(text.size());
        *this += text;
        return *this;
    }

    return Add(text);
}

void Code::AddPublicRubyMembers()
{
    ASSERT(is_ruby());
    std::set<wxue::string> public_members;
    auto FindPublicMembers = [&](Node* node, auto&& FindPublicMembers) -> void
    {
        if (node->HasProp(prop_var_name) && node->as_string(prop_class_access) == "public:")
        {
            public_members.insert(wxue::string(":") << node->get_NodeName(get_language()));
        }
        if (node->get_ChildCount())
        {
            for (const auto& child: node->get_ChildNodePtrs())
            {
                FindPublicMembers(child.get(), FindPublicMembers);
            }
        }
    };

    FindPublicMembers(m_node, FindPublicMembers);

    if (!public_members.empty())
    {
        Indent(1);
        Tab() << "attr_accessor ";
        bool is_first = true;
        for (const auto& member: public_members)
        {
            if (!is_first)
            {
                *this << ", ";
            }
            *this << member;
            CheckLineLength();
            is_first = false;
        }
        ResetIndent();
        Eol();
    }
}

Code& Code::AddType(wxue::string_view text)
{
    if (is_cpp() || text.size() < 3)
    {
        CheckLineLength(text.size());
        *this += text;
    }
    else if (is_ruby())
    {
        const wxue::string new_text = ConvertToUpperSnakeCase(text.substr(2));
        CheckLineLength(sizeof("Wx::") + new_text.size());
        *this << "Wx::" << new_text;
    }
    else
    {
        CheckLineLength(m_language_classPrefix.size() + text.size() - 2);
        *this << m_language_classPrefix << text.substr(2);
    }

    return *this;
}
