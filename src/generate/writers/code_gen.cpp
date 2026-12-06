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
#include "gen_common.h"  // GetFortranFlagExpression

#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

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

void Code::GenFontColourSettings()
{
    const Node* node = m_node;
    if (HasValue(prop_font))
    {
        GenFont();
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
        // (wx_window.f90:2334) and wx_window_set_max_size (wx_window.f90:2341). allow_minmax is
        // false for a form, so the receiver is always the node itself.
        if (allow_minmax && m_node->as_wxSize(prop_minimum_size) != wxDefaultSize)
        {
            const wxSize min_size = m_node->as_wxSize(prop_minimum_size);
            Eol(eol_if_empty);
            Str("call wx_window_set_min_size(")
                .NodeName()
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
                .NodeName()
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
        // (wxwindow_gen.lua:1199/1203). allow_minmax is false for a form, so the receiver is
        // always the node itself (the form's own minimum size is emitted by
        // FrameCommon/DialogForm).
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
    if (is_cpp())
    {
        OpenFontBrace();
        Str("wxFontInfo font_info(");
    }
    else
    {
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
        if (point_size <= 0)
        {
            Class("wxSystemSettings")
                .ClassMethod("GetFont(")
                .Add("wxSYS_DEFAULT_GUI_FONT")
                .Str(")");
            VariableMethod("GetPointSize()").EndFunction();
            if (!is_cpp() && more_than_pointsize)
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

    if (is_cpp())
    {
        Eol();
        if (more_than_pointsize)
        {
            Str("font_info");
        }
    }
}

void Code::GenFontInfoProperties(const FontProperty& fontprop)
{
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

void Code::ApplyFontToControl(wxue::string_view font_function)
{
    // Contract: this helper does NOT close the font brace — the caller (GenFont()) closes it
    // after this call. SetFontOnControl() closes its own brace. Keep these in sync if either
    // helper is reused.
    const char* font_var = "font_info";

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
