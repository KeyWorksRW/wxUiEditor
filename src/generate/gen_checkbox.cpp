/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxCheckBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/checkbox.h>  // wxCheckBox class interface

#include "code.h"                        // Code -- Helper class for generating code
#include "ffi_names.h"                   // GetGoParentRef
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "node.h"                        // Node class
#include "project_handler.h"             // ProjectHandler class
#include "utils.h"                       // Utility functions that work with properties
#include "version.h"                     // Version numbers and other constants
#include "wxue_namespace/wxue_string.h"  // wxue::string, wxue::string_view

#include "gen_checkbox.h"

wxObject* CheckBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    long style_value = 0;
    if (node->as_string(prop_style).contains("wxALIGN_RIGHT"))
    {
        style_value |= wxALIGN_RIGHT;
    }

    auto* widget = new wxCheckBox(wxStaticCast(parent, wxWindow), wxID_ANY,
                                  node->as_wxString(prop_label), DlgPoint(node, prop_pos),
                                  DlgSize(node, prop_size), style_value | GetStyleInt(node));

    if (node->as_bool(prop_checked))
    {
        widget->SetValue(true);
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool CheckBoxGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (prop->isProp(prop_label))
    {
        wxStaticCast(widget, wxCheckBox)->SetLabel(node->as_wxString(prop_label));
        return true;
    }
    if (prop->isProp(prop_checked))
    {
        wxStaticCast(widget, wxCheckBox)->SetValue(prop->as_bool());
        return true;
    }

    return false;
}

bool CheckBoxGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // enable_check = wx_check_box_create(form_window, wxID_ANY(), "Enable", -1, -1, -1, -1,
        //     wxALIGN_RIGHT()) -- (wx_check_box.f90:28).
        code.NodeName().Str(" = wx_check_box_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // enable_check = wxCheckBox(frame, KwxFFI.ID_ANY(), "Enable", -1, -1, -1, -1,
        //     KwxFFI.ALIGN_RIGHT())
        code.AddAuto().NodeName().Str(" = wxCheckBox(").Str(GetJuliaParentRef(code.node())).Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local enableCheck = wx_classes.wxCheckBox.Create(frame, wx.ID_ANY, "Enable", -1, -1, -1,
        //     -1, wx.ALIGN_RIGHT) (wxcheckbox_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxCheckBox.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // enableCheck := wx.NewCheckBox(state.frame.Ptr(), wx.ID_ANY, "Enable", -1, -1, -1, -1,
        //     wx.ALIGN_RIGHT)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxCheckBox"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        code.Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let enable_check = CheckBox::new(&frame, "Enable");
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxCheckBox")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const enableCheck = createWxCheckBox(frame.ptr, ID_ANY, createWxString("Enable").ptr,
        //     -1, -1, -1, -1, ALIGN_RIGHT)!
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxCheckBox"))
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
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Str(").ptr");
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool CheckBoxGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_checked))
    {
        if (code.is_julia())
        {
            // set_value!(enable_check, true) -- receiver first, void call carries `!`
            // (wxcheckbox_gen.jl:56).
            code.Str("set_value!(").NodeName().Str(", true").EndFunction();
        }
        else if (code.is_fortran())
        {
            // kwxFortran's wrapper takes an integer, not a logical:
            // `call wx_check_box_set_value(enable_check, 1)` (wx_check_box.f90:89).
            code.Str("call wx_check_box_set_value(").NodeName().Str(", 1").EndFunction();
        }
        else if (code.is_go())
        {
            // kwxGO's CheckBox.SetValue takes an int, not a bool (checkbox_gen.go:65).
            code.NodeName().Function("SetValue(").itoa(1).EndFunction();
        }
        else if (code.is_luajit())
        {
            // kwxLuaJIT: CheckBox:SetValue(value) takes an int (wxcheckbox_gen.lua:52);
            // `_H.from_bool` would also accept true, but the wrapper's C signature is `int`.
            code.NodeName().Function("SetValue(").itoa(1).EndFunction();
        }
        else
        {
            // kwxRust's CheckBox.set_value and every other wrapper's SetValue take a bool
            // (check_box.rs:94); Code::Function() reshapes the Rust member to snake_case.
            code.NodeName().Function("SetValue(").True().EndFunction();
        }
    }
    return true;
}

bool CheckBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/checkbox.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    if (node->HasValue(prop_persist_name) &&
        Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
    {
        set_src.insert("#if wxCHECK_VERSION(3, 3, 1)\n#include <wx/persist/checkbox.h>\n#endif");
    }
    return true;
}

auto CheckBoxGenerator::isLanguagePropSupported(Node* node, GenLang language,
                                                GenEnum::PropName prop)
    -> std::optional<wxue::string>
{
    if (prop == prop_persist_name && language == GenLang::cplusplus &&
        Project.get_LangVersion(GenLang::cplusplus) < CPP_WIDGETS_VERSION_3_3_0)
    {
        return "persist_name requires wxWidgets 3.3.1 or later; no persistence code is generated "
               "for the project's wxWidgets version.";
    }

    return BaseGenerator::isLanguagePropSupported(node, language, prop);
}

int CheckBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCheckBox");

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_checked, "checked")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void CheckBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCheckBoxXmlHandler");
}

//////////////////////////////////////////  Check3StateGenerator
/////////////////////////////////////////////

wxObject* Check3StateGenerator::CreateMockup(Node* node, wxObject* parent)
{
    long style_value = wxCHK_3STATE | GetStyleInt(node);

    auto* widget =
        new wxCheckBox(wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_label),
                       DlgPoint(node, prop_pos), DlgSize(node, prop_size), style_value);

    const auto& state = node->as_string(prop_initial_state);
    if (state == "wxCHK_UNCHECKED")
    {
        widget->Set3StateValue(wxCHK_UNCHECKED);
    }
    else if (state == "wxCHK_CHECKED")
    {
        widget->Set3StateValue(wxCHK_CHECKED);
    }
    else
    {
        widget->Set3StateValue(wxCHK_UNDETERMINED);
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool Check3StateGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (prop->isProp(prop_label))
    {
        wxStaticCast(widget, wxCheckBox)->SetLabel(node->as_wxString(prop_label));
        return true;
    }
    if (prop->isProp(prop_initial_state))
    {
        const auto& state = prop->as_string();
        if (state == "wxCHK_UNCHECKED")
        {
            wxStaticCast(widget, wxCheckBox)->Set3StateValue(wxCHK_UNCHECKED);
        }
        else if (state == "wxCHK_CHECKED")
        {
            wxStaticCast(widget, wxCheckBox)->Set3StateValue(wxCHK_CHECKED);
        }
        else
        {
            wxStaticCast(widget, wxCheckBox)->Set3StateValue(wxCHK_UNDETERMINED);
        }
        return true;
    }

    return false;
}

bool Check3StateGenerator::ConstructionCode(Code& code)
{
    code.AddAuto().NodeName().CreateClass(false, "wxCheckBox");
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
    code.PosSizeForceStyle("wxCHK_3STATE");

    return true;
}

bool Check3StateGenerator::SettingsCode(Code& code)
{
    const auto& state = code.node()->as_string(prop_initial_state);
    if (state == "wxCHK_CHECKED")
    {
        if (code.is_ruby())
        {
            // It's so rare for a number to be in a function name, that it's not worth
            // special-casing Code::Function() to deal with this exception to the
            // ConvertToSnakeCase() function.
            code.NodeName().Str(".set3state_value(").Add("wxCHK_CHECKED").EndFunction();
        }
        else
        {
            code.NodeName().Function("Set3StateValue(").Add("wxCHK_CHECKED").EndFunction();
        }
    }
    else if (state == "wxCHK_UNDETERMINED")
    {
        if (code.is_ruby())
        {
            code.NodeName().Str(".set3state_value(").Add("wxCHK_UNDETERMINED").EndFunction();
        }
        else
        {
            code.NodeName().Function("Set3StateValue(").Add("wxCHK_UNDETERMINED").EndFunction();
        }
    }

    return true;
}

bool Check3StateGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/checkbox.h>", set_src, set_hdr);
    if (node->HasValue(prop_persist_name) &&
        Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
    {
        set_src.insert("#if wxCHECK_VERSION(3, 3, 1)\n#include <wx/persist/checkbox.h>\n#endif");
    }
    // 3-state checkboxes don't support validators
    return true;
}

int Check3StateGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCheckBox");

    ADD_ITEM_PROP(prop_label, "label")

    if (node->as_string(prop_initial_state) == "wxCHK_CHECKED")
    {
        item.append_child("checked").text().set("1");
    }
    else if (node->as_string(prop_initial_state) == "wxCHK_UNDETERMINED")
    {
        item.append_child("checked").text().set("2");
    }

    wxue::string styles(node->as_string(prop_style));
    if (styles.size())
    {
        styles << '|';
    }
    styles << "wxCHK_3STATE";
    GenXrcPreStylePosSize(node, item, styles);

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void Check3StateGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCheckBoxXmlHandler");
}

auto Check3StateGenerator::isLanguagePropSupported(Node* node, GenLang language,
                                                   GenEnum::PropName prop)
    -> std::optional<wxue::string>
{
    if (prop == prop_persist_name && language == GenLang::cplusplus &&
        Project.get_LangVersion(GenLang::cplusplus) < CPP_WIDGETS_VERSION_3_3_0)
    {
        return "persist_name requires wxWidgets 3.3.1 or later; no persistence code is generated "
               "for the project's wxWidgets version.";
    }

    return BaseGenerator::isLanguagePropSupported(node, language, prop);
}
