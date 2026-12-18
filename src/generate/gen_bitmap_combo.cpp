/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxBitmapComboBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/bmpcbox.h>  // wxBitmapComboBox base header

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // GetGoParentRef, GetFortranParentRef, ...
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "image_handler.h"  // ImageHandler class
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

#include "gen_bitmap_combo.h"

// Converts the filename stored in a bmp_combo_item into a bundle description string.
// Returns an empty string when the item has no bitmap.
static wxue::string get_ItemBitmapDescription(const wxue::string& bitmap)
{
    wxue::string description;
    if (bitmap.empty())
    {
        return description;
    }

    if (bitmap.extension().is_sameas(".svg", wxue::CASE::either))
    {
        description << "SVG;" << bitmap << ";[16,16]";
    }
    else
    {
        description << "Embed;" << bitmap;
    }

    return description;
}

wxObject* BitmapComboBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxBitmapComboBox(wxStaticCast(parent, wxWindow), wxID_ANY,
                                        node->as_wxString(prop_value), DlgPoint(node, prop_pos),
                                        DlgSize(node, prop_size), 0, nullptr, GetStyleInt(node));

    if (node->HasValue(prop_hint))
    {
        widget->SetHint(node->as_wxString(prop_hint));
    }

    if (node->HasValue(prop_contents))
    {
        const std::vector<NODEPROP_BMP_COMBO_ITEM> items = node->as_bmp_combo_items(prop_contents);
        for (const auto& item: items)
        {
            wxBitmapBundle bundle;
            if (!item.bitmap.empty())
            {
                bundle = ProjectImages.GetBitmapBundle(get_ItemBitmapDescription(item.bitmap));
            }
            widget->Append(item.label.wx(), bundle);
        }

        if (node->HasValue(prop_selection_string))
        {
            widget->SetStringSelection(node->as_wxString(prop_selection_string));
        }
        else
        {
            int sel = node->as_int(prop_selection_int);
            if (sel > -1 && sel < static_cast<to_int>(items.size()))
            {
                widget->SetSelection(sel);
            }
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool BitmapComboBoxGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (!node->HasValue(prop_contents))
    {
        return false;
    }

    if (prop->isProp(prop_selection_string))
    {
        wxStaticCast(widget, wxBitmapComboBox)->SetStringSelection(prop->as_wxString());
        return true;
    }
    if (prop->isProp(prop_selection_int))
    {
        wxStaticCast(widget, wxBitmapComboBox)->SetSelection(prop->as_int());
        return true;
    }
    return false;
}

// Emits ", x, y, width, height". The item-array parameter sits between the size and the style in
// every kwxFFI bitmap-combo factory, so the shared Gen*WindowPosSizeStyleArgs() helpers (which
// always append the style) cannot be used here.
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
// way the language spells each flag; the default is emitted verbatim ("0" for this class).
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

bool BitmapComboBoxGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI bitmap-combo factory takes the full positional list (parent, id, value, x, y,
    // w, h, items, style). The C++ form `wx_BitmapComboBox(page, id)` is not callable anywhere.
    if (code.is_ffi())
    {
        Node* node = code.node();
        if (code.is_go())
        {
            // bmpComboBox := wx.NewBitmapComboBox(page.Ptr(), wx.ID_ANY, "", -1, -1, -1, -1,
            //     nil, 0)  (bitmapcombobox_gen.go:21)
            code.NodeName().Str(" := ").Str(GetGoFactoryName("wxBitmapComboBox")).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Comma().QuotedString(prop_value);
            EmitFfiWindowPosSize(code);
            code.Str(", nil, ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_julia())
        {
            // bmpComboBox = wxBitmapComboBox(page, KwxFFI.ID_ANY(), "", -1, -1, -1, -1, 0,
            //     C_NULL, 0)  (wxbitmapcombobox_gen.jl:3)
            code.AddAuto()
                .NodeName()
                .Str(" = wxBitmapComboBox(")
                .Str(GetJuliaParentRef(node))
                .Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().QuotedString(prop_value);
            EmitFfiWindowPosSize(code);
            code.Str(", 0, C_NULL, ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_luajit())
        {
            // local bmpComboBox = wx_classes.wxBitmapComboBox.Create(page, wx.ID_ANY, "", -1,
            //     -1, -1, -1, 0, nil, 0)  (wxbitmapcombobox_gen.lua:31)
            code.AddAuto().NodeName().Str(" = wx_classes.wxBitmapComboBox.Create(");
            code.Str(GetLuaJITParentRef(node)).Comma();
            code.Str(GetLuaJITIdExpression(node)).Comma().QuotedString(prop_value);
            EmitFfiWindowPosSize(code);
            code.Str(", 0, nil, ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_fortran())
        {
            // bmpComboBox = wx_bitmap_combo_box_create(page, wxID_ANY(), "", -1, -1, -1, -1,
            //     [character(len=1) ::], 0)  (wx_bitmap_combo_box.f90:139)
            code.NodeName().Str(" = wx_bitmap_combo_box_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Comma().QuotedString(prop_value);
            EmitFfiWindowPosSize(code);
            code.Str(", [character(len=1) ::], ").Str(GetFfiStyleExpression(code, "0"));
            code.EndFunction();
            return true;
        }
        if (code.is_rust())
        {
            // let bmp_combo_box = wx::bitmap_combo_box::BitmapComboBox::new_full(&page,
            //     constants::ID_ANY(), "", wx::support::Rect::default(), 0,
            //     std::ptr::null_mut(), 0);  (bitmap_combo_box.rs:67)
            code.Str("let ")
                .NodeName()
                .Str(" = wx::bitmap_combo_box::BitmapComboBox::new_full(")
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
            code.Str(code.FfiConstant(id_name)).Comma().QuotedString(prop_value);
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
        // TypeScript: createWxBitmapComboBox(parent, id, value, x, y, width, height, n, str,
        // style)  (wxBitmapComboBox_gen.ts:85) -- the class name is only a type.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxBitmapComboBox"))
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
        code.Comma().QuotedString(prop_value);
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

bool BitmapComboBoxGenerator::SettingsCode(Code& code)
{
    if (code.is_fortran())
    {
        // wx_bitmap_combo_box_set_hint (wx_bitmap_combo_box.f90:474) and
        // wx_bitmap_combo_box_set_string_selection (:651) return a logical, so each is captured
        // by a BLOCK-scoped local; wx_bitmap_combo_box_set_selection_2 (:639) is a subroutine.
        if (code.HasValue(prop_hint) && !code.PropContains(prop_style, "wxCB_READONLY"))
        {
            code.Str("block")
                .Eol()
                .Tab()
                .Str("logical :: hint_ok")
                .Eol()
                .Tab()
                .Str("hint_ok = wx_bitmap_combo_box_set_hint(")
                .NodeName()
                .Comma()
                .QuotedString(prop_hint)
                .Str(")")
                .Eol()
                .Str("end block");
        }
        if (code.IsTrue(prop_focus))
        {
            const Node* form = code.node()->get_Form();
            if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
            {
                code.Eol(eol_if_needed).Str("call wx_window_set_focus(").NodeName().EndFunction();
            }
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
                .Str("selection_ok = wx_bitmap_combo_box_set_string_selection(")
                .NodeName()
                .Comma()
                .QuotedString(prop_selection_string)
                .Str(")")
                .Eol()
                .Str("end block");
        }
        // The label-and-bitmap items are not emitted: every binding's append form requires a
        // bitmap/bundle argument that carries a decoded image, and the FFI bundle helper emits
        // raw decode calls the wrapper does not expose on this class.
        return true;
    }

    if (code.is_julia())
    {
        // set_hint returns Bool so it carries no `!` (wxbitmapcombobox_gen.jl:257); append is the
        // wxItemContainer spelling that returns the new index (wxbitmapcombobox_gen.jl:426).
        if (code.HasValue(prop_hint) && !code.PropContains(prop_style, "wxCB_READONLY"))
        {
            code.Str("set_hint(").NodeName().Comma().QuotedString(prop_hint).Str(")");
        }
        if (code.IsTrue(prop_focus))
        {
            const Node* form = code.node()->get_Form();
            if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
            {
                code.Eol(eol_if_needed).Str("set_focus!(").NodeName().EndFunction();
            }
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

    if (code.HasValue(prop_contents) && (!code.is_ffi() || code.is_typescript()))
    {
        const std::vector<NODEPROP_BMP_COMBO_ITEM> items =
            code.node()->as_bmp_combo_items(prop_contents);
        for (const auto& item: items)
        {
            if (item.bitmap.empty())
            {
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("Append(")
                    .QuotedString(item.label)
                    .EndFunction();
            }
            else if (code.is_cpp())
            {
                wxue::string bundle_code;
                const bool is_vector_code =
                    GenerateBundleCode(get_ItemBitmapDescription(item.bitmap), bundle_code);
                if (is_vector_code)
                {
                    code.Eol(eol_if_empty);
                    code += bundle_code;
                    code.Tab().NodeName().Function("Append(").QuotedString(item.label).Comma();
                    code += "wxBitmapBundle::FromBitmaps(bitmaps)";
                    code.EndFunction().CloseBrace();
                }
                else
                {
                    code.Eol(eol_if_empty)
                        .NodeName()
                        .Function("Append(")
                        .QuotedString(item.label)
                        .Comma();
                    code += bundle_code;
                    code.EndFunction();
                }
            }
            else if (code.is_typescript())
            {
                // wxBitmapComboBox_gen.ts declares AppendWithBitmap(item, bitmap) where bitmap
                // is a wxBitmap pointer, so decode the item bitmap rather than a bundle.
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("AppendWithBitmap(")
                    .QuotedString(item.label)
                    .Comma();
                code.Bundle(get_ItemBitmapDescription(item.bitmap), wxDefaultSize, true);
                code.EndFunction();
            }
            else
            {
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("Append(")
                    .QuotedString(item.label)
                    .Comma();
                code.Bundle(get_ItemBitmapDescription(item.bitmap));
                code.EndFunction();
            }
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
            if (sel > -1 && sel < static_cast<to_int>(items.size()))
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

bool BitmapComboBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/bmpcbox.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

// ../../wxSnapShot/src/xrc/xh_bmpcbox.cpp
// ../../../wxWidgets/src/xrc/xh_bmpcbox.cpp

int BitmapComboBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxBitmapComboBox");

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
        GenXrcComments(node, item);
    }

    return result;
}

void BitmapComboBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxBitmapComboBoxXmlHandler");
}
