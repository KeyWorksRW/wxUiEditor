/////////////////////////////////////////////////////////////////////////////
// Purpose:   Code::Gen() functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2022-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [09-28-2026]

#include <array>
#include <charconv>  // for std::to_chars()

#include "code.h"

#include "ffi_names.h"   // GetLuaJITFormVar
#include "ffi_roles.h"   // GetFfiClassName
#include "gen_common.h"  // GetFortranFlagExpression
#include "utils.h"       // ConvertToSnakeCase

#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

// Defined below with the other font helpers; SetFontOnControl() needs them before that point.
static void EmitFfiSetFont(Code& code, wxue::string_view font_function,
                           std::string_view font_value);
[[nodiscard]] static std::string FfiFontFromInfo(GenLang language);

Code& Code::GenFont(GenEnum::PropName prop_name, wxue::string_view font_function)
{
    const FontProperty fontprop(m_node->get_PropPtr(prop_name));
    if (fontprop.isDefGuiFont())
    {
        GenDefGuiFont(fontprop, font_function);
    }
    else  // not isDefGuiFont()
    {
        GenFontInfoCode(fontprop);
        Eol(eol_if_needed);
        ApplyFontToControl(font_function);
        CloseFontBrace();
    }

    return *this;
}

void Code::GenColourValue(wxue::string_view colour_str, GenEnum::PropName prop_name)
{
    if (colour_str.starts_with("wx"))
    {
        Class("wxSystemSettings").ClassMethod("GetColour(").Add(colour_str) += ")";
    }
    else if (colour_str.starts_with('#'))
    {
        Object("wxColour").QuotedString(colour_str) += ')';
    }
    else
    {
        // This handles older project versions, and hand-edited project files
        const wxColour colour = m_node->as_wxColour(prop_name);
        Object("wxColour").QuotedString(colour.GetAsString(wxC2S_HTML_SYNTAX).ToStdString()) += ')';
    }
}

void Code::GenSetColourFunction(wxue::string_view function_name, bool for_property_sheet)
{
    if (m_node->is_Form())
    {
        if (for_property_sheet)
        {
            FormFunction("GetBookCtrl()").Function(function_name);
        }
        else
        {
            FormFunction(function_name);
        }
    }
    else
    {
        NodeName().Function(function_name);
    }
}

// The FFI wrappers take a colour object, never a `wxSystemSettings::GetColour()` expression, so the
// value is materialized into a local and then handed to the setter. Each call form below is the
// compiled corpus spelling for that binding:
//   Go         SystemSettingsGetColour returns an owned *Colour (functions_gen.go:1111) and
//              NewColourUTF8 an owned *Colour (colour_gen.go:149)
//   TypeScript wxSystemSettings_GetColour fills a wxColour (caret.kwxts:693-698)
//   Julia      wxSystemSettings_GetColour fills a wxColour (caret.jl:478)
//   LuaJIT     wx_classes.wxSystemSettings.GetColour fills a wxColour (caret.lua:332-335)
//   Rust       SystemSettings::get_colour takes &impl WxColour (system_settings.rs:51)
//   Fortran    kwx_system_settings_get_colour returns an owned wxcolour_t
//              (wx_free_functions.f90:1483); the local is declared inside a BLOCK construct so the
//              form-wide declaration collector only needs the modules registered (gen_fortran.cpp).
static void EmitFfiColourSetting(Code& code, GenEnum::PropName colour_prop, bool is_foreground)
{
    const Node* node = code.node();
    const std::string colour_value(node->as_string(colour_prop));
    const bool is_system_colour = colour_value.starts_with("wx");
    const std::string stmt_end(code.get_traits().stmt_end);

    // The wrapper's system-colour constant, or the literal the property holds. A named colour is
    // normalized to HTML syntax the way GenColourValue() does, because every wrapper's UTF8 factory
    // accepts the same spelling.
    std::string constant_or_hex;
    if (is_system_colour)
    {
        std::string name(colour_value);
        name.erase(0, 2);
        constant_or_hex = code.FfiConstant(name);
    }
    else if (colour_value.starts_with('#'))
    {
        constant_or_hex = code.FfiStringLiteral(colour_value);
    }
    else
    {
        // Older projects store a colour name rather than a hex value.
        const wxColour colour = node->as_wxColour(colour_prop);
        constant_or_hex =
            code.FfiStringLiteral(colour.GetAsString(wxC2S_HTML_SYNTAX).ToStdString());
    }

    // The receiver the setter is called on (the form's own window for a form, else the node), and a
    // distinct stem for the temporary colour local. The Go form receiver is a struct field path
    // (state.frame), so the temp cannot be named after it verbatim.
    std::string receiver;
    std::string temp_stem;
    if (code.is_go())
    {
        receiver =
            node->is_Form() ? GetGoFormReceiver(code.node()) : FfiLocalName(node, GenLang::go);
        temp_stem = node->is_Form() ? "form" : receiver;
    }
    else if (code.is_typescript())
    {
        receiver = node->is_Form() ? GetTypeScriptFormVar(code.node()) :
                                     FfiLocalName(node, GenLang::typescript);
        temp_stem = receiver;
    }
    else if (code.is_rust())
    {
        receiver =
            node->is_Form() ? GetRustFormVar(code.node()) : FfiLocalName(node, GenLang::rust);
        temp_stem = receiver;
    }
    else if (code.is_julia())
    {
        receiver =
            node->is_Form() ? GetJuliaFormVar(code.node()) : FfiLocalName(node, GenLang::julia);
        temp_stem = receiver;
    }
    else if (code.is_luajit())
    {
        receiver =
            node->is_Form() ? GetLuaJITFormVar(code.node()) : FfiLocalName(node, GenLang::luajit);
        temp_stem = receiver;
    }
    else
    {
        // Fortran: the local lives inside its own BLOCK, so one fixed spelling cannot collide.
        receiver =
            node->is_Form() ? GetFortranFormVar(code.node()) : FfiLocalName(node, GenLang::fortran);
        temp_stem = receiver;
    }

    const std::string suffix = is_foreground ? "Foreground" : "Background";

    if (code.is_fortran())
    {
        const std::string setter =
            is_foreground ? "wx_window_set_foreground_colour" : "wx_window_set_background_colour";
        code.Str("block")
            .Eol()
            .Tab()
            .Str("type(wxcolour_t) :: colour_value")
            .Eol()
            .Tab()
            .Str("logical :: colour_ok")
            .Eol()
            .Tab()
            .Str("colour_value = ")
            .Str(is_system_colour ? "kwx_system_settings_get_colour(" : "wx_colour_create_utf8(")
            .Str(constant_or_hex)
            .Str(")")
            .Eol()
            .Tab()
            .Str("colour_ok = ")
            .Str(setter)
            .Str("(")
            .Str(receiver)
            .Str(", colour_value)")
            .Eol()
            .Tab()
            .Str("call wx_colour_delete(colour_value)")
            .Eol()
            .Str("end block");
        return;
    }

    if (code.is_go())
    {
        // background := wx.SystemSettingsGetColour(wx.SYS_COLOUR_BTNFACE)
        // page.SetBackgroundColour(background.Ptr())
        // background.Delete()
        code.Str(temp_stem).Str(suffix).Str(" := ");
        if (is_system_colour)
        {
            code.Str("wx.SystemSettingsGetColour(").Str(constant_or_hex).Str(")");
        }
        else
        {
            code.Str("wx.NewColourUTF8(").Str(constant_or_hex).Str(")");
        }
        code.Eol()
            .Str(receiver)
            .Str(is_foreground ? ".SetForegroundColour(" : ".SetBackgroundColour(")
            .Str(temp_stem)
            .Str(suffix)
            .Str(".Ptr())")
            .Eol()
            .Str(temp_stem)
            .Str(suffix)
            .Str(".Delete()");
        return;
    }

    if (code.is_rust())
    {
        // let page_background = Colour::create_empty();
        // SystemSettings::get_colour(constants::SYS_COLOUR_BTNFACE(), &page_background);
        // page.set_background_colour(&page_background);
        const std::string temp = temp_stem + "_" + (is_foreground ? "foreground" : "background");
        code.Str("let ").Str(temp).Str(" = ");
        if (is_system_colour)
        {
            code.Str("Colour::create_empty()");
        }
        else
        {
            code.Str("Colour::create_utf8(").Str(constant_or_hex).Str(")");
        }
        code.Str(stmt_end);
        if (is_system_colour)
        {
            // SystemSettings::get_colour takes a &impl WxColour it fills in place, so only a system
            // colour needs the two-step form; a named colour is already built above.
            code.Eol()
                .Str("SystemSettings::get_colour(")
                .Str(constant_or_hex)
                .Str(", &")
                .Str(temp)
                .Str(")")
                .Str(stmt_end);
        }
        code.Eol()
            .Str(receiver)
            .Str(is_foreground ? ".set_foreground_colour(&" : ".set_background_colour(&")
            .Str(temp)
            .Str(")")
            .Str(stmt_end);
        return;
    }

    if (code.is_typescript())
    {
        // const pageBackground = createWxColourEmpty();
        // if (pageBackground) {
        //   wxSystemSettings_GetColour(SYS_COLOUR_BTNFACE, pageBackground.ptr);
        //   page.SetBackgroundColour(pageBackground.ptr);
        //   pageBackground.Delete();
        // }
        const std::string temp = temp_stem + suffix;
        code.Str("const ").Str(temp).Str(" = ");
        if (is_system_colour)
        {
            code.Str("createWxColourEmpty()");
        }
        else
        {
            code.Str("createWxColourUTF8(createWxString(").Str(constant_or_hex).Str(").ptr)");
        }
        code.Str(stmt_end).Eol().Str("if (").Str(temp).Str(") {");
        if (is_system_colour)
        {
            code.Eol()
                .Tab()
                .Str("wxSystemSettings_GetColour(")
                .Str(constant_or_hex)
                .Str(", ")
                .Str(temp)
                .Str(".ptr)")
                .Str(stmt_end);
        }
        code.Eol()
            .Tab()
            .Str(receiver)
            .Str(is_foreground ? ".SetForegroundColour(" : ".SetBackgroundColour(")
            .Str(temp)
            .Str(".ptr)")
            .Str(stmt_end)
            .Eol()
            .Tab()
            .Str(temp)
            .Str(".Delete()")
            .Str(stmt_end)
            .Eol()
            .Str("}");
        return;
    }

    if (code.is_luajit())
    {
        // local pageBackground = wx_classes.wxColour.CreateEmpty()
        // wx_classes.wxSystemSettings.GetColour(wx.SYS_COLOUR_BTNFACE, pageBackground)
        // page:SetBackgroundColour(pageBackground)
        // pageBackground:Delete()
        const std::string temp = temp_stem + suffix;
        code.Str("local ").Str(temp).Str(" = ");
        if (is_system_colour)
        {
            code.Str("wx_classes.wxColour.CreateEmpty()");
        }
        else
        {
            code.Str("wx_classes.wxColour.CreateUTF8(").Str(constant_or_hex).Str(")");
        }
        if (is_system_colour)
        {
            code.Eol()
                .Str("wx_classes.wxSystemSettings.GetColour(")
                .Str(constant_or_hex)
                .Str(", ")
                .Str(temp)
                .Str(")");
        }
        code.Eol()
            .Str(receiver)
            .Str(is_foreground ? ":SetForegroundColour(" : ":SetBackgroundColour(")
            .Str(temp)
            .Str(")")
            .Eol()
            .Str(temp)
            .Str(":Delete()");
        return;
    }

    // Julia: the factories and setters are receiver-first free functions.
    // page_background = wxColour()
    // wxSystemSettings_GetColour(KwxFFI.SYS_COLOUR_BTNFACE(), page_background)
    // set_background_colour(page, page_background)
    const std::string temp = temp_stem + (is_foreground ? "_foreground" : "_background");
    code.Str(temp).Str(" = ");
    if (is_system_colour)
    {
        code.Str("wxColour()");
    }
    else
    {
        code.Str("wxColour_CreateUTF8(").Str(constant_or_hex).Str(")");
    }
    if (is_system_colour)
    {
        code.Eol()
            .Str("wxSystemSettings_GetColour(")
            .Str(constant_or_hex)
            .Str(", ")
            .Str(temp)
            .Str(")");
    }
    code.Eol()
        .Str(is_foreground ? "set_foreground_colour(" : "set_background_colour(")
        .Str(receiver)
        .Str(", ")
        .Str(temp)
        .Str(")");
}

void Code::GenFontColourSettings()
{
    const Node* node = m_node;
    if (HasValue(prop_font))
    {
        GenFont();
    }

    if (is_ffi())
    {
        // The FFI wrappers never accept the C++ `wxSystemSettings::GetColour(...)` expression, so a
        // colour property is materialized into a local first (GenColourValue() would emit
        // `wx.SystemSettings.GetColour(...)`, which no binding declares).
        if (!node->as_string(prop_foreground_colour).empty())
        {
            Eol(eol_if_needed);
            EmitFfiColourSetting(*this, prop_foreground_colour, true);
        }
        if (!node->as_string(prop_background_colour).empty())
        {
            Eol(eol_if_needed);
            EmitFfiColourSetting(*this, prop_background_colour, false);
        }
        return;
    }

    if (const auto& fg_clr = node->as_string(prop_foreground_colour); !fg_clr.empty())
    {
        Eol(eol_if_needed);
        GenSetColourFunction("SetForegroundColour(", m_node->is_Gen(gen_wxPropertySheetDialog));
        GenColourValue(fg_clr, prop_foreground_colour);
        EndFunction();
    }

    if (const auto& bg_clr = node->as_string(prop_background_colour); !bg_clr.empty())
    {
        Eol(eol_if_needed);
        GenSetColourFunction("SetBackgroundColour(", false);
        GenColourValue(bg_clr, prop_background_colour);
        EndFunction();

        // For background color, set both the background of the dialog and the background of the
        // book control
        if (m_node->is_Gen(gen_wxPropertySheetDialog))
        {
            FormFunction("GetBookCtrl()").Function("SetBackgroundColour(");
            GenColourValue(bg_clr, prop_background_colour);
            EndFunction();
        }
    }
}

Code& Code::GenSizerFlags()
{
    // wxSizerFlags functions are chained together, so we don't want to break them. Instead,
    // shut off auto_break and then restore it when we are done, after which we can check whether
    // or note the entire wxSizerFlags() statement needs to be broken.

    const bool save_auto_break = m_auto_break;
    m_auto_break = false;
    const size_t cur_pos = size();

    Add("wxSizerFlags");
    if (m_traits && !m_traits->construction_suffix.empty())
    {
        Add(m_traits->construction_suffix);
    }

    if (const auto& prop = m_node->as_string(prop_proportion); prop != "0")
    {
        *this << '(' << prop << ')';
    }
    else if (!m_traits ||
             !m_traits->removes_empty_parens)  // Don't use empty () for languages that remove them
    {
        *this << "()";
    }

    if (const auto& prop = m_node->as_string(prop_alignment); !prop.empty())
    {
        ProcessAlignmentFlags(prop);
    }

    if (const auto& prop = m_node->as_string(prop_flags); !prop.empty())
    {
        ProcessSizerFlags(prop);
    }

    if (const auto& prop = m_node->as_string(prop_borders); !prop.empty())
    {
        ProcessBorderFlags(prop, m_node->as_int(prop_border_size));
    }

    m_auto_break = save_auto_break;

    if (m_auto_break && size() > m_break_at)
    {
        InsertLineBreak(cur_pos);
    }

    return *this;
}

void Code::ProcessAlignmentFlags(const wxue::string& prop)
{
    // Invariant: GenSizerFlags() is only invoked for nodes that have a parent, but guard against
    // a null parent anyway to avoid dereferencing it.
    const Node* parent = m_node->get_Parent();

    if (prop.contains("wxALIGN_CENTER_HORIZONTAL") && prop.contains("wxALIGN_CENTER_VERTICAL"))
    {
        // Both centering bits are wxALIGN_CENTER, so Center() is the right call. This case must be
        // tested before the single-bit branches below, otherwise the horizontal bit wins and the
        // vertical centering is silently dropped for grid sizer parents.
        SizerFlagsFunction("Center") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    else if (prop.contains("wxALIGN_CENTER_HORIZONTAL") &&
             (parent && (parent->is_Gen(gen_wxGridSizer) || parent->is_Gen(gen_wxFlexGridSizer) ||
                         parent->is_Gen(gen_wxGridBagSizer))))
    {
        SizerFlagsFunction("CenterHorizontal") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    else if (prop.contains("wxALIGN_CENTER_VERTICAL") &&
             (parent && (parent->is_Gen(gen_wxGridSizer) || parent->is_Gen(gen_wxFlexGridSizer) ||
                         parent->is_Gen(gen_wxGridBagSizer))))
    {
        SizerFlagsFunction("CenterVertical") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    else if (prop.contains("wxALIGN_CENTER"))
    {
        // Note that CenterHorizontal() and CenterVertical() generate an assert if you try to
        // use one that is invalid if the sizer parent's orientation doesn't support it.
        // Center() just works without the assertion check.
        SizerFlagsFunction("Center") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }

    if (prop.contains("wxALIGN_LEFT"))
    {
        SizerFlagsFunction("Left") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    else if (prop.contains("wxALIGN_RIGHT"))
    {
        SizerFlagsFunction("Right") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }

    if (prop.contains("wxALIGN_TOP"))
    {
        SizerFlagsFunction("Top") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    else if (prop.contains("wxALIGN_BOTTOM"))
    {
        SizerFlagsFunction("Bottom") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
}

void Code::ProcessSizerFlags(const wxue::string& prop)
{
    if (prop.contains("wxEXPAND"))
    {
        SizerFlagsFunction("Expand") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    if (prop.contains("wxSHAPED"))
    {
        SizerFlagsFunction("Shaped") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    if (prop.contains("wxFIXED_MINSIZE"))
    {
        SizerFlagsFunction("FixedMinSize") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
    if (prop.contains("wxRESERVE_SPACE_EVEN_IF_HIDDEN"))
    {
        SizerFlagsFunction("ReserveSpaceEvenIfHidden") += ')';
        if (m_traits && m_traits->removes_empty_parens)
        {
            // Language style guidelines are to eliminate empty parenthesis
            pop_back();
            pop_back();
        }
    }
}

void Code::ProcessBorderFlags(const wxue::string& prop, int border_size)
{
    if (prop.contains("wxALL"))
    {
        if (border_size == 5)
        {
            SizerFlagsFunction("Border").Add("wxALL").Str(")");
        }
        else if (border_size == 10)
        {
            SizerFlagsFunction("DoubleBorder").Add("wxALL").Str(")");
        }
        else if (border_size == 15)
        {
            SizerFlagsFunction("TripleBorder").Add("wxALL").Str(")");
        }
        else
        {
            SizerFlagsFunction("Border").Add("wxALL").Comma();
            BorderSize() += ')';
        }
    }
    else
    {
        SizerFlagsFunction("Border");
        std::string border_flags;

        if (prop.contains("wxLEFT"))
        {
            if (!border_flags.empty())
            {
                border_flags += '|';
            }
            border_flags += m_language_wxPrefix;
            border_flags += "LEFT";
        }
        if (prop.contains("wxRIGHT"))
        {
            if (!border_flags.empty())
            {
                border_flags += '|';
            }
            border_flags += m_language_wxPrefix;
            border_flags += "RIGHT";
        }
        if (prop.contains("wxTOP"))
        {
            if (!border_flags.empty())
            {
                border_flags += '|';
            }
            border_flags += m_language_wxPrefix;
            border_flags += "TOP";
        }
        if (prop.contains("wxBOTTOM"))
        {
            if (!border_flags.empty())
            {
                border_flags += '|';
            }
            border_flags += m_language_wxPrefix;
            border_flags += "BOTTOM";
        }
        if (border_flags.empty())
        {
            border_flags = "0";
        }

        *this << border_flags << ", ";
        if (border_size == 5)
        {
            if (is_cpp())
            {
                *this += "wxSizerFlags::GetDefaultBorder())";
            }
            else if (is_ruby())
            {
                // Derive the wx prefix and snake_case method name from language traits rather
                // than hardcoding them, so the branch stays in sync with m_language_wxPrefix.
                *this << m_language_wxPrefix << "SizerFlags.get_default_border)";
            }
            else
            {
                *this << m_language_wxPrefix << "SizerFlags.GetDefaultBorder())";
            }
        }
        else
        {
            BorderSize() += ')';
        }
    }
}

void Code::GenWindowSettings()
{
    GenExtraStyle();
    GenDisabledState();
    GenHiddenState();
    GenMinMaxSize();
    GenWindowVariant();
    GenTooltipAndHelp();
    GenFontColourSettings();
}

void Code::GenExtraStyle()
{
    if (!HasValue(prop_window_extra_style))
    {
        return;
    }

    if (is_fortran())
    {
        // kwxFortran: call wx_window_set_extra_style(obj,
        //     int(ior(wx_window_get_extra_style(obj), <style>), kind=c_long)) (wx_window.f90:2246,
        // wx_window.f90:792). The setter's dummy is integer(c_long) while the getter returns
        // integer(c_int), so the combined mask is converted explicitly.
        const std::string style_expression =
            GetFortranFlagExpression(*this, m_node->as_string(prop_window_extra_style));
        Eol(eol_if_empty)
            .Str("call wx_window_set_extra_style(")
            .NodeName()
            .Str(", int(ior(wx_window_get_extra_style(")
            .NodeName()
            .Str("), ")
            .Str(style_expression.empty() ? "0" : style_expression)
            .Str("), kind=c_long)")
            .EndFunction();
        return;
    }

    if (is_julia())
    {
        // kwxJulia: set_extra_style!(obj, get_extra_style(obj) | <style>) (wxwindow_gen.jl:1549).
        // The extra style value is a combined wx flag list, so each piece is spelled as a
        // zero-argument KwxFFI constant function and joined with ` | `.
        std::string style_expression;
        const wxue::ViewVector parts(m_node->as_string(prop_window_extra_style), "|",
                                     wxue::TRIM::both);
        for (const auto& part: parts)
        {
            if (part.empty())
            {
                continue;
            }
            std::string name(part);
            if (name.starts_with("wx"))
            {
                name.erase(0, 2);
            }
            if (!style_expression.empty())
            {
                style_expression += " | ";
            }
            style_expression += FfiConstant(name);
        }
        if (style_expression.empty())
        {
            style_expression = "0";
        }

        Eol(eol_if_empty)
            .Str("set_extra_style!(")
            .NodeName()
            .Str(", get_extra_style(")
            .NodeName()
            .Str(") | ")
            .Str(style_expression)
            .EndFunction();
        return;
    }

    CallNodeOrFormFunction("SetExtraStyle(");
    Add(prop_window_extra_style).EndFunction();
}

void Code::GenDisabledState()
{
    if (IsTrue(prop_disabled))
    {
        Eol(eol_if_empty);
        if (is_julia())
        {
            // kwxJulia: enable(obj, false) -- a Bool-returning member, so no `!` suffix
            // (wxwindow_gen.jl:1076).
            Str("enable(").NodeName().Str(", false");
            EndFunction();
            return;
        }
        if (is_fortran())
        {
            // wx_window_enable() returns a logical, so Fortran cannot discard it:
            // ignored_result = wx_window_enable(obj, .false.) (wx_window.f90:1701).
            Str("ignored_result = wx_window_enable(").NodeName().Str(", .false.)");
            return;
        }
        if (is_luajit() && m_node->is_Form())
        {
            // A form has no receiver-less call: `frame:Enable(false)` (wxwindow_gen.lua:809).
            Str(GetLuaJITFormVar(m_node)).Function("Enable(");
            False().EndFunction();
            return;
        }
        CallNodeOrFormFunction("Enable(");
        False().EndFunction();
    }
}

void Code::GenHiddenState()
{
    if (IsTrue(prop_hidden))
    {
        Eol(eol_if_empty);
        if (is_julia())
        {
            // kwxJulia: hide(obj) -- a Bool-returning member (wxwindow_gen.jl:1345).
            Str("hide(").NodeName();
            EndFunction();
            return;
        }
        if (is_fortran())
        {
            // wx_window_hide() returns a logical, so Fortran cannot discard it:
            // ignored_result = wx_window_hide(obj) (wx_window.f90:2020).
            Str("ignored_result = wx_window_hide(").NodeName().Str(")");
            return;
        }
        if (is_luajit() && m_node->is_Form())
        {
            // A form has no receiver-less call: `frame:Hide()` (wxwindow_gen.lua:1011).
            Str(GetLuaJITFormVar(m_node)).Function("Hide(");
            EndFunction();
            return;
        }
        CallNodeOrFormFunction("Hide(");
        EndFunction();
    }
}

void Code::GenMinMaxSize()
{
    const bool allow_minmax =
        !m_node->is_Form() || m_node->is_Gen(gen_PanelForm) || m_node->is_Gen(gen_wxToolBar);

    if (is_fortran())
    {
        // kwxFortran is receiver-first: call wx_window_set_min_size(obj, width, height)
        // (wx_window.f90:2338) and wx_window_set_max_size (wx_window.f90:2345). allow_minmax is
        // true only for a form (gen_PanelForm) and a toolbar; a form's receiver is its declared
        // `form_window` local, not the class name NodeName() would write.
        std::string receiver(GetFortranFormVar(m_node));
        if (!m_node->is_Form())
        {
            Code name(m_node, m_language);
            name.NodeName();
            receiver = name.GetCode().ToStdString();
        }
        if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
        {
            const wxSize min_size = m_node->as_wxSize(prop_minimum_size);
            Eol(eol_if_empty);
            Str("call wx_window_set_min_size(")
                .Str(receiver)
                .Comma()
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        if (allow_minmax && m_node->as_wxSize(prop_maximum_size) != wxDefaultSize)
        {
            const wxSize max_size = m_node->as_wxSize(prop_maximum_size);
            Eol(eol_if_empty);
            Str("call wx_window_set_max_size(")
                .Str(receiver)
                .Comma()
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        return;
    }

    if (is_julia())
    {
        // kwxJulia is receiver-first and takes two integers: set_min_size!(obj, width, height)
        // (wxwindow_gen.jl:1625). allow_minmax is false for a form, so the receiver is always the
        // node itself (the form's own minimum size is emitted by FrameCommon/DialogForm).
        if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
        {
            const wxSize min_size = m_node->as_wxSize(prop_minimum_size);
            Eol(eol_if_empty);
            Str("set_min_size!(").NodeName().Comma().itoa(min_size.x).Comma().itoa(min_size.y);
            EndFunction();
        }
        if (allow_minmax && m_node->as_wxSize(prop_maximum_size) != wxDefaultSize)
        {
            const wxSize max_size = m_node->as_wxSize(prop_maximum_size);
            Eol(eol_if_empty);
            Str("set_max_size!(").NodeName().Comma().itoa(max_size.x).Comma().itoa(max_size.y);
            EndFunction();
        }
        return;
    }

    if (is_typescript())
    {
        // kwxTypeScript's SetMinSize/SetMaxSize take two integers, not a wxSize. allow_minmax is
        // false for a form, so the receiver is always the node itself (the form's own minimum size
        // is emitted by FrameCommon/DialogForm after the children are built).
        if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
        {
            const wxSize min_size = m_node->as_wxSize(prop_minimum_size);
            Eol(eol_if_empty);
            NodeName().Str(".SetMinSize(");
            itoa(min_size.x).Comma().itoa(min_size.y).EndFunction();
        }
        if (allow_minmax && m_node->as_wxSize(prop_maximum_size) != wxDefaultSize)
        {
            const wxSize max_size = m_node->as_wxSize(prop_maximum_size);
            Eol(eol_if_empty);
            NodeName().Str(".SetMaxSize(");
            itoa(max_size.x).Comma().itoa(max_size.y).EndFunction();
        }
        return;
    }

    if (is_go())
    {
        // kwxGO's SetMinSize/SetMaxSize take two integers, not a wxSize.
        if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
        {
            const wxSize min_size = m_node->as_wxSize(prop_minimum_size);
            Eol(eol_if_empty);
            CallNodeOrFormFunction("SetMinSize(");
            itoa(min_size.x).Comma().itoa(min_size.y).EndFunction();
        }
        if (allow_minmax && m_node->as_wxSize(prop_maximum_size) != wxDefaultSize)
        {
            const wxSize max_size = m_node->as_wxSize(prop_maximum_size);
            Eol(eol_if_empty);
            CallNodeOrFormFunction("SetMaxSize(");
            itoa(max_size.x).Comma().itoa(max_size.y).EndFunction();
        }
        return;
    }

    if (is_rust())
    {
        // kwxRust's set_min_size/set_max_size take a wx::support::Size by value
        // (window.rs:1540/1544). allow_minmax is false for a form, so the receiver is always the
        // node itself; a form's own minimum size is emitted by FrameCommon/DialogForm.
        if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
        {
            const wxSize min_size = m_node->as_wxSize(prop_minimum_size);
            Eol(eol_if_empty);
            NodeName()
                .Str(".set_min_size(wx::support::Size { width: ")
                .itoa(min_size.x)
                .Str(", height: ")
                .itoa(min_size.y)
                .Str(" })")
                .Str(m_traits->stmt_end);
        }
        if (allow_minmax && m_node->as_wxSize(prop_maximum_size) != wxDefaultSize)
        {
            const wxSize max_size = m_node->as_wxSize(prop_maximum_size);
            Eol(eol_if_empty);
            NodeName()
                .Str(".set_max_size(wx::support::Size { width: ")
                .itoa(max_size.x)
                .Str(", height: ")
                .itoa(max_size.y)
                .Str(" })")
                .Str(m_traits->stmt_end);
        }
        return;
    }

    if (is_luajit())
    {
        // kwxLuaJIT's Window:SetMinSize/SetMaxSize take two integers, not a wxSize
        // (wxwindow_gen.lua:1199/1203). A form is skipped here: its receiver is the form variable
        // (`panel` for a PanelForm), which PanelFormGenerator::AfterChildrenCode/FrameCommon emits
        // after the children exist, and NodeName() would spell the form's class name instead.
        if (m_node->is_Form())
        {
            return;
        }
        if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
        {
            const wxSize min_size = m_node->as_wxSize(prop_minimum_size);
            Eol(eol_if_empty);
            NodeName()
                .Function("SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        if (allow_minmax && m_node->as_wxSize(prop_maximum_size) != wxDefaultSize)
        {
            const wxSize max_size = m_node->as_wxSize(prop_maximum_size);
            Eol(eol_if_empty);
            NodeName()
                .Function("SetMaxSize(")
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        return;
    }

    if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
    {
        Eol(eol_if_empty);
        CallNodeOrFormFunction("SetMinSize(");
        WxSize(prop_minimum_size).EndFunction();
    }

    if (allow_minmax && m_node->as_wxSize(prop_maximum_size) != wxDefaultSize)
    {
        Eol(eol_if_empty);
        CallNodeOrFormFunction("SetMaxSize(");
        WxSize(prop_maximum_size).EndFunction();
    }
}

void Code::GenWindowVariant()
{
    if (!m_node->is_Form() && !m_node->is_PropValue(prop_variant, "normal"))
    {
        const char* variant_name = nullptr;
        if (m_node->is_PropValue(prop_variant, "small"))
        {
            variant_name = "WINDOW_VARIANT_SMALL";
        }
        else if (m_node->is_PropValue(prop_variant, "mini"))
        {
            variant_name = "WINDOW_VARIANT_MINI";
        }
        else if (m_node->is_PropValue(prop_variant, "large"))
        {
            variant_name = "WINDOW_VARIANT_LARGE";
        }
        else
        {
            // Unrecognized variant — do not guess; skip emitting the call entirely.
            ASSERT_MSG(false, "unexpected prop_variant value");
            return;
        }

        if (is_julia())
        {
            // kwxJulia: set_window_variant!(obj, variant) (wxwindow_gen.jl:125).
            Eol(eol_if_empty)
                .Str("set_window_variant!(")
                .NodeName()
                .Comma()
                .Str(FfiConstant(variant_name))
                .EndFunction();
            return;
        }
        if (is_fortran())
        {
            // kwxFortran: void member is a subroutine, receiver first:
            // call wx_window_set_window_variant(obj, wxWINDOW_VARIANT_SMALL())
            // (wx_window.f90:553).
            Eol(eol_if_empty)
                .Str("call wx_window_set_window_variant(")
                .NodeName()
                .Comma()
                .Str(FfiConstant(variant_name))
                .EndFunction();
            return;
        }

        Eol(eol_if_empty).NodeName().Function("SetWindowVariant(");
        Add(std::string("wx") + variant_name);
        EndFunction();
    }
}

void Code::GenTooltipAndHelp()
{
    const Node* parent = m_node->get_Parent();
    // wxAuiNotebook uses page tooltips for the tabs, so it should be ignored when generating
    // the page code.
    if (HasValue(prop_tooltip) && (!parent || !parent->is_Gen(gen_wxAuiNotebook)))
    {
        Eol(eol_if_empty);
        if (is_julia())
        {
            // set_tool_tip!(obj, tip) -- receiver first (wxwindow_gen.jl:1651).
            Str("set_tool_tip!(").NodeName().Comma().QuotedString(prop_tooltip).EndFunction();
        }
        else if (is_fortran())
        {
            // Subroutine, receiver first: call wx_window_set_tool_tip(obj, "tip")
            // (wx_window.f90:2362).
            Str("call wx_window_set_tool_tip(")
                .NodeName()
                .Comma()
                .QuotedString(prop_tooltip)
                .EndFunction();
        }
        else
        {
            CallNodeOrFormFunction("SetToolTip(");
            QuotedString(prop_tooltip).EndFunction();
        }
    }

    if (HasValue(prop_context_help))
    {
        Eol(eol_if_empty);
        if (is_julia())
        {
            // set_help_text!(obj, text) -- receiver first (wxwindow_gen.jl:709).
            Str("set_help_text!(").NodeName().Comma().QuotedString(prop_context_help).EndFunction();
        }
        else if (is_fortran())
        {
            // Subroutine, receiver first: call wx_window_set_help_text(obj, "text")
            // (wx_window.f90:1249).
            Str("call wx_window_set_help_text(")
                .NodeName()
                .Comma()
                .QuotedString(prop_context_help)
                .EndFunction();
        }
        else
        {
            CallNodeOrFormFunction("SetHelpText(");
            QuotedString(prop_context_help).EndFunction();
        }
    }
}

void Code::CallNodeOrFormFunction(wxue::string_view function_name)
{
    if (m_node->is_Form())
    {
        FormFunction(function_name);
    }
    else
    {
        NodeName().Function(function_name);
    }
}

void Code::GenDefGuiFont(const FontProperty& fontprop, wxue::string_view font_function)
{
    const char* const font_var_name = "font";

    OpenFontBrace();
    if (is_cpp())
    {
        Add("wxFont font(");
    }
    else
    {
        Add("font").CreateClass(false, "wxFont");
    }
    Class("wxSystemSettings").ClassMethod("GetFont(").Add("wxSYS_DEFAULT_GUI_FONT").Str(")");
    EndFunction();

    // Apply font property modifications
    if (fontprop.GetSymbolSize() != wxFONTSIZE_MEDIUM)
    {
        ApplyFontProperty(font_var_name, "SetSymbolicSize(",
                          FontSymbolPairs::GetValue(fontprop.GetSymbolSize()));
    }
    if (fontprop.GetStyle() != wxFONTSTYLE_NORMAL)
    {
        ApplyFontProperty(font_var_name, "SetStyle(",
                          FontStylePairs::GetValue(fontprop.GetStyle()));
    }
    if (fontprop.GetWeight() != wxFONTWEIGHT_NORMAL)
    {
        ApplyFontProperty(font_var_name, "SetWeight(",
                          FontWeightPairs::GetValue(fontprop.GetWeight()));
    }
    if (fontprop.IsUnderlined())
    {
        Eol().Str(font_var_name).VariableMethod("SetUnderlined(").True().EndFunction();
    }
    if (fontprop.IsStrikethrough())
    {
        Eol().Str(font_var_name).VariableMethod("SetStrikethrough(").True().EndFunction();
    }

    Eol();
    SetFontOnControl(font_var_name, font_function);
}

void Code::ApplyFontProperty(const wxue::string& font_var_name, wxue::string_view method,
                             wxue::string_view value)
{
    Eol().Str(font_var_name).VariableMethod(method).Add(value).EndFunction();
}

void Code::SetFontOnControl(const wxue::string& font_var_name, wxue::string_view font_function)
{
    if (is_ffi())
    {
        // The `font` local holds a wxFont already, so the setter takes it directly. The five
        // bindings' set-font members all accept the wrapper object; Fortran's
        // wx_window_set_font() is a logical-returning function, handled by EmitFfiSetFont().
        EmitFfiSetFont(*this, font_function, font_var_name.ToStdString());
        CloseFontBrace();
        return;
    }

    if (m_node->is_Form())
    {
        if (m_node->is_Gen(gen_wxPropertySheetDialog))
        {
            FormFunction("GetBookCtrl()").Function("SetFont(").Str(font_var_name).EndFunction();
        }
        else
        {
            FormFunction("SetFont(").Str(font_var_name).EndFunction();
        }
    }
    else if (m_node->is_Gen(gen_wxStyledTextCtrl))
    {
        NodeName().Function("StyleSetFont(").Add("wxSTC_STYLE_DEFAULT");
        Comma().Str(font_var_name).EndFunction();
    }
    else
    {
        NodeName().Function(font_function).Str(font_var_name).EndFunction();
    }
    // Contract: this helper closes the font brace.
    // (ApplyFontToControl() deliberately does NOT close the brace; GenFont() closes it after the
    // ApplyFontToControl() call. Keep these in sync if either helper is reused.)
    CloseFontBrace();
}

void Code::GenFontInfoCode(const FontProperty& fontprop)
{
    const bool more_than_pointsize =
        ((!fontprop.GetFaceName().empty() && fontprop.GetFaceName() != "default") ||
         fontprop.GetFamily() != wxFONTFAMILY_DEFAULT ||
         fontprop.GetStyle() != wxFONTSTYLE_NORMAL || fontprop.GetWeight() != wxFONTWEIGHT_NORMAL ||
         fontprop.IsUnderlined() || fontprop.IsStrikethrough());

    const double point_size = fontprop.GetFractionalPointSize();

    GenFontInfoInit(fontprop, point_size, more_than_pointsize);
    GenFontInfoProperties(fontprop);

    // Clean up trailing characters
    if (!empty() && back() == '.')
    {
        pop_back();
    }
    if (is_cpp())
    {
        while (!empty() && back() == '\t')
        {
            pop_back();
        }
        if (!empty() && back() != '\n')
        {
            *this += ';';
        }
    }
}

void Code::GenFontInfoInit(const FontProperty& fontprop, double point_size,
                           bool more_than_pointsize)
{
    // Where the FFI constructor prefix starts, so the point-size-less fallback can replace it
    // without depending on a literal's length (Julia may wrap a long line).
    size_t ffi_ctor_start = 0;

    if (is_cpp())
    {
        OpenFontBrace();
        Str("wxFontInfo font_info(");
    }
    else if (is_ffi())
    {
        // One complete declaration+construction per language: no kwxFFI wrapper has the C++
        // chained-setter form, so nothing may be appended to this call. Every spelling below was
        // resolved with key_wx_surface against the bound manifest of that language.
        Eol(eol_if_needed);
        ffi_ctor_start = size();
        if (is_go())
        {
            Str("font_info := wx.NewFontInfo(");  // fontinfo_gen.go:104
        }
        else if (is_julia())
        {
            Str("font_info = wxFontInfo(Float64(");  // wxfontinfo_gen.jl:3
        }
        else if (is_luajit())
        {
            Str("local font_info = wx_classes.wxFontInfo.Create(");  // wxfontinfo_gen.lua:21
        }
        else if (is_rust())
        {
            // No crate-root re-export, so the module path is the only spelling (font_info.rs:136).
            Str("let font_info = wx::font_info::FontInfo::new(");
        }
        else if (is_typescript())
        {
            Str("const font_info = createWxFontInfo(");  // wxFontInfo_gen.ts:205
        }
        else
        {
            // wx_font_info_create() takes real(c_double) (wx_font_info.f90:191).
            Str("font_info = wx_font_info_create(real(");
        }
    }
    else
    {
        // Python and Ruby keep the binding-class construction.
        Eol(eol_if_needed);
        Add("font_info").CreateClass(false, "wxFontInfo");
    }

    if (point_size != static_cast<int>(point_size))  // is there a fractional value?
    {
        std::array<char, 32> float_str {};
        if (auto [ptr, ec] =
                std::to_chars(float_str.data(), float_str.data() + float_str.size(), point_size);
            ec == std::errc())
        {
            Str(std::string_view(float_str.data(), ptr - float_str.data())).EndFunction();
        }
        else
        {
            // std::to_chars() failed (should not happen with a 32-byte buffer); fall back to the
            // integer point size rather than emitting a size-less wxFontInfo constructor.
            itoa(static_cast<int>(point_size)).EndFunction();
        }
    }
    else
    {
        if (is_ffi() && point_size < 0)
        {
            // A project can store -1 for "points cannot be determined". The C++ chain reads the
            // live GUI font instead; a kwxFFI binding has no wxSystemSettings.GetFont() wrapper,
            // so fall back to the wrapper's default constructor. The point-size value itself is
            // untouched. C++, Python and Ruby keep the wxSystemSettings path below.
            resize(ffi_ctor_start);
            switch (m_language)
            {
                case GenLang::go:
                    *this += "font_info := wx.NewFontInfoDefault()";
                    break;
                case GenLang::julia:
                    *this += "font_info = wxFontInfo()";
                    break;
                case GenLang::luajit:
                    *this += "local font_info = wx_classes.wxFontInfo.CreateDefault()";
                    break;
                case GenLang::rust:
                    *this += "let font_info = wx::font_info::FontInfo::create_default()";
                    break;
                case GenLang::typescript:
                    *this += "const font_info = createWxFontInfoDefault()!";
                    break;
                default:
                    *this += "font_info = wx_font_info_create_default()";
                    break;
            }
            return;
        }
        if (point_size <= 0)
        {
            Class("wxSystemSettings")
                .ClassMethod("GetFont(")
                .Add("wxSYS_DEFAULT_GUI_FONT")
                .Str(")");
            VariableMethod("GetPointSize()").EndFunction();
            // The chained form continues with `font_info.Property(...)` in C++; the binding
            // languages build the whole constructor at once (see GenFontInfoInit), so the extra
            // `font_info` token would be a statement of its own.
            if ((is_python() || is_ruby()) && more_than_pointsize)
            {
                Eol().Str("font_info");
            }
        }
        else
        {
            // GetPointSize() will round the result rather than truncating the decimal
            itoa(fontprop.GetPointSize()).EndFunction();
        }
    }

    if (is_ffi())
    {
        // The block above ends the expression with ')' plus the statement terminator, but four
        // wrappers need one more token that can only appear after the number -- a kind argument, a
        // Float64 close, an f64 cast and a non-null assertion. Splice it in here so the point-size
        // calculation itself is untouched.
        const std::string_view stmt_end = m_traits ? m_traits->stmt_end : std::string_view {};
        if (size() > stmt_end.size() && ends_with(stmt_end) &&
            at(size() - stmt_end.size() - 1) == ')')
        {
            resize(size() - stmt_end.size());
            switch (m_language)
            {
                case GenLang::fortran:
                    // real(c_double) argument, not the integer literal the shared block emits.
                    pop_back();
                    *this += ", c_double))";
                    break;

                case GenLang::julia:
                    // Close the Float64() conversion inside wxFontInfo().
                    pop_back();
                    *this += "))";
                    break;

                case GenLang::rust:
                    // FontInfo::new() takes f64; `as f64` accepts the integer and the
                    // fractional literal alike.
                    pop_back();
                    *this += " as f64);";
                    break;

                case GenLang::typescript:
                    // createWxFontInfo() returns wxFontInfo | null.
                    *this += "!;";
                    break;

                default:
                    *this += stmt_end;
                    break;
            }
        }
    }

    if (is_cpp())
    {
        Eol();
        if (more_than_pointsize)
        {
            Str("font_info");
        }
    }
}

// One complete setter statement. No kwxFFI wrapper returns `self`, so a property can never be
// chained onto the constructor or onto the previous property.
static void EmitFfiFontInfoProperty(Code& code, std::string_view pascal_name,
                                    std::string_view argument)
{
    const std::string snake_name = ConvertToSnakeCase(pascal_name);
    code.Eol(eol_if_needed);
    switch (code.get_language())
    {
        case GenLang::fortran:
            // Subroutine, receiver first (wx_font_info.f90:219/228/234/264/270).
            code.Str("call wx_font_info_set_")
                .Str(snake_name)
                .Str("(font_info, ")
                .Str(argument)
                .Str(")");
            break;

        case GenLang::go:
            // Value-receiver method: font_info.SetFaceName("...") (fontinfo_gen.go:135).
            code.Str("font_info.Set").Str(pascal_name).Str("(").Str(argument).Str(")");
            break;

        case GenLang::julia:
            // Free function taking the object first, trailing '!' for the mutators
            // (wxfontinfo_gen.jl:41/88/52/76/94/82).
            code.Str(snake_name).Str("!(font_info, ").Str(argument).Str(")");
            break;

        case GenLang::luajit:
            // Colon call on the wrapper instance (wxfontinfo_gen.lua:50/80/...).
            code.Str("font_info:").Str(pascal_name).Str("(").Str(argument).Str(")");
            break;

        case GenLang::rust:
            // Inherent snake_case method on &self (font_info.rs:165/194/...).
            code.Str("font_info.set_").Str(snake_name).Str("(").Str(argument).Str(")");
            break;

        case GenLang::typescript:
            // PascalCase instance method (wxFontInfo_gen.ts:51/85/...).
            code.Str("font_info.").Str(pascal_name).Str("(").Str(argument).Str(")");
            break;

        default:
            return;
    }

    // Rust and TypeScript terminate a statement with ';'; the other four have no terminator.
    if (code.has_traits())
    {
        code.Str(code.get_traits().stmt_end);
    }
}

// Every property GenFontInfoProperties() can emit, one statement each for the six FFI languages.
// The argument spelling is language-specific: FfiConstant() renders the wxFONT* constant as the
// binding declares it, FfiBoolLiteral() renders the true literal, and a face name is a plain
// quoted string (no kwxFFI wrapper takes a translation function).
static void EmitFfiFontInfoProperties(Code& code, const FontProperty& fontprop)
{
    Node* node = code.node();
    const GenLang language = code.get_language();

    if (!fontprop.GetFaceName().empty() && fontprop.GetFaceName() != "default")
    {
        Code argument(node, language);
        argument.QuotedString(wxue::string() << fontprop.GetFaceName().utf8_string());
        EmitFfiFontInfoProperty(code, "FaceName", std::string(argument));
    }
    if (fontprop.GetFamily() != wxFONTFAMILY_DEFAULT)
    {
        // FfiConstant() takes the name without its "wx" prefix.
        EmitFfiFontInfoProperty(
            code, "Family",
            code.FfiConstant(
                std::string(FontFamilyPairs::GetValue(fontprop.GetFamily())).substr(2)));
    }
    if (fontprop.GetStyle() != wxFONTSTYLE_NORMAL)
    {
        EmitFfiFontInfoProperty(
            code, "Style",
            code.FfiConstant(std::string(FontStylePairs::GetValue(fontprop.GetStyle())).substr(2)));
    }
    if (fontprop.GetWeight() != wxFONTWEIGHT_NORMAL)
    {
        EmitFfiFontInfoProperty(
            code, "Weight",
            code.FfiConstant(
                std::string(FontWeightPairs::GetValue(fontprop.GetWeight())).substr(2)));
    }
    if (fontprop.IsUnderlined())
    {
        EmitFfiFontInfoProperty(code, "Underlined", code.FfiBoolLiteral(true));
    }
    if (fontprop.IsStrikethrough())
    {
        EmitFfiFontInfoProperty(code, "Strikethrough", code.FfiBoolLiteral(true));
    }
}

void Code::GenFontInfoProperties(const FontProperty& fontprop)
{
    if (is_ffi())
    {
        // The C++ chained form below (`font_info.FaceName(..).Underlined()`) is not valid in any
        // kwxFFI binding: the setters return nothing.
        EmitFfiFontInfoProperties(*this, fontprop);
        return;
    }

    if (!fontprop.GetFaceName().empty() && fontprop.GetFaceName() != "default")
    {
        VariableMethod("FaceName(")
            .QuotedString(wxue::string() << fontprop.GetFaceName().utf8_string()) += ")";
    }
    if (fontprop.GetFamily() != wxFONTFAMILY_DEFAULT)
    {
        VariableMethod("Family(").Add(FontFamilyPairs::GetValue(fontprop.GetFamily())) += ")";
    }
    if (fontprop.GetStyle() != wxFONTSTYLE_NORMAL)
    {
        VariableMethod("Style(").Add(FontStylePairs::GetValue(fontprop.GetStyle())) += ")";
    }
    if (fontprop.GetWeight() != wxFONTWEIGHT_NORMAL)
    {
        VariableMethod("Weight(").Add(FontWeightPairs::GetValue(fontprop.GetWeight())) += ")";
    }
    // These take no argument, but they must use += ")" rather than EndFunction() like their
    // sibling properties above. EndFunction() also appends the statement terminator, and
    // GenFontInfoCode() appends another when the last char is not a newline -- yielding ";;"
    // and leaving a stray '.' before the next call when both properties are set.
    if (fontprop.IsUnderlined())
    {
        VariableMethod("Underlined(") += ")";
    }
    if (fontprop.IsStrikethrough())
    {
        VariableMethod("Strikethrough(") += ")";
    }
}

// The FFI set-font statement. `font_function` is the C++ member the caller asked for
// ("SetFont(", or "SetDefaultCellFont" with no parenthesis), and `font_value` is the expression
// yielding the wrapper's font argument. Every spelling below was resolved with key_wx_surface:
// the setters are PascalCase members in Go/TypeScript/LuaJIT, snake_case + '!' in Julia,
// snake_case in Rust, and `call wx_<class>_<member>` subroutines in Fortran.
//
// Fortran and Julia cannot express the receiver as an operator: AddFunctionWithOperatorFortran()
// concatenates the receiver with '_' (staticText_set_font, not a wrapper symbol) and
// AddFunctionWithOperatorJulia() concatenates with no separator (staticTextset_font). The
// explicit wrapper call is therefore written here; both operator functions stay untouched.
static void EmitFfiSetFont(Code& code, wxue::string_view font_function, std::string_view font_value)
{
    if (!code.has_traits())
    {
        return;
    }

    std::string_view method(font_function);
    if (!method.empty() && method.back() == '(')
    {
        method.remove_suffix(1);
    }
    // `set_font` is the only one of the five setters whose wrapper member is not a mutator with
    // a trailing '!' in Julia, and the only Fortran one that is a logical-returning function.
    const bool is_plain_set_font = (method == "SetFont");
    const GenLang language = code.get_language();

    code.Eol(eol_if_needed);

    // The receiver. A control names its own local; a form uses the local holding the form window.
    // A wxPropertySheetDialog gets its own SetFont here rather than the C++ GetBookCtrl().SetFont
    // chain -- the book control's raw handle has no wrapper to call in five of the six bindings.
    std::string receiver;
    if (code.node()->is_Form())
    {
        switch (language)
        {
            case GenLang::go:
                receiver = GetGoFormReceiver(code.node());
                break;
            case GenLang::julia:
                receiver = GetJuliaFormVar(code.node());
                break;
            case GenLang::luajit:
                receiver = GetLuaJITFormVar(code.node());
                break;
            case GenLang::rust:
                receiver = GetRustFormVar(code.node());
                break;
            case GenLang::typescript:
                receiver = GetTypeScriptFormVar(code.node());
                break;
            default:
                receiver = GetFortranFormVar(code.node());
                break;
        }
    }
    else
    {
        Code node_name(code.node(), language);
        node_name.NodeName();
        receiver = std::string(node_name);
    }

    switch (language)
    {
        case GenLang::go:
            // Window.SetFont(font unsafe.Pointer) -- window_gen.go:1212.
            code.Str(receiver).Str(".").Str(std::string(method)).Str("(").Str(font_value).Str(")");
            break;

        case GenLang::julia:
            // set_font(obj, font) -- wxwindow_gen.jl:1561; the other four are set_*_font!().
            if (is_plain_set_font)
            {
                code.Str("set_font(");
            }
            else
            {
                code.Str(ConvertToSnakeCase(method)).Str("!(");
            }
            code.Str(receiver).Str(", ").Str(font_value).Str(")");
            break;

        case GenLang::luajit:
            // Colon call on the wrapper instance (wxwindow_gen.lua:1159).
            code.Str(receiver).Str(":").Str(std::string(method)).Str("(").Str(font_value).Str(")");
            break;

        case GenLang::rust:
            // set_font(font: &impl WxFont) -- window.rs:1502.
            code.Str(receiver)
                .Str(".")
                .Str(ConvertToSnakeCase(method))
                .Str("(")
                .Str(font_value)
                .Str(")")
                .Str(code.get_traits().stmt_end);
            break;

        case GenLang::typescript:
            // SetFont(font: Pointer) -- wxWindow_gen.ts:1264.
            code.Str(receiver)
                .Str(".")
                .Str(std::string(method))
                .Str("(")
                .Str(font_value)
                .Str(")")
                .Str(code.get_traits().stmt_end);
            break;

        case GenLang::fortran:
            if (is_plain_set_font)
            {
                // wx_window_set_font() returns logical (wx_window.f90:2257) and Fortran cannot
                // discard it, so the result goes to the declared scratch local.
                code.Str("ignored_result = wx_window_set_font(");
            }
            else
            {
                // Every other setter is a subroutine on the owning class --
                // wx_aui_notebook_set_selected_font (wx_aui_notebook.f90:413),
                // wx_grid_set_label_font (wx_grid.f90:2010) -- which takes the receiver first.
                const std::string owner(
                    MakeIdentifier(GetFfiClassName(code.node()->get_DeclName()), GenLang::fortran));
                code.Str("call ").Str(owner).Str("_").Str(ConvertToSnakeCase(method)).Str("(");
            }
            code.Str(receiver).Str(", ").Str(font_value).Str(")");
            break;

        default:
            break;
    }
}

// The wxFont a setter takes, built from the `font_info` local.
[[nodiscard]] static std::string FfiFontFromInfo(GenLang language)
{
    switch (language)
    {
        case GenLang::go:
            // Window.SetFont takes `font unsafe.Pointer`, and NewFontFromInfo returns *Font, so the
            // wrapper's own pointer accessor completes the argument (font_gen.go:254,
            // window_gen.go:1212). The samples spell it `font.Ptr()` after binding a local.
            return "wx.NewFontFromInfo(font_info.Ptr()).Ptr()";
        case GenLang::julia:
            // wxFont(info::Union{wxFontInfo, Nothing}) -- wxfont_gen.jl:29.
            return "wxFont(font_info)";
        case GenLang::luajit:
            // The wrapper table is the module table, not an instance (wxfont_gen.lua:45).
            return "wx_classes.wxFont.CreateFromInfo(font_info)";
        case GenLang::rust:
            // &impl WxFont (font.rs:271).
            return "&wx::font::Font::create_from_info(&font_info)";
        case GenLang::typescript:
            // SetFont(font: Pointer) -- wxWindow_gen.ts:1264, so the wrapper's .ptr is passed.
            return "createWxFontFromInfo(font_info.ptr)!.ptr";
        case GenLang::fortran:
            // wx_font_create_from_info(class(wxfontinfo_t)) -- wx_font.f90:357.
            return "wx_font_create_from_info(font_info)";
        default:
            return {};
    }
}

void Code::ApplyFontToControl(wxue::string_view font_function)
{
    // Contract: this helper does NOT close the font brace — the caller (GenFont()) closes it
    // after this call. SetFontOnControl() closes its own brace. Keep these in sync if either
    // helper is reused.
    const char* font_var = "font_info";

    if (is_ffi())
    {
        EmitFfiSetFont(*this, font_function, FfiFontFromInfo(m_language));
        return;
    }

    if (m_node->is_Form())
    {
        if (m_node->is_Gen(gen_wxPropertySheetDialog))
        {
            FormFunction("GetBookCtrl()").Function(font_function);
            Object("wxFont").Str(font_var).Str(")");
            EndFunction();
        }
        else
        {
            FormFunction(font_function);
            Object("wxFont").VarName(font_var, false).Str(")");
            EndFunction();
        }
    }
    else
    {
        NodeName().Function(font_function);
        Object("wxFont").VarName(font_var, false).Str(")");
        EndFunction();
    }
}
