//////////////////////////////////////////////////////////////////////////
// Purpose:   wxSpinButton generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/spinbutt.h>  // wxSpinButtonBase class

#include "ffi_names.h"      // GetFortranParentRef, GetJuliaParentRef, ...
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_spin_btn.h"

using namespace code;

wxObject* SpinButtonGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxSpinButton(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                         DlgSize(node, prop_size), GetStyleInt(node));

    widget->SetRange(node->as_int(prop_min), node->as_int(prop_max));
    widget->SetValue(node->as_int(prop_initial));

    if (node->as_int(prop_inc) > 1)
    {
        widget->SetIncrement(node->as_int(prop_inc));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool SpinButtonGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI factories all take the full positional list; the C++ `wx_SpinButton(page)`
    // short form names nothing callable in any of the six bindings.
    if (code.is_ffi())
    {
        Node* node = code.node();
        if (code.is_go())
        {
            // spinBtn := wx.NewSpinButton(page.Ptr(), wx.ID_ANY, -1, -1, -1, -1, wx.SP_VERTICAL)
            // (spinbutton_gen.go:41)
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxSpinButton"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            GenGoWindowPosSizeStyleArgs(code, "wxSP_VERTICAL");
            code.EndFunction();
            return true;
        }
        if (code.is_julia())
        {
            // spinBtn = wxSpinButton(page, KwxFFI.ID_ANY(), -1, -1, -1, -1,
            //     KwxFFI.SP_VERTICAL())  (wxspinbutton_gen.jl:3)
            code.AddAuto().NodeName().Str(" = wxSpinButton(").Str(GetJuliaParentRef(node)).Comma();
            code.Str(GetJuliaIdExpression(node));
            GenJuliaWindowPosSizeStyleArgs(code, "KwxFFI.SP_VERTICAL()");
            code.EndFunction();
            return true;
        }
        if (code.is_luajit())
        {
            // local spinBtn = wx_classes.wxSpinButton.Create(page, wx.ID_ANY, -1, -1, -1, -1,
            //     wx.SP_VERTICAL)  (wxspinbutton_gen.lua:22)
            code.AddAuto().NodeName().Str(" = wx_classes.wxSpinButton.Create(");
            code.Str(GetLuaJITParentRef(node)).Comma();
            code.Str(GetLuaJITIdExpression(node));
            GenLuaJITWindowPosSizeStyleArgs(code, "wx.SP_VERTICAL");
            code.EndFunction();
            return true;
        }
        if (code.is_fortran())
        {
            // spinBtn = wx_spin_button_create(page, wxID_ANY(), -1, -1, -1, -1, wxSP_VERTICAL())
            // (wx_spin_button.f90:59; the style dummy is integer(c_long))
            code.NodeName().Str(" = wx_spin_button_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            GenFortranWindowPosSizeStyleArgs(code, "wxSP_VERTICAL()", true);
            code.EndFunction();
            return true;
        }
        if (code.is_rust())
        {
            // let spin_btn = wx::spin_button::SpinButton::new_full(&page, constants::ID_ANY(),
            //     wx::support::Rect::default(), constants::SP_VERTICAL() as _); (spin_button.rs:79)
            // The style slot is `c_long` while the constants return i32, so a declared style is
            // cast with `as _`.
            const std::string style_expression =
                node->HasValue(prop_style) ?
                    "(" + GetRustFlagExpression(node, node->as_string(prop_style)) + ") as _" :
                    std::string("constants::SP_VERTICAL() as _");
            code.Str("let ").NodeName().Str(" = wx::spin_button::SpinButton::new_full(");
            code.Str(GetRustParentRef(node)).Comma();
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
            code.Str(code.FfiConstant(id_name));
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
            code.Str(", ").Str(style_expression).Str(")").Str(code.get_traits().stmt_end);
            return true;
        }
        // TypeScript: createWxSpinButton(parent, id, left, top, width, height, style: bigint)
        // (wxSpinButton_gen.ts:60) -- the class name is only a type.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxSpinButton"))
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
        GenTypeScriptWindowPosSizeStyleArgs(code, "SP_VERTICAL", true);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags(code::allow_scaling, false, "wxSP_VERTICAL");

    // If the last parameter is wxID_ANY, then remove it. This is the default value, so it's
    // not needed.
    code.Replace(", wxID_ANY)", ")");

    return true;
}

bool SpinButtonGenerator::SettingsCode(Code& code)
{
    const Node* node = code.node();

    if (code.is_fortran())
    {
        // call wx_spin_button_set_range(spinBtn, 0, 10) -- subroutine, receiver first
        // (wx_spin_button.f90:96).
        code.Str("call wx_spin_button_set_range(")
            .NodeName()
            .Comma()
            .as_string(prop_min)
            .Comma()
            .as_string(prop_max)
            .EndFunction();
        if (node->as_int(prop_initial) != 0)
        {
            code.Eol(eol_if_needed)
                .Str("call wx_spin_button_set_value(")
                .NodeName()
                .Comma()
                .as_string(prop_initial)
                .EndFunction();
        }
        if (node->as_int(prop_inc) > 1)
        {
            code.Eol(eol_if_needed)
                .Str("call wx_spin_button_set_increment(")
                .NodeName()
                .Comma()
                .as_string(prop_inc)
                .EndFunction();
        }
        return true;
    }

    if (code.is_julia())
    {
        // set_range!(spinBtn, 0, 10) -- receiver first, void so the `!` stays
        // (wxspinbutton_gen.jl:61).
        code.Str("set_range!(")
            .NodeName()
            .Comma()
            .as_string(prop_min)
            .Comma()
            .as_string(prop_max)
            .EndFunction();
        if (node->as_int(prop_initial) != 0)
        {
            code.Eol(eol_if_needed)
                .Str("set_value!(")
                .NodeName()
                .Comma()
                .as_string(prop_initial)
                .EndFunction();
        }
        if (node->as_int(prop_inc) > 1)
        {
            code.Eol(eol_if_needed)
                .Str("set_increment!(")
                .NodeName()
                .Comma()
                .as_string(prop_inc)
                .EndFunction();
        }
        return true;
    }

    code.NodeName()
        .Function("SetRange(")
        .as_string(prop_min)
        .Comma()
        .as_string(prop_max)
        .EndFunction();

    if (code.IsTrue(prop_initial))
    {
        code.Eol().NodeName().Function("SetValue(").as_string(prop_initial).EndFunction();
    }

    if (code.node()->as_int(prop_inc) > 1)
    {
        code.Eol().NodeName().Function("SetIncrement(").as_string(prop_inc).EndFunction();
    }

    return true;
}

bool SpinButtonGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/spinbutt.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

int SpinButtonGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxSpinButton");

    ADD_ITEM_PROP(prop_min, "min")
    ADD_ITEM_PROP(prop_max, "max")
    ADD_ITEM_PROP(prop_initial, "value")

    if (node->as_int(prop_inc) > 1)
    {
        ADD_ITEM_PROP(prop_inc, "inc")
    }

    if (node->HasValue(prop_style))
    {
        GenXrcStylePosSize(node, item);
    }
    else
    {
        // XRC is going to force the wxSP_ARROW_KEYS if we don't pass something. Since a spin
        // control can only be horizontal, we simply pass that flag.
        GenXrcPreStylePosSize(node, item, "wxSP_VERTICAL");
    }

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void SpinButtonGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSpinButtonXmlHandler");
}
