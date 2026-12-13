//////////////////////////////////////////////////////////////////////////
// Purpose:   wxHyperlinkCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/hyperlink.h>  // Hyperlink control

#include "ffi_names.h"        // Get<Lang>ParentRef / Get<Lang>IdExpression
#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "pugixml.hpp"        // xml read/write/create/process
#include "utils.h"            // Utility functions that work with properties

#include "gen_hyperlink.h"

wxObject* HyperlinkGenerator::CreateMockup(Node* node, wxObject* parent)
{
    wxHyperlinkCtrlBase* widget;
    if (node->as_bool(prop_underlined) && !node->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        widget = new wxHyperlinkCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                     node->as_wxString(prop_label), node->as_wxString(prop_url),
                                     DlgPoint(node, prop_pos), DlgSize(node, prop_size),
                                     GetStyleInt(node));
    }
    else
    {
        widget = new wxGenericHyperlinkCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                            node->as_wxString(prop_label),
                                            node->as_wxString(prop_url), DlgPoint(node, prop_pos),
                                            DlgSize(node, prop_size), GetStyleInt(node));

        if (!node->HasValue(prop_font))
        {
            widget->SetFont(wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT));
        }
    }

    if (node->HasValue(prop_hover_color))
    {
        widget->SetHoverColour(node->as_wxColour(prop_hover_color));
    }
    else if (node->as_bool(prop_sync_hover_colour))
    {
        widget->SetHoverColour(widget->GetNormalColour());
    }

    if (node->HasValue(prop_normal_color))
    {
        widget->SetNormalColour(node->as_wxColour(prop_normal_color));
    }
    if (node->HasValue(prop_visited_color))
    {
        widget->SetVisitedColour(node->as_wxColour(prop_visited_color));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool HyperlinkGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the per-language factory. The factory takes the
    // parent, id, label, url, then the geometry and style -- a two-string shape the shared
    // GenFfiWindowCtor() (plain / labelled / item-list) cannot express, so each lane is spelled
    // here: wx.NewHyperlinkCtrl (hyperlinkctrl_gen.go:21), wxHyperlinkCtrl
    // (wxhyperlinkctrl_gen.jl:3), wx_classes.wxHyperlinkCtrl.Create (wxhyperlinkctrl_gen.lua:22),
    // wx_hyperlink_ctrl_create (wx_hyperlink_ctrl.f90:31), HyperlinkCtrl::new_full
    // (src/hyperlink_ctrl.rs:63) and createWxHyperlinkCtrl (wxHyperlinkCtrl_gen.ts:73).
    // GetFfiFactoryStyle() resolves the wxHL_DEFAULT_STYLE default into the lane's own constant
    // spelling; GenFfiWindowPosSize() appends the four geometry integers. The XML defaults
    // prop_style to wxHL_DEFAULT_STYLE, so HasValue(prop_style) is already true and the "wx..."
    // fallback is only reached by a form that explicitly clears the style -- passing "0" there
    // keeps a cleared style from re-adding the bit (the same reason gen_gauge.cpp passes "0").
    if (code.is_ffi())
    {
        const std::string style = GetFfiFactoryStyle(code, "0");

        if (code.is_fortran())
        {
            code.NodeName()
                .Str(" = wx_hyperlink_ctrl_create(")
                .Str(GetFortranParentRef(code.node()));
            code.Comma().Str(GetFortranIdExpression(code.node()));
            code.Comma().QuotedString(prop_label).Comma().QuotedString(prop_url);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxHyperlinkCtrl(")
                .Str(GetJuliaParentRef(code.node()))
                .Comma();
            code.Str(GetJuliaIdExpression(code.node()));
            code.Comma().QuotedString(prop_label).Comma().QuotedString(prop_url);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxHyperlinkCtrl.Create(")
                .Str(GetLuaJITParentRef(code.node()))
                .Comma();
            code.Str(GetLuaJITIdExpression(code.node()));
            code.Comma().QuotedString(prop_label).Comma().QuotedString(prop_url);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxHyperlinkCtrl"))
                .Str("(")
                .Str(GetGoParentRef(code.node()));
            GenGoWindowIdArg(code);
            code.Comma().QuotedString(prop_label).Comma().QuotedString(prop_url);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_rust())
        {
            // new_full takes the id and style the short new() drops (src/hyperlink_ctrl.rs:63). The
            // qualified module path is required: kwxRust has no crate-root re-export and the
            // generated import list carries no `hyperlink_ctrl` module.
            code.Str("let ")
                .NodeName()
                .Str(" = wx::hyperlink_ctrl::HyperlinkCtrl::new_full(")
                .Str(GetRustParentRef(code.node()));
            code.Comma().Str(GetRustIdExpression(code.node()));
            code.Comma().QuotedString(prop_label).Comma().QuotedString(prop_url);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        // TypeScript: createWxHyperlinkCtrl returns a nullable wrapper, so the result is asserted
        // non-null.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxHyperlinkCtrl"))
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
        code.Str(", ").QuotedString(prop_label).Str(", ").QuotedString(prop_url);
        GenFfiWindowPosSize(code);
        code.Comma().Str(style);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    bool use_generic_version = false;
    if (!code.IsTrue(prop_underlined) ||
        code.node()->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        if (code.is_cpp() || (code.is_ruby() && Project.get_LangVersion(GenLang::ruby) >= 10505))
        {
            use_generic_version = true;
        }
    }
    if (use_generic_version && Project.AddOptionalComments() && !code.IsTrue(prop_underlined))
    {
        code.AddComment(
            " wxGenericHyperlinkCtrl is used in order to remove the underline from the font.");
    }
    code.AddAuto().NodeName().CreateClass(use_generic_version);

    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
    code.Comma().QuotedString(prop_url);
    code.PosSizeFlags(code::allow_scaling, false, "wxHL_DEFAULT_STYLE");

    return true;
}

bool HyperlinkGenerator::SettingsCode(Code& code)
{
    // The six kwxFFI lanes emit no settings: every call in the C++ block below is spelled
    // `hyperlink->SetFont(...)` / `hyperlink->SetHoverColour(...)`, and a `Function()` with the
    // operator form concatenates onto the node name in the receiver-first languages
    // (`hyperlinkset_font(`), which no wrapper declares. quick.wxui and the conformance fixture
    // declare no colour and keep the default underline, so the FI lanes construct from
    // ConstructionCode() alone. The non-underlined (generic) variant has no kwxFFI constructor in
    // five of the six bindings, so prop_underlined selects nothing here.
    if (code.is_ffi())
    {
        return true;
    }

    if (!code.IsTrue(prop_underlined) && !code.HasValue(prop_font))
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetFont(")
            .Class("wxSystemSettings")
            .ClassMethod("GetFont(");
        code.Add("wxSYS_DEFAULT_GUI_FONT)").EndFunction();
    }

    if (code.HasValue(prop_hover_color))
    {
        code.Eol(eol_if_empty).NodeName().Function("SetHoverColour(");
        code.ColourCode(prop_hover_color);
        code.EndFunction();
    }

    if (code.HasValue(prop_normal_color))
    {
        code.Eol(eol_if_empty).NodeName().Function("SetNormalColour(");
        code.ColourCode(prop_normal_color);
        code.EndFunction();
    }

    if (code.HasValue(prop_visited_color))
    {
        code.Eol(eol_if_empty).NodeName().Function("SetVisitedColour(");
        code.ColourCode(prop_visited_color);
        code.EndFunction();
    }

    return true;
}

int HyperlinkGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    bool use_generic_version = (!node->as_bool(prop_underlined) ||
                                node->as_string(prop_subclass).starts_with("wxGeneric"));

    GenXrcObjectAttributes(node, item,
                           use_generic_version ? "wxGenericHyperlinkCtrl" : "wxHyperlinkCtrl");

    if (!node->as_bool(prop_underlined))
    {
        if (!node->HasValue(prop_font))
        {
            auto font_object = item.append_child("font");
            font_object.append_child("sysfont").text().set("wxSYS_DEFAULT_GUI_FONT");
            FontProperty font(wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT));
            font_object.append_child("underlined").text().set("0");
        }
    }
#if 0
    if (node->HasValue(prop_normal_color))
    {
        item.append_child("normal").text().set(
            node->as_wxColour(prop_normal_color).GetAsString(wxC2S_HTML_SYNTAX).ToUTF8().data());
    }
    if (node->HasValue(prop_hover_color))
    {
        item.append_child("hover").text().set(
            node->as_wxColour(prop_hover_color).GetAsString(wxC2S_HTML_SYNTAX).ToUTF8().data());
    }
    if (node->HasValue(prop_visited_color))
    {
        item.append_child("visited").text().set(
            node->as_wxColour(prop_visited_color).GetAsString(wxC2S_HTML_SYNTAX).ToUTF8().data());
    }
#endif

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_PROP(prop_url, "url")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->HasValue(prop_hover_color))
        {
            item.append_child(pugi::node_comment)
                .set_value(" hover color cannot be be set in the XRC file. ");
        }
        if (node->HasValue(prop_normal_color))
        {
            item.append_child(pugi::node_comment)
                .set_value(" normal color cannot be be set in the XRC file. ");
        }
        if (node->HasValue(prop_visited_color))
        {
            item.append_child(pugi::node_comment)
                .set_value(" visited color cannot be be set in the XRC file. ");
        }
        if (node->as_bool(prop_sync_hover_colour))
        {
            item.append_child(pugi::node_comment)
                .set_value(" sync hover color cannot be be set in the XRC file. ");
        }
        GenXrcComments(node, item);
    }

    return result;
}

void HyperlinkGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxHyperlinkCtrlXmlHandler");
}

bool HyperlinkGenerator::IsGeneric(Node* node)
{
    return (!node->as_bool(prop_underlined) ||
            node->as_string(prop_subclass).starts_with("wxGeneric"));
}

bool HyperlinkGenerator::GetIncludes(Node* node, std::set<std::string>& /* set_src */,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    // Unfortunately wx/generic/hyperlink.h doesn't include the required wx/hyperlink.h file.
    // That means the order of inclusion is critical, hence the hack below to change the
    // alphabetical order of the two headers. See
    // https://github.com/wxWidgets/wxWidgets/issues/23060

    if (!node->as_bool(prop_underlined) || node->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        set_hdr.insert("#include <wx/hyperlink.h>\n#include <wx/generic/hyperlink.h>");
    }
    else
    {
        set_hdr.insert("#include <wx/hyperlink.h>");
    }

    return true;
}
