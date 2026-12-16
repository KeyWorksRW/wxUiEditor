/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxStdDialogButtonSizer generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <array>

#include <wx/button.h>
#include <wx/cshelp.h>  // Context-sensitive help support classes
#include <wx/sizer.h>
#include <wx/statline.h>

#include "gen_std_dlgbtn_sizer.h"

#include "code.h"                        // Code -- Helper class for generating code
#include "eventhandler_dlg.h"            // EventHandlerDlg static functions
#include "ffi_names.h"                   // GetGoFormReceiver
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "lambdas.h"                     // Functions for formatting and storage of lambda events
#include "node.h"                        // Node class
#include "utils.h"                       // Utility functions that work with properties
#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "pugixml.hpp"  // xml read/write/create/process

#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

namespace
{
    bool CanUseCreateStdDialogButtonSizer(Node* node)
    {
        // The CreateStdDialogButtonSizer() code does not support a wxID_SAVE or
        // wxID_CONTEXT_HELP button even though wxStdDialogButtonSizer does support it.

        return node->get_Form()->is_Gen(gen_wxDialog) &&
               (!node->as_bool(prop_Save) && !node->as_bool(prop_ContextHelp));
    }

    void BuildDialogButtonFlags(Node* node, wxue::string& flags, std::string_view def_btn_name)
    {
        auto AddBitFlag = [&](std::string_view flag)
        {
            if (!flags.empty())
            {
                flags << '|';
            }
            flags << flag;
        };

        if (node->as_bool(prop_OK))
        {
            AddBitFlag("wxOK");
        }
        else if (node->as_bool(prop_Yes))
        {
            AddBitFlag("wxYES");
        }

        if (node->as_bool(prop_No))
        {
            AddBitFlag("wxNO");
        }

        if (node->as_bool(prop_Cancel))
        {
            AddBitFlag("wxCANCEL");
        }
        else if (node->as_bool(prop_Close))
        {
            AddBitFlag("wxCLOSE");
        }

        if (node->as_bool(prop_Apply))
        {
            AddBitFlag("wxAPPLY");
        }

        if (node->as_bool(prop_Help))
        {
            AddBitFlag("wxHELP");
        }

        if (def_btn_name != "OK" && def_btn_name != "Yes")
        {
            AddBitFlag("wxNO_DEFAULT");
        }
    }

    void SetDefaultButton(Code& code, std::string_view def_btn_name)
    {
        if (def_btn_name == "Close" || def_btn_name == "Cancel")
        {
            code.Eol()
                .NodeName()
                .Function("GetCancelButton()")
                .Function("SetDefault(")
                .EndFunction();
        }
        else if (def_btn_name == "Apply")
        {
            code.Eol()
                .NodeName()
                .Function("GetApplyButton()")
                .Function("SetDefault(")
                .EndFunction();
        }
    }

    wxue::string GenerateButtonName(const Code& code, std::string_view var_name)
    {
        wxue::string btn_name;
        if (code.is_cpp())
        {
            btn_name = var_name;
        }
        else
        {
            btn_name = "_";
            for (const auto& character: var_name)
            {
                btn_name += static_cast<char>(std::tolower(character));
            }
        }
        return btn_name;
    }

    void AddContextHelpButton(Code& code, std::string_view button_id)
    {
        code.Eol().NodeName().Function("AddButton(");
        code.CreateClass(false, "wxContextHelpButton", false);
        code.FormParent().Comma().Add(button_id).Str(")").EndFunction();
    }

    void AddNamedButton(Code& code, std::string_view btn_name, std::string_view button_id,
                        std::string_view var_name, std::string_view def_btn_name)
    {
        code.Eol();
        code.NodeName();
        code.Str(btn_name).CreateClass(false, "wxButton");
        code.FormParent().Comma().Add(button_id).EndFunction();

        code.Eol().NodeName().Function("AddButton(");
        code.NodeName();
        code.Str(btn_name).EndFunction();

        if (def_btn_name == var_name)
        {
            code.Eol();
            code.NodeName();
            code.Str(btn_name).Function("SetDefault(").EndFunction();
        }
    }

    void AddSimpleButton(Code& code, std::string_view button_id)
    {
        code.Eol().NodeName().Function("AddButton(");
        code.CreateClass(false, "wxButton", false);
        code.FormParent().Comma().Add(button_id).Str(")").EndFunction();
    }
}  // namespace

wxObject* StdDialogButtonSizerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    wxDialog* dialog = wxDynamicCast(parent, wxDialog);
    auto* sizer = new wxStdDialogButtonSizer();

    sizer->SetMinSize(node->as_wxSize(prop_minimum_size));

    if (node->as_bool(prop_OK))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_OK));
    }
    else if (node->as_bool(prop_Yes))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_YES));
        if (dialog)
        {
            dialog->SetAffirmativeId(wxID_YES);
        }
    }
    else if (node->as_bool(prop_Save))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_SAVE));
        if (dialog)
        {
            dialog->SetAffirmativeId(wxID_SAVE);
        }
    }
    if (node->as_bool(prop_No))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_NO));
        if (dialog)
        {
            dialog->SetEscapeId(wxID_NO);
        }
    }

    if (node->as_bool(prop_Cancel))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_CANCEL));
    }
    else if (node->as_bool(prop_Close))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_CLOSE));
        if (dialog)
        {
            dialog->SetEscapeId(wxID_CLOSE);
        }
    }

    if (node->as_bool(prop_Apply))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_APPLY));
    }

    if (node->as_bool(prop_Help))
    {
        sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_HELP));
    }
    else if (node->as_bool(prop_ContextHelp))
    {
        // sizer->AddButton(new wxButton(wxStaticCast(parent, wxWindow), wxID_CONTEXT_HELP, "?"));
        sizer->AddButton(
            new wxContextHelpButton(wxStaticCast(parent, wxWindow), wxID_CONTEXT_HELP));
    }

    sizer->Realize();

    if (node->as_bool(prop_static_line))
    {
        auto* topsizer = new wxBoxSizer(wxVERTICAL);
        topsizer->Add(new wxStaticLine(wxDynamicCast(parent, wxWindow)),
                      wxSizerFlags().Expand().DoubleBorder(wxBOTTOM));
        topsizer->Add(sizer, wxSizerFlags().Expand());
        return topsizer;
    }

    return sizer;
}

bool StdDialogButtonSizerGenerator::ConstructionCode(Code& code)
{
    code.AddAuto();

    Node* node = code.node();
    const wxue::string& def_btn_name = node->as_string(prop_default_button);

    if (code.is_fortran())
    {
        // std_btn = wx_dialog_create_std_dialog_button_sizer(form_window,
        //     int(ior(wxOK(), wxCANCEL()), kind=c_long)) -- the wrapper creates the buttons and
        // realizes them in one call (wx_dialog.f90:257); its flags dummy is integer(c_long). No
        // separate realize is emitted. The outer sizer's add_sizer is emitted by
        // GenFortranSizerItem().
        code.NodeName()
            .Str(" = wx_dialog_create_std_dialog_button_sizer(")
            .Str(GetFortranFormVar(node->get_Form()))
            .Comma();
        std::string flags;
        auto append_flag = [&flags](std::string_view expression)
        {
            if (expression.empty())
            {
                return;
            }
            if (flags.empty())
            {
                flags = expression;
                return;
            }
            flags = "ior(" + flags + ", " + std::string(expression) + ")";
        };
        if (node->as_bool(prop_OK))
        {
            append_flag(code.FfiConstant("OK"));
        }
        else if (node->as_bool(prop_Yes))
        {
            append_flag(code.FfiConstant("YES"));
        }
        if (node->as_bool(prop_No))
        {
            append_flag(code.FfiConstant("NO"));
        }
        if (node->as_bool(prop_Cancel))
        {
            append_flag(code.FfiConstant("CANCEL"));
        }
        else if (node->as_bool(prop_Close))
        {
            append_flag(code.FfiConstant("CLOSE"));
        }
        if (node->as_bool(prop_Apply))
        {
            append_flag(code.FfiConstant("APPLY"));
        }
        if (node->as_bool(prop_Help))
        {
            append_flag(code.FfiConstant("HELP"));
        }
        code.Str("int(").Str(flags.empty() ? "0" : flags).Str(", kind=c_long)");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // std_btn = create_std_dialog_button_sizer(dialog, KwxFFI.OK() | KwxFFI.CANCEL())
        // The kwxJulia helper takes the dialog first (wxdialog_gen.jl:179) and realizes the
        // buttons in one call, so no separate realize!() is emitted. The outer sizer's
        // add_sizer!(..., std_btn, ...) is emitted by GenJuliaSizerItem().
        code.NodeName()
            .Str(" = create_std_dialog_button_sizer(")
            .Str(GetJuliaFormVar(node->get_Form()))
            .Comma();
        std::string flags;
        auto append_flag = [&flags](std::string_view expression)
        {
            if (expression.empty())
            {
                return;
            }
            if (!flags.empty())
            {
                flags += " | ";
            }
            flags += expression;
        };
        if (node->as_bool(prop_OK))
        {
            append_flag(code.FfiConstant("OK"));
        }
        else if (node->as_bool(prop_Yes))
        {
            append_flag(code.FfiConstant("YES"));
        }
        if (node->as_bool(prop_No))
        {
            append_flag(code.FfiConstant("NO"));
        }
        if (node->as_bool(prop_Cancel))
        {
            append_flag(code.FfiConstant("CANCEL"));
        }
        else if (node->as_bool(prop_Close))
        {
            append_flag(code.FfiConstant("CLOSE"));
        }
        if (node->as_bool(prop_Apply))
        {
            append_flag(code.FfiConstant("APPLY"));
        }
        if (node->as_bool(prop_Help))
        {
            append_flag(code.FfiConstant("HELP"));
        }
        code.Str(flags.empty() ? "0" : flags).EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // kwxGO creates the sizer on the dialog: stdBtn := state.dialog.CreateStdDialogButtonSizer(
        // wx.OK | wx.CANCEL). The wrapper creates the buttons and realizes them in one call, so
        // no separate Realize() is emitted. The outer sizer's AddSizerFlags(stdBtn, ...) is emitted
        // by GenGoSizerItem() with the raw handle (no .Ptr()).
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFormReceiver(node->get_Form()))
            .Str(".CreateStdDialogButtonSizer(");
        wxue::string flags;
        BuildDialogButtonFlags(node, flags, def_btn_name);
        if (flags.empty())
        {
            code.Str("0");
        }
        else
        {
            // gofmt requires spaces around the bitwise-or, so join the translated constants
            // with " | " rather than letting Add() emit a bare "|".
            const wxue::ViewVector parts(flags, "|", wxue::TRIM::both);
            bool is_first = true;
            for (const auto& part: parts)
            {
                if (part.empty())
                {
                    continue;
                }
                if (!is_first)
                {
                    code.Str(" | ");
                }
                code.Add(part);
                is_first = false;
            }
        }
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let std_btn = dialog.create_std_button_sizer(constants::OK() | constants::CANCEL())
        //     .expect("wxDialog_CreateStdDialogButtonSizer returned null");
        // kwxRust returns Option<StdDialogButtonSizer> (dialog.rs:212), so the handle is unwrapped
        // before it is added. The wrapper creates and realizes the buttons in one call, so no
        // separate realize() is emitted. AddAuto() at the top of ConstructionCode() already wrote
        // the `let ` keyword, so this branch adds only the assignment and the call.
        code.NodeName();
        code.Str(" = ").Str(GetRustFormVar(node->get_Form())).Str(".create_std_button_sizer(");

        std::string flags;
        if (node->as_bool(prop_OK))
        {
            flags = code.FfiConstant("OK");
        }
        else if (node->as_bool(prop_Yes))
        {
            flags = code.FfiConstant("YES");
        }
        if (node->as_bool(prop_No))
        {
            flags += (flags.empty() ? "" : " | ") + code.FfiConstant("NO");
        }
        if (node->as_bool(prop_Cancel))
        {
            flags += (flags.empty() ? "" : " | ") + code.FfiConstant("CANCEL");
        }
        else if (node->as_bool(prop_Close))
        {
            flags += (flags.empty() ? "" : " | ") + code.FfiConstant("CLOSE");
        }
        if (node->as_bool(prop_Apply))
        {
            flags += (flags.empty() ? "" : " | ") + code.FfiConstant("APPLY");
        }
        if (node->as_bool(prop_Help))
        {
            flags += (flags.empty() ? "" : " | ") + code.FfiConstant("HELP");
        }
        if (flags.empty())
        {
            flags = "0";
        }
        code.Str(flags).Str(")");
        code.Eol().Tab().Str(".expect(\"wxDialog_CreateStdDialogButtonSizer returned null\")");
        code.Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // const stdBtn = dialog.CreateStdDialogButtonSizer(BigInt(OK | CANCEL))!. The wrapper
        // creates the buttons and realizes them in one call, so no separate Realize() is emitted.
        // The outer sizer's AddSizer(stdBtn.ptr, ...) is emitted by GenTypeScriptSizerItem().
        // AddAuto() above already emitted the `let ` keyword for a local TypeScript variable.
        code.NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFormVar(node->get_Form()))
            .Str(".CreateStdDialogButtonSizer(");

        wxue::string flags;
        BuildDialogButtonFlags(node, flags, def_btn_name);
        code.Str("BigInt(");
        if (flags.empty())
        {
            code.Str("0");
        }
        else
        {
            code.Add(flags);
        }
        code.Str("))!").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_luajit())
    {
        // local stdBtn = dialog:CreateStdDialogButtonSizer(wx.OK + wx.CANCEL)
        // The wrapper creates the buttons and realizes them in one call (wxdialog_gen.lua:150), so
        // no separate Realize() is emitted. The outer sizer's AddSizer(stdBtn, ...) is emitted by
        // GenLuaJITSizerItem(). Lua has no bitwise-or, so the flag mask is summed.
        code.NodeName().Str(" = ").Str(GetLuaJITFormVar(node->get_Form()));
        code.Function("CreateStdDialogButtonSizer(");
        wxue::string flags;
        BuildDialogButtonFlags(node, flags, def_btn_name);
        if (flags.empty())
        {
            code.Str("0");
        }
        else
        {
            code.Str(GetLuaJITFlagExpression(node, flags));
        }
        code.EndFunction();
        return true;
    }

    if (CanUseCreateStdDialogButtonSizer(node))
    {
        code.NodeName().Assign().FormFunction("CreateStdDialogButtonSizer(");

        wxue::string flags;
        BuildDialogButtonFlags(node, flags, def_btn_name);

        code.Add(flags).EndFunction();
        SetDefaultButton(code, def_btn_name);

        return true;
    }

    code.NodeName().CreateClass(false, "wxStdDialogButtonSizer").EndFunction();

    const wxSize min_size = node->as_wxSize(prop_minimum_size);
    if (min_size.GetX() != -1 || min_size.GetY() != -1)
    {
        code.Eol().NodeName().Function("SetMinSize(") << min_size.GetX() << ", " << min_size.GetY();
        code.EndFunction();
    }

    auto lambda_AddButton = [&](std::string_view var_name, std::string_view button_id)
    {
        if (button_id == "wxID_CONTEXT_HELP")
        {
            AddContextHelpButton(code, button_id);
            return;
        }
        if (!code.is_local_var() || def_btn_name == var_name)
        {
            const wxue::string btn_name = GenerateButtonName(code, var_name);
            AddNamedButton(code, btn_name, button_id, var_name, def_btn_name);
        }
        else
        {
            AddSimpleButton(code, button_id);
        }
    };

    // You can only have one of: Ok, Yes, Save
    if (node->as_bool(prop_OK))
    {
        lambda_AddButton("OK", "wxID_OK");
    }
    else if (node->as_bool(prop_Yes))
    {
        lambda_AddButton("Yes", "wxID_YES");
    }
    else if (node->as_bool(prop_Save))
    {
        lambda_AddButton("Save", "wxID_SAVE");
    }

    if (node->as_bool(prop_No))
    {
        lambda_AddButton("No", "wxID_NO");
    }

    // You can only have one of: Cancel, Close
    if (node->as_bool(prop_Cancel))
    {
        lambda_AddButton("Cancel", "wxID_CANCEL");
    }
    else if (node->as_bool(prop_Close))
    {
        lambda_AddButton("Close", "wxID_CLOSE");
    }

    if (node->as_bool(prop_Apply))
    {
        lambda_AddButton("Apply", "wxID_APPLY");
    }

    // You can only have one of: Help, ContextHelp
    if (node->as_bool(prop_Help))
    {
        lambda_AddButton("Help", "wxID_HELP");
    }
    else if (node->as_bool(prop_ContextHelp))
    {
        lambda_AddButton("ContextHelp", "wxID_CONTEXT_HELP");
    }
    code.Eol().NodeName().Function("Realize(").EndFunction();
    return true;
}

// ConstructionCode() reads the default button and the nine button flags; minimum_size is emitted
// by the same function and is framework-handled. prop_static_line is C++/Python/Ruby only -- the
// kwx languages attach the sizer without the separated static line -- so it is deliberately
// absent and will be reported when set.
auto StdDialogButtonSizerGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_default_button,
        prop_OK,
        prop_Yes,
        prop_Save,
        prop_No,
        prop_Cancel,
        prop_Close,
        prop_Apply,
        prop_Help,
        prop_ContextHelp,
    });
    return handled;
}

namespace
{
    void AddXrcButton(pugi::xml_node& parent_item, const char* button_id, Node* node,
                      const char* default_name)
    {
        pugi::xml_node button_parent = parent_item.append_child("object");
        button_parent.append_attribute("class").set_value("button");

        pugi::xml_node button = button_parent.append_child("object");
        button.append_attribute("class").set_value("wxButton");
        button.append_attribute("name").set_value(button_id);

        if (node->is_PropValue(prop_default_button, default_name))
        {
            button.append_child("default").text().set(1);
        }
    }

    void AddXrcContextHelpButton(pugi::xml_node& parent_item)
    {
        pugi::xml_node button_parent = parent_item.append_child("object");
        button_parent.append_attribute("class").set_value("button");

        pugi::xml_node button = button_parent.append_child("object");
        button.append_attribute("class").set_value("wxButton");
        button.append_attribute("name").set_value("wxID_CONTEXT_HELP");
        button.append_child("label").text().set("?");
    }

    pugi::xml_node SetupXrcItemWithStaticLine(Node* node, pugi::xml_node& object)
    {
        object.append_attribute("class").set_value("sizeritem");
        object.append_child("flag").text().set("wxLEFT|wxRIGHT|wxTOP|wxEXPAND");
        object.append_child("border").text().set("5");

        pugi::xml_node item = object.append_child("object");
        item.append_attribute("class").set_value("wxBoxSizer");
        item.append_child("orient").text().set("wxVERTICAL");

        item = item.append_child("object");
        item.append_attribute("class").set_value("sizeritem");
        item.append_child("flag").text().set("wxBOTTOM|wxEXPAND");
        item.append_child("border").text().set("5");

        item = item.append_child("object");
        item.append_attribute("class").set_value("wxStaticLine");

        item = object.parent().append_child("object");
        GenXrcSizerItem(node, item);
        return item.append_child("object");
    }
}  // namespace

int StdDialogButtonSizerGenerator::GenXrcObject(Node* node, pugi::xml_node& object,
                                                size_t /* xrc_flags */)
{
    pugi::xml_node item;
    int result = BaseGenerator::xrc_sizer_item_created;

    if (node->get_Parent()->is_Sizer())
    {
        // BUGBUG: [Randalphwa - 08-06-2023] XRC currently lacks a <platform> wrapper, so the
        // static line separator is emitted unconditionally. On macOS this is incorrect — C++
        // uses CreateSeparatedSizer (platform-aware) and omits the separator on Mac.

        if (node->as_bool(prop_static_line))
        {
            item = SetupXrcItemWithStaticLine(node, object);
        }
        else
        {
            GenXrcSizerItem(node, object);
            item = object.append_child("object");
        }
    }
    else
    {
        item = object;
        result = BaseGenerator::xrc_updated;
    }

    item.append_attribute("class").set_value("wxStdDialogButtonSizer");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));

    if (node->HasValue(prop_minimum_size))
    {
        item.append_child("minsize").text().set(node->as_string(prop_minimum_size));
    }

    // You can only have one of: Ok, Yes, Save
    if (node->as_bool(prop_OK))
    {
        AddXrcButton(item, "wxID_OK", node, "OK");
    }
    else if (node->as_bool(prop_Yes))
    {
        AddXrcButton(item, "wxID_YES", node, "Yes");
    }
    else if (node->as_bool(prop_Save))
    {
        AddXrcButton(item, "wxID_SAVE", node, "Save");
    }

    if (node->as_bool(prop_No))
    {
        AddXrcButton(item, "wxID_NO", node, "No");
    }

    // You can only have one of: Cancel, Close
    if (node->as_bool(prop_Cancel))
    {
        AddXrcButton(item, "wxID_CANCEL", node, "Cancel");
    }
    else if (node->as_bool(prop_Close))
    {
        AddXrcButton(item, "wxID_CLOSE", node, "Close");
    }

    if (node->as_bool(prop_Apply))
    {
        AddXrcButton(item, "wxID_APPLY", node, "Apply");
    }

    // You can only have one of: Help, ContextHelp
    if (node->as_bool(prop_Help))
    {
        AddXrcButton(item, "wxID_HELP", node, "Help");
    }
    else if (node->as_bool(prop_ContextHelp))
    {
        AddXrcContextHelpButton(item);
    }

    return result;
}

void StdDialogButtonSizerGenerator::RequiredHandlers(Node* /* node unused */,
                                                     std::set<std::string>& handlers)
{
    handlers.emplace("wxStdDialogButtonSizerXmlHandler");
}

namespace
{
    [[nodiscard]] std::string GetEventCodeForLanguage(GenLang language, std::string_view value)
    {
        switch (language)
        {
            case GenLang::cplusplus:
                return EventHandlerDlg::GetCppValue(value);
            case GenLang::python:
                return EventHandlerDlg::GetPythonValue(value);
            case GenLang::ruby:
                return EventHandlerDlg::GetRubyValue(value);

            default:
                // kwx FFI languages have no event-handler value mapping -- generate no
                // handler code for them.
                return std::string {};
        }
    }

    constexpr auto button_suffix_map =
        std::to_array<std::pair<std::string_view, std::string_view>>({
            { "OKButton", "_ok" },
            { "YesButton", "_yes" },
            { "SaveButton", "_save" },
            { "NoButton", "_no" },
            { "CancelButton", "_cancel" },
            { "CloseButton", "_close" },
            { "HelpButton", "_help" },
            { "ContextHelpButton", "_ctx_help" },
            { "ApplyButton", "_apply" },
        });

    [[nodiscard]] std::string_view GetButtonIdSuffix(std::string_view event_name)
    {
        for (const auto& [prefix, suffix]: button_suffix_map)
        {
            if (event_name.starts_with(prefix))
            {
                return suffix;
            }
        }
        return {};
    }

    constexpr auto button_id_map = std::to_array<std::pair<std::string_view, std::string_view>>({
        { "OKButton", "wxID_OK" },
        { "YesButton", "wxID_YES" },
        { "SaveButton", "wxID_SAVE" },
        { "ApplyButton", "wxID_APPLY" },
        { "NoButton", "wxID_NO" },
        { "CancelButton", "wxID_CANCEL" },
        { "CloseButton", "wxID_CLOSE" },
        { "HelpButton", "wxID_HELP" },
        { "ContextHelpButton", "wxID_CONTEXT_HELP" },
    });

    [[nodiscard]] std::string_view GetButtonIdConstant(std::string_view event_name)
    {
        for (const auto& [prefix, id_btn]: button_id_map)
        {
            if (event_name.starts_with(prefix))
            {
                return id_btn;
            }
        }
        return {};
    }

    void GenerateHandlerCode(Code& handler, const Code& code, const std::string& event_code,
                             NodeEvent* event, const std::string& class_name, std::string& comma)
    {
        if (event_code.find('[') != std::string::npos)
        {
            // BUGBUG: [Randalphwa - 08-19-2025] Why aren't we supporting Python and Ruby lambdas
            // like we do in gen_events.cpp
            if (!code.is_cpp())
            {
                return;
            }
            handler << event->get_name() << ',' << event->get_value();
            handler.GetCode().Replace("[", "\n[");
            comma = ",\n";
            ExpandLambda(handler.GetCode());
        }
        else if (event_code.find("::") != std::string::npos)
        {
            // REVIEW: [Randalphwa - 08-19-2025] This needs to be updated to match the code in
            // gen_events.cpp
            handler.Add(event->get_name()) << ", ";
            if (event->get_value()[0] != '&' && handler.is_cpp())
            {
                handler << '&';
            }
            handler << event->get_value();
        }
        else
        {
            if (code.is_cpp())
            {
                handler << "&" << class_name << "::" << event_code << ", this";
            }
            else if (code.is_python())
            {
                handler.Add("self.") << event_code;
            }
            else if (code.is_ruby())
            {
                handler << event_code;
            }
        }
    }

    void GenerateEventBinding(Code& code, std::string_view event_name,
                              const std::string& handler_code, const std::string& comma)
    {
        if (code.is_python())
        {
            code.Add("self.");
        }

        if (code.is_ruby() && (event_name == "wxEVT_BUTTON" || event_name == "wxEVT_UPDATE_UI"))
        {
            code.Str(event_name == "wxEVT_BUTTON" ? "evt_button(" : "evt_update_ui(");
        }
        else
        {
            code.Add("Bind(").Add(event_name) << comma << handler_code << comma;
        }
    }

    // Returns true if the Bind code is complete, false if more needs to be added
    [[nodiscard]] bool AddButtonIdentifier(Code& code, NodeEvent* event)
    {
        const std::string_view& event_name = event->get_name();
        const bool is_script_lang =
            (code.get_language() == GenLang::python || code.get_language() == GenLang::ruby);

        if (is_script_lang)
        {
            if (CanUseCreateStdDialogButtonSizer(event->getNode()))
            {
                if (code.is_python())
                {
                    code.Str("self");
                    if (const auto id_btn = GetButtonIdConstant(event_name); !id_btn.empty())
                    {
                        code.Comma().Str("id=").Add(id_btn);
                    }
                    return true;
                }
                if (code.is_ruby())
                {
                    code.Str("self");
                    if (const auto id_btn = GetButtonIdConstant(event_name); !id_btn.empty())
                    {
                        code.Str(", ").Add(id_btn);
                    }
                    return true;
                }
            }
            else
            {
                code.NodeName(event->getNode()).Add(GetButtonIdSuffix(event_name));
            }
        }
        else
        {
            const std::string_view id_constant = GetButtonIdConstant(event_name);
            if (!id_constant.empty())
            {
                code.Add(id_constant);
                return true;
            }
        }
        return false;
    }

    void FinalizeEventCode(Code& code, [[maybe_unused]] const std::string& event_code,
                           const Code& handler_code)
    {
        if (code.is_ruby())
        {
            code.Str(".get_id").Comma().Str(":") << handler_code;
        }
        else if (code.is_python())
        {
            code.Comma() << handler_code;
        }
    }
}  // namespace

void StdDialogButtonSizerGenerator::GenEvent(Code& code, NodeEvent* event,
                                             const std::string& class_name)
{
    Code handler(event->getNode(), code.get_language());
    const std::string event_code = GetEventCodeForLanguage(code.get_language(), event->get_value());

    // This is what we normally use if an ID is needed. However, a lambda needs to put the ID on
    // it's own line, so we use a string for this to allow the lambda processing code to replace it.
    std::string comma(", ");
    GenerateHandlerCode(handler, code, event_code, event, class_name, comma);

    const std::string_view event_name =
        (event->get_EventInfo()->get_event_class() == "wxCommandEvent" ? "wxEVT_BUTTON" :
                                                                         "wxEVT_UPDATE_UI");
    GenerateEventBinding(code, event_name, handler.GetCode(), comma);
    if (!AddButtonIdentifier(code, event))
    {
        FinalizeEventCode(code, event_code, handler);
    }
    code.EndFunction();
}

bool StdDialogButtonSizerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                                std::set<std::string>& set_hdr,
                                                GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/button.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/sizer.h>", set_src, set_hdr);
    if (node->as_bool(prop_ContextHelp))
    {
        set_src.insert("#include <wx/cshelp.h>");
    }

    return true;
}
