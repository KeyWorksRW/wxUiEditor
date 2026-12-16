/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxComboBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/combobox.h>  // wxComboBox declaration

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // GetGoParentRef, GetFortranParentRef, ...
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "utils.h"          // Utility functions that work with properties

#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

#include "gen_combobox.h"

using namespace code;

// Emits ", left, top, width, height". The item-array parameter sits between the size and the
// style in every kwxFFI combo factory, so Gen*WindowPosSizeStyleArgs() (which always appends the
// style) cannot be used here.
static void EmitFfiWindowPosSize(Code& code)
{
    const Node* node = code.node();
    code.Comma();
    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(position.x).Comma().itoa(position.y);
    }

    code.Comma();
    wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize && !node->is_Form())
    {
        size = node->as_wxSize(prop_minimum_size);
    }
    if (size == wxDefaultSize)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(size.x).Comma().itoa(size.y);
    }
}

// The style expression the factory's trailing argument takes. A declared style is translated the
// way the language spells each flag; the default is emitted verbatim ("0" for these classes).
static std::string GetFfiStyleExpression(const Code& code, std::string_view default_style)
{
    Node* node = code.node();
    if (!node->HasValue(prop_style))
    {
        return std::string(default_style);
    }
    if (code.is_julia())
    {
        return GetJuliaFlagExpression(node, node->as_string(prop_style));
    }
    if (code.is_fortran())
    {
        return GetFortranFlagExpression(code, node->as_string(prop_style));
    }
    if (code.is_luajit())
    {
        return GetLuaJITFlagExpression(node, node->as_string(prop_style));
    }
    if (code.is_rust())
    {
        return GetRustFlagExpression(node, node->as_string(prop_style));
    }
    // Go and TypeScript take the same bare constants, joined with the bitwise-or operator.
    std::string expression;
    const wxue::ViewVector parts(node->as_string(prop_style), "|", wxue::TRIM::both);
    for (const auto& part: parts)
    {
        if (part.empty() || part == "wx")
        {
            continue;
        }
        std::string name(part);
        if (name.starts_with("wx") && name.size() > 2)
        {
            name.erase(0, 2);
        }
        if (!expression.empty())
        {
            expression += " | ";
        }
        expression += code.FfiConstant(name);
    }
    return expression.empty() ? std::string(default_style) : expression;
}

wxObject* ComboBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxComboBox(wxStaticCast(parent, wxWindow), wxID_ANY, wxEmptyString,
                                  DlgPoint(node, prop_pos), DlgSize(node, prop_size), 0, nullptr,
                                  GetStyleInt(node));

    if (node->HasValue(prop_hint) && !node->as_string(prop_style).contains("wxCB_READONLY"))
    {
        widget->SetHint(node->as_wxString(prop_hint));
    }

    if (node->HasValue(prop_contents))
    {
        auto array = node->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            widget->Append(iter.wx());
        }

        if (node->HasValue(prop_selection_string))
        {
            widget->SetStringSelection(node->as_wxString(prop_selection_string));
        }
        else
        {
            int sel = node->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) array.size())
            {
                widget->SetSelection(sel);
            }
        }
    }

    // Note that this event only gets fired of the drop-down button is clicked. Clicking in the edit
    // area does not generate an event (or at least it doesn't on Windows 10).

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool ComboBoxGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI factory takes the full positional list (parent, id, text, x, y, w, h,
    // items, style). The C++ short form `wx_ComboBox(page, id)` names nothing callable.
    if (code.is_ffi())
    {
        Node* node = code.node();
        if (code.is_go())
        {
            // comboBox := wx.NewComboBox(page.Ptr(), wx.ID_ANY, "", -1, -1, -1, -1, nil, 0)
            // (combobox_gen.go:57)
            code.NodeName().Str(" := ").Str(GetGoFactoryName("wxComboBox")).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Str(", \"\"");
            EmitFfiWindowPosSize(code);
            code.Str(", nil, ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_julia())
        {
            // comboBox = wxComboBox(page, KwxFFI.ID_ANY(), "", -1, -1, -1, -1, 0, C_NULL, 0)
            // (wxcombobox_gen.jl:3)
            code.AddAuto().NodeName().Str(" = wxComboBox(").Str(GetJuliaParentRef(node)).Comma();
            code.Str(GetJuliaIdExpression(node)).Str(", \"\"");
            EmitFfiWindowPosSize(code);
            code.Str(", 0, C_NULL, ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_luajit())
        {
            // local comboBox = wx_classes.wxComboBox.Create(page, wx.ID_ANY, "", -1, -1, -1,
            //     -1, 0, nil, 0)  (wxcombobox_gen.lua:31)
            code.AddAuto().NodeName().Str(" = wx_classes.wxComboBox.Create(");
            code.Str(GetLuaJITParentRef(node)).Comma();
            code.Str(GetLuaJITIdExpression(node)).Str(", \"\"");
            EmitFfiWindowPosSize(code);
            code.Str(", 0, nil, ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_fortran())
        {
            // comboBox = wx_combo_box_create(page, wxID_ANY(), "", -1, -1, -1, -1,
            //     [character(len=1) ::], 0)  (wx_combo_box.f90:198)
            code.NodeName().Str(" = wx_combo_box_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Str(", \"\"");
            EmitFfiWindowPosSize(code);
            code.Str(", [character(len=1) ::], ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_rust())
        {
            // let combo_box = wx::combo_box::ComboBox::new_full(&page, constants::ID_ANY(), "",
            //     wx::support::Rect::default(), 0, std::ptr::null_mut(), 0);  (combo_box.rs:99)
            code.Str("let ")
                .NodeName()
                .Str(" = wx::combo_box::ComboBox::new_full(")
                .Str(GetRustParentRef(node))
                .Comma();
            std::string id_name;
            if (node->HasValue(prop_id))
            {
                id_name = node->as_string(prop_id);
            }
            else
            {
                id_name = "wxID_ANY";
            }
            if (id_name.starts_with("wx"))
            {
                id_name.erase(0, 2);
            }
            code.Str(code.FfiConstant(id_name)).Str(", \"\"");
            const wxSize size = node->as_wxSize(prop_size);
            code.Str(", wx::support::Rect");
            if (size == wxDefaultSize)
            {
                code.Str("::default()");
            }
            else
            {
                code.Str("{ x: -1, y: -1, width: ")
                    .itoa(size.x)
                    .Str(", height: ")
                    .itoa(size.y)
                    .Str(" }");
            }
            code.Str(", 0, std::ptr::null_mut(), ").Str(GetFfiStyleExpression(code, "0"));
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }
        // TypeScript: createWxComboBox(parent, id, text, left, top, width, height, n, str, style)
        // (wxComboBox_gen.ts:332) -- the class name is only a type.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxComboBox"))
            .Str("(")
            .Str(GetTypeScriptParentRef(node))
            .Str(", ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Str(", \"\"");
        EmitFfiWindowPosSize(code);
        code.Str(", 0, null, ").Str(GetFfiStyleExpression(code, "0"));
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id);
    if (code.HasValue(prop_style))
    {
        code.Comma().Add("wxEmptyString");
        code.Comma().Pos().Comma().CheckLineLength().WxSize();
        if (code.is_cpp())
        {
            code.Comma().CheckLineLength(sizeof("0, nullptr, ") +
                                         code.node()->as_string(prop_style).size());
            code << "0, nullptr";
        }
        else
        {
            code.Comma().CheckLineLength(sizeof("[], ") +
                                         code.node()->as_string(prop_style).size());
            code.Add("[]");
        }
        code.Comma().Style().EndFunction();
    }
    else
    {
        if (code.WhatParamsNeeded() != nothing_needed)
        {
            code.Comma().Add("wxEmptyString");
            code.PosSizeFlags(code::allow_scaling, true);
        }
        else
        {
            code.EndFunction();
        }
    }

    return true;
}

bool ComboBoxGenerator::SettingsCode(Code& code)
{
    const Node* node = code.node();

    if (code.is_fortran())
    {
        // wxTextEntry::SetHint and wxItemContainer::SetStringSelection return a logical and
        // Fortran cannot discard a function result, so each is captured by a BLOCK-scoped local
        // (the pattern gen_text_ctrl.cpp uses for wx_text_ctrl_set_hint).
        if (code.HasValue(prop_hint) && !code.PropContains(prop_style, "wxCB_READONLY"))
        {
            code.Str("block")
                .Eol()
                .Tab()
                .Str("logical :: hint_ok")
                .Eol()
                .Tab()
                .Str("hint_ok = wx_combo_box_set_hint(")
                .NodeName()
                .Comma()
                .QuotedString(prop_hint)
                .Str(")")
                .Eol()
                .Str("end block");
        }
        if (code.HasValue(prop_contents))
        {
            for (auto& iter: node->as_ArrayString(prop_contents))
            {
                code.Eol(eol_if_needed)
                    .Str("call wx_combo_box_append(")
                    .NodeName()
                    .Comma()
                    .QuotedString(iter)
                    .EndFunction();
            }
            if (code.HasValue(prop_selection_string))
            {
                code.Eol(eol_if_needed)
                    .Str("block")
                    .Eol()
                    .Tab()
                    .Str("logical :: selection_ok")
                    .Eol()
                    .Tab()
                    .Str("selection_ok = wx_combo_box_set_string_selection(")
                    .NodeName()
                    .Comma()
                    .QuotedString(prop_selection_string)
                    .Str(")")
                    .Eol()
                    .Str("end block");
            }
            else
            {
                const int selection = node->as_int(prop_selection_int);
                const int item_count = static_cast<int>(node->as_ArrayString(prop_contents).size());
                if (selection > -1 && selection < item_count)
                {
                    code.Eol(eol_if_needed)
                        .Str("call wx_combo_box_set_selection(")
                        .NodeName()
                        .Comma()
                        .as_string(prop_selection_int)
                        .EndFunction();
                }
            }
        }
        if (code.IsTrue(prop_focus))
        {
            const Node* form = code.node()->get_Form();
            if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
            {
                code.Eol(eol_if_needed).Str("call wx_window_set_focus(").NodeName().EndFunction();
            }
        }
        return true;
    }

    if (code.is_julia())
    {
        // set_hint and set_string_selection return Bool so they carry no `!`
        // (wxcombobox_gen.jl:257/409); append_string! and set_selection! are void
        // (wxcombobox_gen.jl:318, wxchoice_gen.jl:97).
        if (code.HasValue(prop_hint) && !code.PropContains(prop_style, "wxCB_READONLY"))
        {
            code.Str("set_hint(").NodeName().Comma().QuotedString(prop_hint).Str(")");
        }
        if (code.HasValue(prop_contents))
        {
            for (auto& iter: node->as_ArrayString(prop_contents))
            {
                code.Eol(eol_if_needed)
                    .Str("append_string!(")
                    .NodeName()
                    .Comma()
                    .QuotedString(iter)
                    .EndFunction();
            }
            if (code.HasValue(prop_selection_string))
            {
                code.Eol(eol_if_needed)
                    .Str("set_string_selection(")
                    .NodeName()
                    .Comma()
                    .QuotedString(prop_selection_string)
                    .Str(")");
            }
            else
            {
                const int selection = node->as_int(prop_selection_int);
                const int item_count = static_cast<int>(node->as_ArrayString(prop_contents).size());
                if (selection > -1 && selection < item_count)
                {
                    code.Eol(eol_if_needed)
                        .Str("set_selection!(")
                        .NodeName()
                        .Comma()
                        .as_string(prop_selection_int)
                        .EndFunction();
                }
            }
        }
        if (code.IsTrue(prop_focus))
        {
            const Node* form = code.node()->get_Form();
            if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
            {
                code.Eol(eol_if_needed).Str("set_focus!(").NodeName().EndFunction();
            }
        }
        return true;
    }

    if (code.HasValue(prop_hint) && !code.PropContains(prop_style, "wxCB_READONLY"))
    {
        code.Eol(eol_if_empty);
        code.NodeName().Function("SetHint(").QuotedString(prop_hint).EndFunction();
    }

    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            code.Eol(eol_if_empty);
            code.NodeName().Function("SetFocus(").EndFunction();
        }
    }

    if (code.HasValue(prop_contents))
    {
        auto array = code.node()->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            code.Eol(eol_if_empty).NodeName().Function("Append(").QuotedString(iter).EndFunction();
        }

        if (code.HasValue(prop_selection_string))
        {
            code.Eol(eol_if_empty);
            if (code.HasValue(prop_validator_variable))
            {
                code.as_string(prop_validator_variable) << " = ";
                code.QuotedString(prop_selection_string);
                if (code.is_cpp())
                {
                    code << ";  // set validator variable";
                }
                else
                {
                    code << "  # set validator variable";
                }
            }
            else
            {
                code.NodeName().Function("SetStringSelection(");
                code.QuotedString(prop_selection_string).EndFunction();
            }
        }
        else
        {
            int sel = code.node()->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) array.size())
            {
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("SetSelection(")
                    .as_string(prop_selection_int)
                    .EndFunction();
            }
        }
    }

    return true;
}

bool ComboBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/combobox.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

int ComboBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxComboBox");

    if (node->HasValue(prop_contents))
    {
        auto content = item.append_child("content");
        auto array = node->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            content.append_child("item").text().set(iter);
        }
    }

    if (node->HasValue(prop_selection_string))
    {
        item.append_child("value").text().set(node->as_string(prop_selection_string));
    }
    else if (node->as_int(prop_selection_int) >= 0)
    {
        item.append_child("selection").text().set(node->as_string(prop_selection_int));
    }

    if (node->HasValue(prop_hint) && !node->as_string(prop_style).contains("wxCB_READONLY"))
    {
        item.append_child("hint").text().set(node->as_string(prop_hint));
    }

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->HasValue(prop_selection_string))
        {
            ADD_ITEM_COMMENT("You cannot use selection_string for the selection in XRC.")
        }
        GenXrcComments(node, item);
    }

    return result;
}

void ComboBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxComboBoxXmlHandler");
}
