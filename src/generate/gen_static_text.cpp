/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxStaticText generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/stattext.h>  // wxStaticText base header

// Blank line added because wx/stattext.h must be included first
#include <wx/generic/stattextg.h>  // wxGenericStaticText header

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // GetGoParentRef
#include "gen_common.h"     // Common component functions
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_static_text.h"

wxObject* StaticTextGenerator::CreateMockup(Node* node, wxObject* parent)
{
    wxStaticTextBase* widget;
    if (node->as_string(prop_subclass).starts_with("wxGeneric") ||
        (node->as_bool(prop_markup) && node->as_int(prop_wrap) <= 0))
    {
        widget = new wxGenericStaticText(wxStaticCast(parent, wxWindow), wxID_ANY, wxEmptyString,
                                         DlgPoint(node, prop_pos), DlgSize(node, prop_size),
                                         GetStyleInt(node));
    }
    else
    {
        widget =
            new wxStaticText(wxStaticCast(parent, wxWindow), wxID_ANY, wxEmptyString,
                             DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));
    }

    if (node->as_bool(prop_markup) && node->as_int(prop_wrap) <= 0)
    {
        widget->SetLabelMarkup(node->as_wxString(prop_label));
    }
    else
    {
        widget->SetLabel(node->as_wxString(prop_label));
    }

    if (node->as_int(prop_wrap) > 0)
    {
        widget->Wrap(node->as_int(prop_wrap));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool StaticTextGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    ASSERT(widget)
    // Getting a nullptr for widget should never happen, but sometimes does, and things blow up if
    // we try to use it
    if (widget &&
        (prop->isProp(prop_wrap) || prop->isProp(prop_label) || prop->isProp(prop_markup)))
    {
        // If the text was wrapped previously, then it already has \n characters inserted in it, so
        // we need to restore it to it's original state before wrapping again.

        auto* ctrl = wxStaticCast(widget, wxStaticTextBase);
        if (node->as_bool(prop_markup))
        {
            ctrl->SetLabelMarkup(node->as_wxString(prop_label));
        }
        else
        {
            ctrl->SetLabel(node->as_wxString(prop_label));
        }

        if (node->as_int(prop_wrap) > 0)
        {
            ctrl->Wrap(node->as_int(prop_wrap));
        }

        return true;
    }

    return false;
}

bool StaticTextGenerator::ConstructionCode(Code& code)
{
    // Neither wxPython or wxRuby3 support wxGenericStaticText
    if (code.is_cpp())
    {
        code.AddAuto().NodeName();
        const bool use_generic_version =
            (code.node()->as_string(prop_subclass).starts_with("wxGeneric") ||
             (code.node()->as_bool(prop_markup) && code.node()->as_int(prop_wrap) <= 0));
        code.CreateClass(use_generic_version);
    }
    else if (code.is_fortran())
    {
        // info_text = wx_static_text_create(form_window, wxID_ANY(), "Delta controls", -1, -1,
        //     -1, -1, 0) -- the kwxFortran factory takes the parent wrapper, the id, the label and
        // the four position/size integers, then the style (wx_static_text.f90:18).
        code.NodeName().Str(" = wx_static_text_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma();
        if (code.node()->as_bool(prop_markup))
        {
            code.Str("\"\"");
        }
        else if (code.HasValue(prop_label))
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
    else if (code.is_julia())
    {
        // info_text = wxStaticText(frame, KwxFFI.ID_ANY(), "Delta controls", -1, -1, -1, -1, 0)
        // The kwxJulia factory takes the parent wrapper, the id, the label and the four
        // position/size integers, then the style (wxstatictext_gen.jl:3).
        code.AddAuto()
            .NodeName()
            .Str(" = wxStaticText(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma();
        if (code.node()->as_bool(prop_markup))
        {
            code.Str("\"\"");
        }
        else if (code.HasValue(prop_label))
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
    else if (code.is_luajit())
    {
        // local infoText = wx_classes.wxStaticText.Create(frame, wx.ID_ANY, "Delta controls", -1,
        //     -1, -1, -1, 0) -- the kwxLuaJIT factory takes the parent wrapper, the id, the label
        // and the four position/size integers, then the style (wxstatictext_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxStaticText.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma();
        if (code.node()->as_bool(prop_markup))
        {
            code.Str("\"\"");
        }
        else if (code.HasValue(prop_label))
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
    else if (code.is_go())
    {
        // infoText := wx.NewStaticText(state.frame.Ptr(), wx.ID_ANY, "Delta controls",
        //     -1, -1, -1, -1, 0)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxStaticText"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        code.Comma();
        if (code.node()->as_bool(prop_markup))
        {
            code.Str("\"\"");
        }
        else
        {
            code.QuotedString(prop_label);
        }
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }
    else if (code.is_rust())
    {
        // let info_text = StaticText::new(&frame, "Delta controls");
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxStaticText")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Comma();
        if (code.node()->as_bool(prop_markup))
        {
            code.Str("\"\"");
        }
        else
        {
            code.QuotedString(prop_label);
        }
        code.EndFunction();
        return true;
    }
    else if (code.is_typescript())
    {
        // const infoText = createWxStaticText(frame.ptr, ID_ANY, createWxString("Delta
        // controls").ptr,
        //     -1, -1, -1, -1, 0)!
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxStaticText"))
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
        if (code.node()->as_bool(prop_markup))
        {
            code.Str("\"\"");
        }
        else
        {
            code.QuotedString(prop_label);
        }
        code.Str(").ptr");
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }
    else
    {
        code.AddAuto().NodeName();
        code.CreateClass();
    }
    code.ValidParentName().Comma().as_string(prop_id).Comma();
    if (code.node()->as_bool(prop_markup))
    {
        code.EmptyString();
    }
    else
    {
        const auto& label = code.node()->as_string(prop_label);
        if (label.size())
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.EmptyString();
        }
    }

    code.PosSizeFlags();

    return true;
}

bool StaticTextGenerator::SettingsCode(Code& code)
{
    if (code.node()->as_bool(prop_markup) && code.node()->as_int(prop_wrap) <= 0)
    {
        if (code.is_julia())
        {
            // set_label_markup(info_text, "<label>") -- kwxJulia has no operator form: the member
            // is a free function taking the receiver as the first argument, so the generic
            // NodeName().Function("SetLabelMarkup(") path would concatenate the two names and pass
            // no receiver (wxcontrol_gen.jl:84). It returns Bool, hence no `!` suffix.
            code.Str("set_label_markup(").NodeName().Comma().QuotedString(prop_label).EndFunction();
        }
        else
        {
            code.NodeName().Function("SetLabelMarkup(");
            code.QuotedString(prop_label);
            code.EndFunction();
        }
    }

    // Note that wrap MUST be called after the text is set, otherwise it will be ignored.
    if (code.node()->as_int(prop_wrap) > 0)
    {
        if (code.is_julia())
        {
            // wrap!(info_text, <width>) -- receiver first; the void member keeps the trailing `!`
            // (wxstatictext_gen.jl:17, declared on wxStaticTextBaseBase).
            code.Eol(eol_if_empty)
                .Str("wrap!(")
                .NodeName()
                .Comma()
                .as_string(prop_wrap)
                .EndFunction();
        }
        else if (code.is_fortran())
        {
            // call wx_static_text_wrap(info_text, <width>) -- a subroutine taking the receiver
            // first (wx_static_text.f90:35). The generic NodeName().Function("Wrap(") path would
            // emit the non-existent `info_text_wrap(...)` and omit the required `call `.
            code.Eol(eol_if_empty)
                .Str("call wx_static_text_wrap(")
                .NodeName()
                .Comma()
                .as_string(prop_wrap)
                .EndFunction();
        }
        else
        {
            code.Eol(eol_if_empty).NodeName().Function("Wrap(").as_string(prop_wrap).EndFunction();
        }
    }

    return true;
}

int StaticTextGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxStaticText");

#if 0
    // REVIEW: [KeyWorks - 05-28-2022] Once markup and generic version is supported in XRC, this can be enabled
    // with a version check.

    if (node->as_bool(prop_markup) && node->as_int(prop_wrap) <= 0)
    {
        item.append_child("use_generic platform=\"msw\"").text().set("1");
    }
    ADD_ITEM_BOOL(prop_markup, "markup")
#endif

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_PROP(prop_wrap, "wrap")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->as_bool(prop_markup))
        {
            item.append_child(pugi::node_comment)
                .set_value(" markup cannot be be set in the XRC file. ");
        }

        GenXrcComments(node, item);
    }

    return result;
}

void StaticTextGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxStaticTextXmlHandler");
}

bool StaticTextGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/stattext.h>", set_src, set_hdr);
    if (node->as_string(prop_subclass).starts_with("wxGeneric") ||
        (node->as_bool(prop_markup) && node->as_int(prop_wrap) <= 0))
    {
        InsertGeneratorInclude(node, "#include <wx/generic/stattextg.h>", set_src, set_hdr);
    }
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }

    return true;
}

bool StaticTextGenerator::IsGeneric(Node* node)
{
    return (node->as_bool(prop_markup) && node->as_int(prop_wrap) <= 0);
}
