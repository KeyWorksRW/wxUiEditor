//////////////////////////////////////////////////////////////////////////
// Purpose:   wxContextHelpButton generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2023-2024 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/cshelp.h>

#include "ffi_names.h"                   // GetFortran/Julia/LuaJIT/Go/Rust/TypeScriptParentRef
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "node.h"                        // Node class
#include "pugixml.hpp"                   // xml read/write/create/process
#include "utils.h"                       // Utility functions that work with properties
#include "write_code.h"                  // WriteCode -- Write code to Scintilla or file
#include "wxue_namespace/wxue_string.h"  // wxue::string, wxue::string_view

#include "gen_ctx_help_btn.h"

wxObject* CtxHelpButtonGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxContextHelpButton(wxStaticCast(parent, wxWindow), wxID_CONTEXT_HELP,
                                           DlgPoint(node, prop_pos), DlgSize(node, prop_size),
                                           GetStyleInt(node));

    return widget;
}

bool CtxHelpButtonGenerator::ConstructionCode(Code& code)
{
    // wxContextHelpButton is a plain wxBitmapButton subclass, so all six kwxFFI lanes construct it
    // through the plain-window factory shape -- wx_context_help_button_create
    // (wx_context_help_button.f90:14), wxContextHelpButton (wxcontexthelpbutton_gen.jl:3),
    // wx_classes.wxContextHelpButton.Create (wxcontexthelpbutton_gen.lua:22),
    // wx.NewContextHelpButton (contexthelpbutton_gen.go:21), ContextHelpButton::new_full
    // (src/context_help_button.rs:63) and createWxContextHelpButton
    // (wxContextHelpButton_gen.ts:16).
    //
    // The id needs its own spelling: the class's declared id is wxID_CONTEXT_HELP, and NO binding
    // exports that constant (surface: X ID_CONTEXT_HELP for fortran, go, julia, lua, rust and
    // typescript). wxWidgets fixes its value at 5112 (kwxFetch/include/wx/defs.h:1859: wxID_OK =
    // 5100, then CANCEL..RESET, then CONTEXT_HELP), so the numeric literal is emitted for that id
    // and every other id keeps the binding's constant expression.
    //
    // The style dummy is integer(c_long) in Fortran and `bigint` in TypeScript, and
    // wxContextHelpButton declares no style property (src/xml/buttons.xml:303-309), so both lanes
    // need their own conversion -- GenFfiWindowCtor() would emit a plain `0` for either.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const bool is_context_help_id =
            !node->HasValue(prop_id) || node->as_string(prop_id) == "wxID_CONTEXT_HELP";
        const std::string id_expression = is_context_help_id ? std::string("5112") : std::string();

        if (code.is_fortran())
        {
            // ctx_help_btn = wx_context_help_button_create(form_window, 5112, -1, -1, -1, -1,
            //     int(0, kind=c_long))
            code.NodeName().Str(" = wx_context_help_button_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(id_expression.empty() ? GetFortranIdExpression(node) : id_expression);
            GenFortranWindowPosSizeStyleArgs(code, "0", true);
            code.EndFunction();
            return true;
        }

        if (code.is_julia())
        {
            // ctx_help_btn = wxContextHelpButton(frame, 5112, -1, -1, -1, -1, 0)
            code.AddAuto().NodeName().Str(" = wxContextHelpButton(").Str(GetJuliaParentRef(node));
            code.Comma().Str(id_expression.empty() ? GetJuliaIdExpression(node) : id_expression);
            GenJuliaWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            // local ctx_help_btn = wx_classes.wxContextHelpButton.Create(frame, 5112, -1, -1, -1,
            //     -1, 0)
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxContextHelpButton.Create(")
                .Str(GetLuaJITParentRef(node));
            code.Comma().Str(id_expression.empty() ? GetLuaJITIdExpression(node) : id_expression);
            GenLuaJITWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_go())
        {
            // ctx_help_btn := wx.NewContextHelpButton(state.frame.Ptr(), 5112, -1, -1, -1, -1, 0)
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxContextHelpButton"))
                .Str("(")
                .Str(GetGoParentRef(node));
            if (id_expression.empty())
            {
                GenGoWindowIdArg(code);
            }
            else
            {
                code.Comma().Str(id_expression);
            }
            GenGoWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            // let ctx_help_btn = ContextHelpButton::new_full(&frame, 5112,
            //     wx::support::Rect::default(), 0);
            // new_full declares `style: c_long` (src/context_help_button.rs:63), while every
            // constant accessor and the "0" literal are i32, so the style is cast explicitly.
            // Parenthesized so a multi-piece mask keeps its operands in one cast.
            code.Str("let ").NodeName().Str(" = ").Str(GetRustFactoryName("wxContextHelpButton"));
            code.Str("::new_full(").Str(GetRustParentRef(node)).Comma();
            code.Str(id_expression.empty() ? GetRustIdExpression(node) : id_expression);
            code.Comma().Str(GetRustRectFromNode(node));
            code.Comma().Str("(").Str(GetFfiFactoryStyle(code, "0"));
            code.Str(") as std::os::raw::c_long");
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        // const ctx_help_btn = createWxContextHelpButton(frame.ptr, 5112, -1, -1, -1, -1,
        //     BigInt(0))!;
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxContextHelpButton"))
            .Str("(")
            .Str(GetTypeScriptParentRef(node))
            .Str(", ");
        if (!id_expression.empty())
        {
            code.Str(id_expression);
        }
        else if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", true);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();

    // TODO: [Randalphwa - 12-18-2023] Usually you only need the parent.
    code.ValidParentName().Comma().as_string(prop_id);

    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool CtxHelpButtonGenerator::SettingsCode(Code& code)
{
    // wxContextHelpButton declares no bitmap/position/margins property
    // (src/xml/buttons.xml:303-309), so the bitmap path below never fires for the kwxFFI lanes. The
    // guard keeps PythonBtnBitmapCode() -- which writes Python source -- from ever reaching an FFI
    // file if the class later gains the Bitmaps interface.
    if (code.is_ffi())
    {
        return true;
    }

    if (code.HasValue(prop_bitmap))
    {
        if (code.HasValue(prop_position))
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetBitmapPosition(")
                .as_string(prop_position)
                .EndFunction();
        }

        if (code.HasValue(prop_margins))
        {
            auto size = code.node()->as_wxSize(prop_margins);
            code.Eol(eol_if_needed).NodeName().Function("SetBitmapMargins(");
            code.itoa(size.GetWidth()).Comma().itoa(size.GetHeight()).EndFunction();
        }

        if (code.is_cpp())
        {
            GenBtnBitmapCode(code.node(), code.GetCode());
        }
        else
        {
            PythonBtnBitmapCode(code);
        }
    }

    return true;
}

bool CtxHelpButtonGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                         std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/cshelp.h>", set_src, set_hdr);
    return true;
}

int CtxHelpButtonGenerator::GenXrcObject(Node* /* node */, pugi::xml_node& /* object */,
                                         size_t /* xrc_flags */)
{
    return BaseGenerator::xrc_not_supported;
}

std::optional<wxue::string> CtxHelpButtonGenerator::GetWarning(Node* node, GenLang language)
{
    switch (language)
    {
        case GenLang::xrc:
            {
                wxue::string msg;
                if (auto* form = node->get_Form(); form && form->HasValue(prop_class_name))
                {
                    msg << form->as_string(prop_class_name) << ": ";
                }
                msg << " XRC currently does not support wxContextHelpButton ";
                return msg;
            }
        default:
            return {};
    }
}
