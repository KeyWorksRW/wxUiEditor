/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxSpinCtrl and wxSpinCtrlDouble generators
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/propgrid/propgrid.h>  // wxPropertyGrid
#include <wx/spinctrl.h>           // wxSpinCtrlBase class
#include <wx/stattext.h>           // wxStaticText base header

#include "ffi_names.h"        // GetFortranParentRef, GetJuliaParentRef, ...
#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "utils.h"            // Utility functions that work with properties

#include "gen_spin_ctrl.h"

using namespace code;

// The Rust wrapper takes its id as a wrapper constant (constants::ID_ANY()), not the wx-prefixed
// property value, and its spin factories are spelled `Type::new_full` -- the same form the
// fixture already emits for Panel (quick_mainframe.rs:69).
static std::string RustIdExpression(Node* node)
{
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
    const Code id_code(node, GenLang::rust);
    return id_code.FfiConstant(id_name);
}

// wxSpinCtrlDouble declares its range and increment parameters as f64/Float64/real(c_double).
// The properties render as "0" or "0.5", and an integer-looking literal is a type error in Rust
// and a MethodError in Julia, so a decimal point is forced onto the value before it is emitted.
static std::string EnsureFloatLiteral(const wxue::string& value)
{
    std::string text(value);
    if (text.find('.') == std::string::npos && text.find('e') == std::string::npos &&
        text.find('E') == std::string::npos)
    {
        text += ".0";
    }
    return text;
}

/////////////////////////////////////  SpinCtrlGenerator ////////////////////////////////////////

wxObject* SpinCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxSpinCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, wxEmptyString,
                       DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node),
                       node->as_int(prop_min), node->as_int(prop_max), node->as_int(prop_initial));

    if (node->as_bool(prop_hexadecimal))
    {
        widget->SetBase(16);
    }

    if (node->as_int(prop_inc) > 1)
    {
        widget->SetIncrement(node->as_int(prop_inc));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool SpinCtrlGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (prop->isProp(prop_initial))
    {
        wxStaticCast(widget, wxSpinCtrl)->SetValue(node->as_int(prop_initial));
        return true;
    }
    if (prop->isProp(prop_min) || prop->isProp(prop_max))
    {
        wxStaticCast(widget, wxSpinCtrl)->SetRange(node->as_int(prop_min), node->as_int(prop_max));
        return true;
    }

    return false;
}

bool SpinCtrlGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI factory takes the full positional argument list; the C++ short form
    // (`wx_SpinCtrl(page)`) names no callable member in any of the six bindings.
    if (code.is_ffi())
    {
        Node* node = code.node();
        if (code.is_go())
        {
            // spinCtrl := wx.NewSpinCtrl(page.Ptr(), wx.ID_ANY, "", -1, -1, -1, -1,
            //     wx.SP_ARROW_KEYS, 0, 100, 0)  (spinctrl_gen.go:50)
            code.NodeName().Str(" := ").Str(GetGoFactoryName("wxSpinCtrl")).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Comma().Str("\"\"");
            GenGoWindowPosSizeStyleArgs(code, "wxSP_ARROW_KEYS");
            code.Comma().itoa(prop_min, prop_max).Comma().as_string(prop_initial).EndFunction();
            return true;
        }
        if (code.is_julia())
        {
            // spinCtrl = wxSpinCtrl(page, KwxFFI.ID_ANY(), "", -1, -1, -1, -1,
            //     KwxFFI.SP_ARROW_KEYS(), 0, 100, 0)  (wxspinctrl_gen.jl:3)
            code.AddAuto().NodeName().Str(" = wxSpinCtrl(").Str(GetJuliaParentRef(node)).Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().Str("\"\"");
            GenJuliaWindowPosSizeStyleArgs(code, "KwxFFI.SP_ARROW_KEYS()");
            code.Comma().itoa(prop_min, prop_max).Comma().as_string(prop_initial).EndFunction();
            return true;
        }
        if (code.is_luajit())
        {
            // local spinCtrl = wx_classes.wxSpinCtrl.Create(page, wx.ID_ANY, "", -1, -1, -1,
            //     -1, wx.SP_ARROW_KEYS, 0, 100, 0)  (wxspinctrl_gen.lua:22)
            code.AddAuto().NodeName().Str(" = wx_classes.wxSpinCtrl.Create(");
            code.Str(GetLuaJITParentRef(node)).Comma();
            code.Str(GetLuaJITIdExpression(node)).Comma().Str("\"\"");
            GenLuaJITWindowPosSizeStyleArgs(code, "wx.SP_ARROW_KEYS");
            code.Comma().itoa(prop_min, prop_max).Comma().as_string(prop_initial).EndFunction();
            return true;
        }
        if (code.is_fortran())
        {
            // spinCtrl = wx_spin_ctrl_create(page, wxID_ANY(), "", -1, -1, -1, -1,
            //     int(wxSP_ARROW_KEYS(), kind=c_long), 0, 100, 0)  (wx_spin_ctrl.f90:82)
            code.NodeName().Str(" = wx_spin_ctrl_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Comma().Str("\"\"");
            GenFortranWindowPosSizeStyleArgs(code, "wxSP_ARROW_KEYS()", true);
            code.Comma().itoa(prop_min, prop_max).Comma().as_string(prop_initial).EndFunction();
            return true;
        }
        if (code.is_rust())
        {
            // let spin_ctrl = wx::spin_ctrl::SpinCtrl::new_full(&page, constants::ID_ANY(), "",
            //     wx::support::Rect::default(), constants::SP_ARROW_KEYS() as _, 0, 100, 0);
            //     (spin_ctrl.rs:90) -- the style slot is `c_long`, so the i32 constant is cast.
            const std::string style_expression =
                node->HasValue(prop_style) ?
                    "(" + GetRustFlagExpression(node, node->as_string(prop_style)) + ") as _" :
                    std::string("constants::SP_ARROW_KEYS() as _");
            code.Str("let ").NodeName().Str(" = wx::spin_ctrl::SpinCtrl::new_full(");
            code.Str(GetRustParentRef(node)).Comma();
            code.Str(RustIdExpression(node)).Comma().Str("\"\"");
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
            code.Str(", ").Str(style_expression);
            code.Comma().itoa(prop_min, prop_max).Comma().as_string(prop_initial);
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }
        // TypeScript: the class name is a type, never callable; the module-level
        // createWx<Type> factory is the construction entry point (wxSpinCtrl_gen.ts:87).
        code.Str("const ").NodeName().Str(" = ").Str(GetTypeScriptFactoryName("wxSpinCtrl"));
        code.Str("(").Str(GetTypeScriptParentRef(node)).Str(", ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Str(", \"\"");
        GenTypeScriptWindowPosSizeStyleArgs(code, "SP_ARROW_KEYS", true);
        code.Comma().itoa(prop_min, prop_max).Comma().as_string(prop_initial);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName();
    auto needed_parms = code.WhatParamsNeeded("wxSP_ARROW_KEYS");
    Node* node = code.node();
    if (needed_parms == nothing_needed && node->as_int(prop_min) == 0 &&
        node->as_int(prop_max) == 100 && node->as_int(prop_initial) == 0)
    {
        if (node->as_string(prop_id) != "wxID_ANY")
        {
            code.Comma().as_string(prop_id);
        }
        code.EndFunction();
        return true;
    }
    code.Comma()
        .as_string(prop_id)
        .Comma()
        .Add("wxEmptyString")
        .Comma()
        .Pos()
        .Comma()
        .WxSize()
        .Comma()
        .Style();
    code.Comma().itoa(prop_min, prop_max).Comma().as_string(prop_initial);
    if (needed_parms & window_name_needed)
    {
        code.Comma().QuotedString(prop_window_name);
    }
    code.EndFunction();

    return true;
}

bool SpinCtrlGenerator::SettingsCode(Code& code)
{
    if (code.is_fortran())
    {
        if (code.IsTrue(prop_hexadecimal))
        {
            // wx_spin_ctrl_set_base returns a logical (wx_spin_ctrl.f90:108) and Fortran cannot
            // discard a function result; the BLOCK-scoped local keeps it out of the shared
            // scratch declarations gen_fortran.cpp owns.
            code.Str("block")
                .Eol()
                .Tab()
                .Str("logical :: set_base_ok")
                .Eol()
                .Tab()
                .Str("set_base_ok = wx_spin_ctrl_set_base(")
                .NodeName()
                .Str(", 16)")
                .Eol()
                .Str("end block");
        }
        if (code.node()->as_int(prop_inc) > 1)
        {
            // call wx_spin_ctrl_set_increment(spinCtrl, 2)  (wx_spin_ctrl.f90:146)
            code.Eol(eol_if_needed)
                .Str("call wx_spin_ctrl_set_increment(")
                .NodeName()
                .Comma()
                .as_string(prop_inc)
                .EndFunction();
        }
        return true;
    }

    if (code.is_julia())
    {
        // set_base(spinCtrl, 16) returns Bool so it carries no `!` (wxspinctrl_gen.jl:61);
        // set_increment! is void so the `!` stays (wxspinctrl_gen.jl:93).
        if (code.IsTrue(prop_hexadecimal))
        {
            code.Eol(eol_if_empty).Str("set_base(").NodeName().Str(", 16)");
        }
        if (code.node()->as_int(prop_inc) > 1)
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

    if (code.IsTrue(prop_hexadecimal))
    {
        code.Eol(eol_if_empty).NodeName().Function("SetBase(16").EndFunction();
    }

    if (code.node()->as_int(prop_inc) > 1)
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetIncrement(")
            .as_string(prop_inc)
            .EndFunction();
    }

    return true;
}

int SpinCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxSpinCtrl");

    ADD_ITEM_PROP(prop_min, "min")
    ADD_ITEM_PROP(prop_max, "max")
    ADD_ITEM_PROP(prop_initial, "value")

    if (node->as_int(prop_inc) > 1)
    {
        ADD_ITEM_PROP(prop_inc, "inc")
    }

    if (node->as_bool(prop_hexadecimal))
    {
        item.append_child("base").text().set("16");
    }

    if (node->HasValue(prop_style))
    {
        GenXrcStylePosSize(node, item);
    }
    else
    {
        // XRC is going to force the wxSP_ARROW_KEYS if we don't pass something. Since a spin
        // control can only be horizontal, we simply pass that flag.
        GenXrcPreStylePosSize(node, item, "wxSP_HORIZONTAL");
    }

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void SpinCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSpinCtrlXmlHandler");
}

bool SpinCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/spinctrl.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

//////////////////////////////////  SpinCtrlDoubleGenerator /////////////////////////////////////

wxObject* SpinCtrlDoubleGenerator::CreateMockup(Node* node, wxObject* parent)
{
    if (Project.get_CodePreference() == GenLang::ruby)
    {
        auto* widget = new wxStaticText(
            wxStaticCast(parent, wxWindow), wxID_ANY, "wxSpinCtrlDouble not available in wxRuby3",
            wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER_HORIZONTAL | wxBORDER_RAISED);
        widget->Wrap(DlgPoint(150));
        return widget;
    }
    auto* widget = new wxSpinCtrlDouble(wxStaticCast(parent, wxWindow), wxID_ANY,
                                        node->as_wxString(prop_value), DlgPoint(node, prop_pos),
                                        DlgSize(node, prop_size), GetStyleInt(node),
                                        node->as_double(prop_min), node->as_double(prop_max),
                                        node->as_double(prop_initial), node->as_double(prop_inc));

    if (node->as_int(prop_digits) > 0)
    {
        widget->SetDigits(node->as_int(prop_digits));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool SpinCtrlDoubleGenerator::ConstructionCode(Code& code)
{
    if (code.is_ffi())
    {
        Node* node = code.node();
        if (code.is_go())
        {
            // spinCtrlDouble := wx.NewSpinCtrlDouble(page.Ptr(), wx.ID_ANY, "", -1, -1, -1,
            //     -1, wx.SP_ARROW_KEYS, 0, 100, 0, 1)  (spinctrldouble_gen.go:50)
            code.NodeName().Str(" := ").Str(GetGoFactoryName("wxSpinCtrlDouble")).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Comma().QuotedString(prop_value);
            GenGoWindowPosSizeStyleArgs(code, "wxSP_ARROW_KEYS");
            code.Comma()
                .as_string(prop_min)
                .Comma()
                .as_string(prop_max)
                .Comma()
                .as_string(prop_initial)
                .Comma()
                .as_string(prop_inc)
                .EndFunction();
            return true;
        }
        if (code.is_julia())
        {
            // spinCtrlDouble = wxSpinCtrlDouble(page, KwxFFI.ID_ANY(), "", -1, -1, -1, -1,
            //     KwxFFI.SP_ARROW_KEYS(), 0.0, 100.0, 0.0, 1.0)  (wxspinctrldouble_gen.jl:3)
            code.AddAuto()
                .NodeName()
                .Str(" = wxSpinCtrlDouble(")
                .Str(GetJuliaParentRef(node))
                .Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().QuotedString(prop_value);
            GenJuliaWindowPosSizeStyleArgs(code, "KwxFFI.SP_ARROW_KEYS()");
            code.Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_min)))
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_max)))
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_initial)))
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_inc)))
                .EndFunction();
            return true;
        }
        if (code.is_luajit())
        {
            // local spinCtrlDouble = wx_classes.wxSpinCtrlDouble.Create(page, wx.ID_ANY, "",
            //     -1, -1, -1, -1, wx.SP_ARROW_KEYS, 0, 100, 0, 1)
            //     (wxspinctrldouble_gen.lua:22)
            code.AddAuto().NodeName().Str(" = wx_classes.wxSpinCtrlDouble.Create(");
            code.Str(GetLuaJITParentRef(node)).Comma();
            code.Str(GetLuaJITIdExpression(node)).Comma().QuotedString(prop_value);
            GenLuaJITWindowPosSizeStyleArgs(code, "wx.SP_ARROW_KEYS");
            code.Comma()
                .as_string(prop_min)
                .Comma()
                .as_string(prop_max)
                .Comma()
                .as_string(prop_initial)
                .Comma()
                .as_string(prop_inc)
                .EndFunction();
            return true;
        }
        if (code.is_fortran())
        {
            // spinCtrlDouble = wx_spin_ctrl_double_create(page, wxID_ANY(), "", -1, -1, -1, -1,
            //     wxSP_ARROW_KEYS(), 1.0_c_double, 100.0_c_double, 10.0_c_double, 0.1_c_double)
            //     (wx_spin_ctrl_double.f90:84)
            code.NodeName().Str(" = wx_spin_ctrl_double_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Comma().QuotedString(prop_value);
            GenFortranWindowPosSizeStyleArgs(code, "wxSP_ARROW_KEYS()");
            code.Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_min)) + "_c_double")
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_max)) + "_c_double")
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_initial)) + "_c_double")
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_inc)) + "_c_double")
                .EndFunction();
            return true;
        }
        if (code.is_rust())
        {
            // let spin_ctrl_double = wx::spin_ctrl_double::SpinCtrlDouble::new_full(&page,
            //     constants::ID_ANY(), "", wx::support::Rect::default(),
            //     constants::SP_ARROW_KEYS(), 0.0, 100.0, 0.0, 1.0);  (spin_ctrl_double.rs:96)
            // This factory's style slot is i32, so the constant is passed uncast.
            const std::string style_expression =
                node->HasValue(prop_style) ?
                    GetRustFlagExpression(node, node->as_string(prop_style)) :
                    std::string("constants::SP_ARROW_KEYS()");
            code.Str("let ").NodeName().Str(" = wx::spin_ctrl_double::SpinCtrlDouble::new_full(");
            code.Str(GetRustParentRef(node)).Comma();
            code.Str(RustIdExpression(node)).Comma().QuotedString(prop_value);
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
            code.Str(", ").Str(style_expression);
            code.Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_min)))
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_max)))
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_initial)))
                .Comma()
                .Str(EnsureFloatLiteral(node->as_string(prop_inc)));
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }
        // TypeScript: createWxSpinCtrlDouble(parent, id, value, x, y, width, height, style,
        //     min, max, initial, inc)  (wxSpinCtrlDouble_gen.ts:94)
        code.Str("const ").NodeName().Str(" = ").Str(GetTypeScriptFactoryName("wxSpinCtrlDouble"));
        code.Str("(").Str(GetTypeScriptParentRef(node)).Str(", ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Comma();
        code.QuotedString(prop_value);
        GenTypeScriptWindowPosSizeStyleArgs(code, "SP_ARROW_KEYS");
        code.Comma()
            .as_string(prop_min)
            .Comma()
            .as_string(prop_max)
            .Comma()
            .as_string(prop_initial)
            .Comma()
            .as_string(prop_inc);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName();
    auto needed_parms = code.WhatParamsNeeded("wxSP_ARROW_KEYS");
    Node* node = code.node();
    if (needed_parms == nothing_needed && node->as_int(prop_min) == 0 &&
        node->as_int(prop_max) == 100 && node->as_int(prop_initial) == 0 &&
        node->as_int(prop_inc) == 1)
    {
        if (node->as_string(prop_id) != "wxID_ANY")
        {
            code.Comma().as_string(prop_id);
        }
        code.EndFunction();
        return true;
    }
    code.Comma()
        .as_string(prop_id)
        .Comma()
        .Add("wxEmptyString")
        .Comma()
        .Pos()
        .Comma()
        .WxSize()
        .Comma()
        .Style();
    code.Comma()
        .as_string(prop_min)
        .Comma()
        .as_string(prop_max)
        .Comma()
        .as_string(prop_initial)
        .Comma()
        .as_string(prop_inc);
    if (needed_parms & window_name_needed)
    {
        code.Comma().QuotedString(prop_window_name);
    }
    code.EndFunction();

    return true;
}

bool SpinCtrlDoubleGenerator::SettingsCode(Code& code)
{
    if (code.IntValue(prop_digits) > 0)
    {
        if (code.is_fortran())
        {
            // call wx_spin_ctrl_double_set_digits(spinCtrlDouble, int(2, c_int32_t)) -- the
            // wrapper's digits dummy is integer(c_int32_t) (wx_spin_ctrl_double.f90:157).
            code.Str("call wx_spin_ctrl_double_set_digits(")
                .NodeName()
                .Str(", int(")
                .as_string(prop_digits)
                .Str(", c_int32_t))");
            return true;
        }
        if (code.is_julia())
        {
            // set_digits!(spinCtrlDouble, 2) -- receiver first, void so the `!` stays
            // (wxspinctrldouble_gen.jl:104).
            code.Str("set_digits!(").NodeName().Comma().as_string(prop_digits).EndFunction();
            return true;
        }
        code.NodeName().Function("SetDigits(").as_string(prop_digits).EndFunction();
    }

    return true;
}

int SpinCtrlDoubleGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxSpinCtrlDouble");

    ADD_ITEM_PROP(prop_min, "min")
    ADD_ITEM_PROP(prop_max, "max")
    ADD_ITEM_PROP(prop_initial, "value")
    ADD_ITEM_PROP(prop_digits, "digits")

    if (node->as_double(prop_inc) != 1)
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
        GenXrcPreStylePosSize(node, item, "wxSP_HORIZONTAL");
    }

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void SpinCtrlDoubleGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSpinCtrlDoubleXmlHandler");
}

bool SpinCtrlDoubleGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/spinctrl.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

bool SpinCtrlDoubleGenerator::AllowPropertyChange(wxPropertyGridEvent* event, NodeProperty* prop,
                                                  Node* node)
{
    if (prop->isProp(prop_digits))
    {
        auto newValue = event->GetValue();
        if (newValue.GetInteger() > 20)
        {
            event->SetValidationFailureMessage("You can't specify more than 20 digits.");
            event->Veto();
            return false;
        }
        return true;
    }
    return BaseGenerator::AllowPropertyChange(event, prop, node);
}
