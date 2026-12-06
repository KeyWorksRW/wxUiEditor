/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRichTextCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/richtext/richtextctrl.h>  // A rich edit control

#include <array>  // std::to_array

#include "ffi_names.h"      // GetGoParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_rich_text.h"

wxObject* RichTextCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxRichTextCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                      node->as_wxString(prop_value), DlgPoint(node, prop_pos),
                                      DlgSize(node, prop_size), GetStyleInt(node) | wxRE_MULTILINE);

    if (node->HasValue(prop_hint))
    {
        widget->SetHint(node->as_wxString(prop_hint));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool RichTextCtrlGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // rich_text = wx_rich_text_ctrl_create(form_window, wxID_ANY(), -1, -1, 400, 250, 0)
        // The kwxFortran factory has no text argument; the size comes from prop_size (400,250 via
        // the minimum_size fallback) (wx_rich_text_ctrl.f90:1610).
        code.NodeName().Str(" = wx_rich_text_ctrl_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // rich_text = wxRichTextCtrl(frame, KwxFFI.ID_ANY(), -1, -1, 400, 250, 0)
        // The kwxJulia factory has no text argument; the size comes from prop_size (400,250 here,
        // via the minimum_size fallback) (wxrichtextctrl_gen.jl:3).
        code.AddAuto()
            .NodeName()
            .Str(" = wxRichTextCtrl(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
        code.Str(GetJuliaIdExpression(code.node()));
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local richText = wx_classes.wxRichTextCtrl.Create(frame, wx.ID_ANY, -1, -1, 400, 250, 0)
        // The kwxLuaJIT factory has no text argument; the size comes from prop_size (400,250 here,
        // via the minimum_size fallback) (wxrichtextctrl_gen.lua:27). The style is summed because
        // Lua has no bitwise-or.
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxRichTextCtrl.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node()));
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // richText := wx.NewRichTextCtrl(state.frame.Ptr(), wx.ID_ANY, -1, -1, 400, 250, 0)
        // The kwxGO factory has no text argument; the size comes from prop_size (400,250 here).
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxRichTextCtrl"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let rich_text = RichTextCtrl::new(&frame); -- the wrapper's short constructor takes only
        // the parent (rich_text_ctrl.rs:855). The size comes from prop_minimum_size, applied by
        // Code::GenMinMaxSize().
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxRichTextCtrl")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // const richText = createWxRichTextCtrl(frame.ptr, ID_ANY, -1, -1, 400, 250, 0)!
        // The kwxTypeScript factory has no text argument; the size comes from prop_size
        // (400,250 here, via the minimum_size fallback when prop_size is unset).
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxRichTextCtrl"))
            .Str("(")
            .Str(GetTypeScriptParentRef(code.node()))
            .Str(", ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_value);
    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool RichTextCtrlGenerator::SettingsCode(Code& code)
{
    if (code.is_rust() && code.HasValue(prop_value))
    {
        // The kwxRust short constructor takes only the parent (rich_text_ctrl.rs:855), so the value
        // is applied through set_value() (rich_text_ctrl.rs:871). Emitting it here keeps prop_value
        // truthful: it is declared handled and a set value is not dropped.
        code.NodeName().Function("SetValue(").QuotedString(prop_value).EndFunction();
    }

    if (code.HasValue(prop_hint))
    {
        if (code.is_fortran())
        {
            // wx_rich_text_ctrl_set_hint returns a logical, so Fortran cannot discard it:
            // ignored_result = wx_rich_text_ctrl_set_hint(rich_text, "...")
            // (wx_rich_text_ctrl.f90:2291).
            code.Eol(eol_if_needed)
                .Str("ignored_result = wx_rich_text_ctrl_set_hint(")
                .NodeName()
                .Comma()
                .QuotedString(prop_hint)
                .EndFunction();
        }
        else if (code.is_julia())
        {
            // set_hint(rich_text, "...") -- receiver first; a Bool-returning member, no `!`
            // (wxrichtextctrl_gen.jl:252).
            code.Eol(eol_if_needed)
                .Str("set_hint(")
                .NodeName()
                .Comma()
                .QuotedString(prop_hint)
                .EndFunction();
        }
        else
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetHint(")
                .QuotedString(prop_hint)
                .EndFunction();
        }
    }

    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            if (code.is_julia())
            {
                // set_focus!(rich_text) -- receiver first (wxwindow_gen.jl:1555).
                code.Eol(eol_if_needed).Str("set_focus!(").NodeName().EndFunction();
            }
            else
            {
                code.Eol(eol_if_needed).NodeName().Function("SetFocus(").EndFunction();
            }
        }
    }

    return true;
}

// ConstructionCode() passes the value and the framework-handled id/pos/size/style;
// SettingsCode() reads the hint and the focus flag.
auto RichTextCtrlGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_value,
        prop_hint,
        prop_focus,
    });
    return handled;
}

int RichTextCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxRichTextCtrl");

    ADD_ITEM_PROP(prop_value, "value")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void RichTextCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxRichTextCtrlXmlHandler -- you must explicitly add this handler");
}

bool RichTextCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/richtext/richtextctrl.h>", set_src, set_hdr);
    return true;
}

bool RichTextCtrlGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                       GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/rtc'");
        return true;
    }

    return false;
}
