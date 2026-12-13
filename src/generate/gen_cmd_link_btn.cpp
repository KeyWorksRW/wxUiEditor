//////////////////////////////////////////////////////////////////////////
// Purpose:   wxCommandLinkButton generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/commandlinkbutton.h>  // wxCommandLinkButtonBase and wxGenericCommandLinkButton classes

#include "ffi_names.h"      // GetFortranParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties
#include "write_code.h"     // WriteCode -- Write code to Scintilla or file

#include "gen_cmd_link_btn.h"

wxObject* CommandLinkBtnGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxCommandLinkButton(wxStaticCast(parent, wxWindow), wxID_ANY,
                                           node->as_wxString(prop_main_label),
                                           node->as_wxString(prop_note), DlgPoint(node, prop_pos),
                                           DlgSize(node, prop_size), GetStyleInt(node));

    if (node->as_bool(prop_default))
    {
        widget->SetDefault();
    }

    if (node->as_bool(prop_auth_needed))
    {
        widget->SetAuthNeeded();
    }

    if (node->HasValue(prop_bitmap))
    {
        widget->SetBitmap(node->as_wxBitmapBundle(prop_bitmap));

        if (node->HasValue(prop_disabled_bmp))
        {
            widget->SetBitmapDisabled(node->as_wxBitmapBundle(prop_disabled_bmp));
        }

        if (node->HasValue(prop_pressed_bmp))
        {
            widget->SetBitmapPressed(node->as_wxBitmapBundle(prop_pressed_bmp));
        }

        if (node->HasValue(prop_focus_bmp))
        {
            widget->SetBitmapFocus(node->as_wxBitmapBundle(prop_focus_bmp));
        }

        if (node->HasValue(prop_current))
        {
            widget->SetBitmapCurrent(node->as_wxBitmapBundle(prop_current));
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool CommandLinkBtnGenerator::ConstructionCode(Code& code)
{
    // wxCommandLinkButton is a wxButton subclass with a second text argument, so the six kwxFFI
    // factories take (parent, id, main_label, note, ...) -- the generic tail emits the C++
    // constructor shape, which none of them provide. Go stays on the generic tail: its
    // `wx.NewCommandLinkButton(...)` path already matches the wrapper
    // (commandlinkbutton_gen.go:21).

    if (code.is_fortran())
    {
        // btn2 = wx_command_link_button_create(form_window, wxID_ANY(), "MyButton", "my note",
        //     -1, -1, -1, -1, 0)  (wx_command_link_button.f90:23).
        code.NodeName()
            .Str(" = wx_command_link_button_create(")
            .Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma().QuotedString(prop_main_label);
        code.Comma().QuotedString(prop_note);
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // btn2 = wxCommandLinkButton(page, KwxFFI.ID_ANY(), "MyButton", "my note", -1, -1, -1,
        //     -1, 0) -- the factory is the class name and takes the parent wrapper
        // (wxcommandlinkbutton_gen.jl:3).
        code.AddAuto()
            .NodeName()
            .Str(" = wxCommandLinkButton(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma();
        code.QuotedString(prop_main_label);
        code.Comma().QuotedString(prop_note);
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local btn2 = wx_classes.wxCommandLinkButton.Create(page, wx.ID_ANY, "MyButton",
        //     "my note", -1, -1, -1, -1, 0)  (wxcommandlinkbutton_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxCommandLinkButton.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma();
        code.QuotedString(prop_main_label);
        code.Comma().QuotedString(prop_note);
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let btn2 = CommandLinkButton::new(&page, "MyButton", "my note");
        // The kwxRust builder derives id/rect/style itself (command_link_button.rs:58); the
        // snake_case local is the binding the sizer lines already reference.
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxCommandLinkButton")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Comma();
        code.QuotedString(prop_main_label);
        code.Comma().QuotedString(prop_note);
        code.EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const btn2 = createWxCommandLinkButton(page.ptr, ID_ANY,
        //     createWxString("MyButton").ptr, createWxString("my note").ptr, -1, -1, -1, -1, 0)!;
        // (wxCommandLinkButton_gen.ts:63).
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxCommandLinkButton"))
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
        code.Str(", createWxString(");
        code.QuotedString(prop_main_label);
        code.Str(").ptr, createWxString(");
        code.QuotedString(prop_note);
        code.Str(").ptr");
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_main_label);
    code.Comma().QuotedString(prop_note).PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool CommandLinkBtnGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_default))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetDefault(").EndFunction();
    }

    if (code.IsTrue(prop_auth_needed))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetAuthNeeded(").EndFunction();
    }

    if (code.HasValue(prop_bitmap))
    {
        if (code.is_cpp())
        {
            GenBtnBitmapCode(code.node(), code);
        }
        else
        {
            PythonBtnBitmapCode(code);
        }
    }
    return true;
}

bool CommandLinkBtnGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/commandlinkbutton.h>", set_src, set_hdr);
    return true;
}

int CommandLinkBtnGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCommandLinkButton");

    ADD_ITEM_PROP(prop_main_label, "label")
    ADD_ITEM_PROP(prop_note, "note")
    ADD_ITEM_BOOL(prop_default, "default")

    GenXrcBitmap(node, item, xrc_flags);
    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void CommandLinkBtnGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCommandLinkButtonXmlHandler");
}
