/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxButton generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/button.h>  // wxButtonBase class

#include "gen_button.h"

#include "ffi_names.h"      // GetGoParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "utils.h"          // Utility functions that work with properties
#include "write_code.h"     // Write code to Scintilla or file

wxObject* ButtonGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxButton(wxStaticCast(parent, wxWindow), node->as_id(prop_id), wxEmptyString,
                     DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    if (node->HasValue(prop_label))
    {
        if (node->as_bool(prop_markup))
        {
            widget->SetLabelMarkup(node->as_wxString(prop_label));
        }
        else
        {
            widget->SetLabel(node->as_wxString(prop_label));
        }
    }

    if (node->as_bool(prop_default))
    {
        widget->SetDefault();
        if (auto* dlg = wxDynamicCast(parent, wxDialog); dlg && node->as_id(prop_id) != wxID_ANY)
        {
            dlg->SetAffirmativeId(node->as_id(prop_id));
        }
    }
    else
    {
        if (auto* dlg = wxDynamicCast(parent, wxDialog); dlg && node->as_id(prop_id) != wxID_ANY)
        {
            switch (node->as_id(prop_id))
            {
                case wxID_OK:
                case wxID_YES:
                case wxID_SAVE:
                    dlg->SetAffirmativeId(node->as_id(prop_id));
                    break;

                case wxID_CANCEL:
                case wxID_CLOSE:
                case wxID_NO:
                    dlg->SetEscapeId(node->as_id(prop_id));
                    break;

                default:
                    break;
            }
        }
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

        if (node->HasValue(prop_position))
        {
            widget->SetBitmapPosition(static_cast<wxDirection>(node->as_int(prop_position)));
        }

        if (node->HasValue(prop_margins))
        {
            widget->SetBitmapMargins(node->as_wxSize(prop_margins));
        }
    }

    if (!node->is_PropValue(prop_variant, "normal"))
    {
        if (node->is_PropValue(prop_variant, "small"))
        {
            widget->SetWindowVariant(wxWINDOW_VARIANT_SMALL);
        }
        else if (node->is_PropValue(prop_variant, "mini"))
        {
            widget->SetWindowVariant(wxWINDOW_VARIANT_MINI);
        }
        else
        {
            widget->SetWindowVariant(wxWINDOW_VARIANT_LARGE);
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool ButtonGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    // In case the widget hasn't been fully specified yet
    if (!widget || !node || !prop)
    {
        return false;
    }

    // We do not support changing the "markup" property because while the control displays correctly
    // when markup is set, it does not revert when markup is cleared (at least on Windows where
    // markup controls whether a generic or native version of the button is displayed).

    if (prop->isProp(prop_label) && prop->HasValue())
    {
        auto* ctrl = wxStaticCast(widget, wxButton);
        if (node->as_bool(prop_markup))
        {
            ctrl->SetLabelMarkup(node->as_wxString(prop_label));
        }
        else
        {
            ctrl->SetLabel(node->as_wxString(prop_label));
        }

        return true;
    }
    if (prop->isProp(prop_markup))
    {
        // Turning markup on switches to generic rending of the button. However, you have to
        // recreate it to switch it off and go back to native rendering.

        if (node->as_bool(prop_markup))
        {
            wxStaticCast(widget, wxButton)->SetLabelMarkup(node->as_wxString(prop_label));
            return true;
        }
    }
    else if (prop->isProp(prop_default))
    {
        // You can change a button to be the default, but you cannot change it back without
        // recreating it.
        if (prop->as_bool())
        {
            wxStaticCast(widget, wxButton)->SetDefault();
            return true;
        }
    }

    return false;
}

bool ButtonGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // apply_button = wx_button_create(form_window, wxID_ANY(), "Apply", -1, -1, -1, -1, 0)
        // (wx_button.f90:21).
        code.NodeName().Str(" = wx_button_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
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
        // apply_button = wxButton(frame, KwxFFI.ID_ANY(), "Apply", -1, -1, -1, -1, 0)
        // The kwxJulia factory takes the parent wrapper, the id, the label and the four
        // position/size integers, then the style (wxbutton_gen.jl:3).
        code.AddAuto().NodeName().Str(" = wxButton(").Str(GetJuliaParentRef(code.node())).Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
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
        // local applyButton = wx_classes.wxButton.Create(frame, wx.ID_ANY, "Apply", -1, -1, -1,
        //     -1, 0) -- the kwxLuaJIT factory takes the parent wrapper, the id, the label and the
        // four position/size integers, then the style (wxbutton_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxButton.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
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
        // applyButton := wx.NewButton(state.frame.Ptr(), wx.ID_ANY, "Apply", -1, -1, -1, -1, 0)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxButton"))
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
        // let apply_button = Button::new(&frame, "Apply");
        // Button::new(parent: &impl WxWindow, text: impl AsRef<str>) (src/button.rs:56) drops the
        // id, size and style, so new_full() is used whenever the node sets any of them
        // (src/button.rs:63).
        Node* node = code.node();
        const wxSize size = node->as_wxSize(prop_size);
        const bool has_real_id = code.HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY";
        const std::string style = GetFfiFactoryStyle(code, "0");
        const bool needs_full = size != wxDefaultSize || has_real_id || style != "0";

        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxButton"));
        code.Str(needs_full ? "::new_full(" : "::new(");
        code.Str(GetRustParentRef(node));
        if (needs_full)
        {
            code.Comma().Str(GetRustIdExpression(node));
        }
        code.Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        if (needs_full)
        {
            code.Comma().Str(GetRustRectFromNode(node));
            code.Comma().Str(style);
        }
        code.Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // const applyButton = createWxButton(frame.ptr, ID_ANY, createWxString("Apply").ptr,
        //     -1, -1, -1, -1, 0)!
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxButton"))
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
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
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
    code.ValidParentName().Comma().as_string(prop_id).Comma();

    // If prop_markup is set, then the label will be set in SettingsCode() -- with the exception of
    // wxPerl which doesn't support SetLabelMarkup
    if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
    {
        code.QuotedString(prop_label);
    }
    else
    {
        code.Add("wxEmptyString");
    }

    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool ButtonGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_markup) && code.HasValue(prop_label))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetLabelMarkup(")
            .QuotedString(prop_label)
            .EndFunction();
    }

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
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetBitmapMargins(")
                .itoa(size.GetWidth())
                .Comma()
                .itoa(size.GetHeight())
                .EndFunction();
        }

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

int ButtonGenerator::GetRequiredVersion(Node* node)
{
    // Code generation was invalid in minRequiredVer when there no label was set
    if (!node->HasValue(prop_label) && !node->as_bool(prop_markup))
    {
        return std::max(minRequiredVer + 1, BaseGenerator::GetRequiredVersion(node));
    }

    return BaseGenerator::GetRequiredVersion(node);
}

int ButtonGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxButton");

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_markup, "markup")
    ADD_ITEM_BOOL(prop_default, "default")

    GenXrcBitmap(node, item, xrc_flags);
    GenXrcStylePosSize(node, item);

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->as_bool(prop_markup))
        {
            ADD_ITEM_COMMENT(" markup cannot be be set in the XRC file. ")
        }
        if (node->as_bool(prop_auth_needed))
        {
            ADD_ITEM_COMMENT(" authentication cannot be be set in the XRC file. ")
        }
        GenXrcComments(node, item);
    }

    return result;
}

void ButtonGenerator::RequiredHandlers(Node* node, std::set<std::string>& handlers)
{
    bool old_button = (node->HasValue(prop_disabled_bmp) || node->HasValue(prop_pressed_bmp) ||
                       node->HasValue(prop_focus_bmp) || node->HasValue(prop_current));

    handlers.emplace(old_button ? "wxBitmapButtonXmlHandler" : "wxButtonXmlHandler");
}

bool ButtonGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                  std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/button.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}
