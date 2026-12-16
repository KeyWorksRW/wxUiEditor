/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRadioButton generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/infobar.h>           // declaration of wxInfoBarBase defining common API of wxInfoBar
#include <wx/propgrid/manager.h>  // wxPropertyGridManager
#include <wx/radiobut.h>          // wxRadioButton declaration

#include "code.h"                        // Code -- Helper class for generating code
#include "ffi_names.h"                   // GetFortranParentRef, GetJuliaParentRef, ...
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "mainframe.h"                   // MainFrame -- Main window frame
#include "node.h"                        // Node class
#include "project_handler.h"             // ProjectHandler class
#include "utils.h"                       // Utility functions that work with properties
#include "version.h"                     // Version numbers and other constants
#include "wxue_namespace/wxue_string.h"  // wxue::string, wxue::string_view

#include "gen_radio_btn.h"

wxObject* RadioButtonGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxRadioButton(wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_label),
                          DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    if (node->as_bool(prop_checked))
    {
        widget->SetValue(true);
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool RadioButtonGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (prop->isProp(prop_label))
    {
        wxStaticCast(widget, wxRadioButton)->SetLabel(node->as_wxString(prop_label));
        return true;
    }

    if (prop->isProp(prop_checked))
    {
        wxStaticCast(widget, wxRadioButton)->SetValue(prop->as_bool());
        return true;
    }

    return false;
}

bool RadioButtonGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // radioBtn = wx_radio_button_create(page, wxID_ANY(), "My RadioBtn", -1, -1, -1, -1, 0)
        // (wx_radio_button.f90:18).
        code.NodeName().Str(" = wx_radio_button_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node())).Comma();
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
        // radioBtn = wxRadioButton(page, KwxFFI.ID_ANY(), "My RadioBtn", -1, -1, -1, -1, 0)
        // (wxradiobutton_gen.jl:3).
        code.AddAuto()
            .NodeName()
            .Str(" = wxRadioButton(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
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
        // local radioBtn = wx_classes.wxRadioButton.Create(page, wx.ID_ANY, "My RadioBtn", -1, -1,
        //     -1, -1, 0) (wxradiobutton_gen.lua:22). `wx.RadioButton(...)` is nil: the constructor
        // is the per-class `Create` on the module table.
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxRadioButton.Create(")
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
        // radioBtn := wx.NewRadioButton(page.Ptr(), wx.ID_ANY, "My RadioBtn", -1, -1, -1, -1, 0)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxRadioButton"))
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
        // let radio_btn = wx::radio_button::RadioButton::new_full(&page, constants::ID_ANY(),
        //     "My RadioBtn", wx::support::Rect::default(), 0);
        // The full builder is used because the short `new` hard-codes style 0, which would drop a
        // declared wxRB_GROUP / wxRB_SINGLE. Both types are crate-qualified: gen_rust.cpp imports
        // `CheckBox` but not `RadioButton`, and there is no crate-root re-export, so the module
        // path is the only spelling that resolves without adding an import.
        std::string id_name("ID_ANY");
        if (code.HasValue(prop_id) && code.node()->as_string(prop_id) != "wxID_ANY")
        {
            id_name = std::string(code.node()->as_string(prop_id));
            if (id_name.starts_with("wx"))
            {
                id_name.erase(0, 2);
            }
        }
        std::string style_expression;
        if (code.HasValue(prop_style))
        {
            style_expression =
                GetRustFlagExpression(code.node(), code.node()->as_string(prop_style));
        }
        if (code.HasValue(prop_window_style))
        {
            const std::string window_style =
                GetRustFlagExpression(code.node(), code.node()->as_string(prop_window_style));
            if (window_style != "0")
            {
                if (style_expression.empty() || style_expression == "0")
                {
                    style_expression = window_style;
                }
                else
                {
                    style_expression += " | " + window_style;
                }
            }
        }
        if (style_expression.empty())
        {
            style_expression = "0";
        }

        code.Str("let ").NodeName();
        code.Str(" = wx::radio_button::").Str(GetRustFactoryName("wxRadioButton"));
        code.Str("::new_full(").Str(GetRustParentRef(code.node())).Comma();
        code.Str(code.FfiConstant(id_name)).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma()
            .Str("wx::support::Rect::default()")
            .Comma()
            .Str(style_expression)
            .Str(")")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // const radioBtn = createWxRadioButton(page.ptr, ID_ANY, createWxString("My RadioBtn").ptr,
        //     -1, -1, -1, -1, 0)!; (wxRadioButton_gen.ts:25).
        code.Str("const ").NodeName().Str(" = ").Str(GetTypeScriptFactoryName("wxRadioButton"));
        code.Str("(").Str(GetTypeScriptParentRef(code.node())).Str(", ");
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

bool RadioButtonGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_checked))
    {
        if (code.is_fortran())
        {
            // wx_radio_button_set_value(self, value) takes a logical (wx_radio_button.f90:41) and
            // is a subroutine, so the statement needs `call`.
            code.Str("call wx_radio_button_set_value(").NodeName().Str(", ").True().EndFunction();
        }
        else if (code.is_julia())
        {
            // set_value!(obj, bool) -- receiver first, the void call carries `!`
            // (wxradiobutton_gen.jl:22).
            code.Str("set_value!(").NodeName().Str(", true").EndFunction();
        }
        else
        {
            // Go, TypeScript and Rust take a bool; LuaJIT's SetValue forwards through
            // _H.from_bool() and also accepts a bool (wxradiobutton_gen.lua:34).
            code.NodeName().Function("SetValue(").True().EndFunction();
        }
    }
    return true;
}

int RadioButtonGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxRadioButton");

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_checked, "value")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void RadioButtonGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxRadioButtonXmlHandler");
}

bool RadioButtonGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/radiobut.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    if (node->HasValue(prop_persist_name) &&
        Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
    {
        set_src.insert("#if wxCHECK_VERSION(3, 3, 1)\n#include <wx/persist/radiobut.h>\n#endif");
    }

    return true;
}

auto RadioButtonGenerator::isLanguagePropSupported(Node* node, GenLang language,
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

bool RadioButtonGenerator::AllowPropertyChange(wxPropertyGridEvent* event, NodeProperty* prop,
                                               Node* node)
{
    if (prop->isProp(prop_style))
    {
        if (m_info_warning)
        {
            wxGetFrame().DismissInfoBar();
            m_info_warning = false;
        }

        auto* property = wxStaticCast(event->GetProperty(), wxFlagsProperty);
        auto variant = event->GetPropertyValue();
        wxue::string newValue = property->ValueToString(variant).utf8_string();

        if (newValue.contains("wxRB_GROUP"))
        {
            auto* parent = node->get_Parent();
            auto pos = parent->get_ChildPosition(node);
            if (pos > 0 && parent->get_Child(pos - 1)->is_Gen(gen_wxRadioButton) &&
                parent->get_Child(pos - 1)->as_string(prop_style).contains("wxRB_GROUP"))
            {
                wxGetFrame().ShowInfoBarMsg(
                    "The previous radio button is also set as the start of a group!",
                    wxICON_INFORMATION);
                m_info_warning = true;
            }
            else if (pos + 1 < parent->get_ChildCount() &&
                     parent->get_Child(pos + 1)->is_Gen(gen_wxRadioButton) &&
                     parent->get_Child(pos + 1)->as_string(prop_style).contains("wxRB_GROUP"))
            {
                wxGetFrame().ShowInfoBarMsg(
                    "The next radio button is also set as the start of a group!",
                    wxICON_INFORMATION);
                m_info_warning = true;
            }
        }

        // Note that we allow this property change since we don't know which radio button the user
        // will want to change (none if they plan on adding more radio buttons in between the two
        // groups)
        return true;
    }

    if (prop->isProp(prop_persist_name))
    {
        if (m_info_warning)
        {
            wxGetFrame().DismissInfoBar();
            m_info_warning = false;
        }

        // wxPersistentRadioButton asserts unless the button has wxRB_GROUP and does not have
        // wxRB_SINGLE, so warn the user rather than generating code that will trip the assert.
        const wxue::string style = node->as_string(prop_style);
        if (!style.contains("wxRB_GROUP") || style.contains("wxRB_SINGLE"))
        {
            wxGetFrame().ShowInfoBarMsg(
                "Persistence requires the first radio button in a group (wxRB_GROUP style); "
                "wxRB_SINGLE is not supported.",
                wxICON_WARNING);
            m_info_warning = true;
        }

        return true;
    }

    return BaseGenerator::AllowPropertyChange(event, prop, node);
}

void RadioButtonGenerator::ChangeEnableState(wxPropertyGridManager* prop_grid,
                                             NodeProperty* changed_prop)
{
    if (changed_prop->isProp(prop_style))
    {
        if (auto* pg_parent = prop_grid->GetProperty("style"); pg_parent)
        {
            for (unsigned int idx = 0; idx < pg_parent->GetChildCount(); ++idx)
            {
                if (auto* pg_setting = pg_parent->Item(idx); pg_setting)
                {
                    auto label = pg_setting->GetLabel();
                    if (label == "wxRB_GROUP")
                    {
                        pg_setting->Enable(!changed_prop->as_string().contains("wxRB_SINGLE"));
                    }
                    else if (label == "wxRB_SINGLE")
                    {
                        pg_setting->Enable(!changed_prop->as_string().contains("wxRB_GROUP"));
                    }
                }
            }
        }
    }
    else
    {
        BaseGenerator::ChangeEnableState(prop_grid, changed_prop);
    }
}
