/////////////////////////////////////////////////////////////////////////////
// Purpose:   Scroll window component classes
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2024 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/scrolwin.h>  // wxScrolledWindow, wxScrolledControl and wxScrollHelper

#include "ffi_names.h"                   // GetTypeScriptParentRef
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "node.h"                        // Node class
#include "utils.h"                       // Utility functions that work with properties
#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "window_widgets.h"

//////////////////////////////////  ScrolledCanvasGenerator /////////////////////////////////////

wxObject* ScrolledCanvasGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxScrolled<wxWindow>(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                                 DlgSize(node, prop_size), GetStyleInt(node));
    widget->SetScrollRate(node->as_int(prop_scroll_rate_x), node->as_int(prop_scroll_rate_y));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool ScrolledCanvasGenerator::ConstructionCode(Code& code)
{
    if (code.is_cpp())
    {
        code.AddAuto().NodeName().Str(" = new wxScrolledCanvas(");
        code.ValidParentName().Comma().as_string(prop_id);
        code.PosSizeFlags();
    }
    else if (code.is_typescript())
    {
        // No createWxScrolledCanvas factory exists; wrapWxScrolledCanvas wraps a raw Pointer.
        // createWxScrolledWindow is the closest factory the binding declares
        // (wxScrolledWindow_gen.ts:150).
        code.Str("const ").NodeName().Str(" = wrapWxScrolledCanvas(createWxScrolledWindow(");
        code.Str(GetTypeScriptParentRef(code.node())).Str(", ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str("))!").Str(code.get_traits().stmt_end);
    }
    else
    {
        code.NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id);
        code.PosSizeFlags();
    }

    return true;
}

bool ScrolledCanvasGenerator::SettingsCode(Code& code)
{
    if (code.HasValue(prop_scroll_rate_x) || code.HasValue(prop_scroll_rate_y))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetScrollRate(");
        code.as_string(prop_scroll_rate_x).Comma().as_string(prop_scroll_rate_y).EndFunction();
    }

    return true;
}

bool ScrolledCanvasGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/scrolwin.h>", set_src, set_hdr);

    return true;
}

int ScrolledCanvasGenerator::GenXrcObject(Node* /* node */, pugi::xml_node& /* object */,
                                          size_t /* xrc_flags */)
{
    return xrc_not_supported;
}

std::optional<wxue::string> ScrolledCanvasGenerator::GetWarning(Node* node, GenLang language)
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
                msg << " XRC currently does not support wxScrolledCanvas ";
                return msg;
            }
        default:
            return {};
    }
}

//////////////////////////////////  ScrolledWindowGenerator /////////////////////////////////////

wxObject* ScrolledWindowGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxScrolledWindow(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                             DlgSize(node, prop_size), GetStyleInt(node));
    widget->SetScrollRate(node->as_int(prop_scroll_rate_x), node->as_int(prop_scroll_rate_y));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool ScrolledWindowGenerator::ConstructionCode(Code& code)
{
    if (code.is_cpp())
    {
        code.AddAuto().NodeName().Str(" = new wxScrolledWindow(");
        code.ValidParentName().Comma().as_string(prop_id);
        code.PosSizeFlags();
    }
    else if (code.is_typescript())
    {
        // const scroll_panel = createWxScrolledWindow(frame.ptr, ID_ANY, -1, -1, -1, -1, 0)!
        // (wxScrolledWindow_gen.ts:150).
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxScrolledWindow"))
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
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str(")!").Str(code.get_traits().stmt_end);
    }
    else
    {
        code.NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id);
        code.PosSizeFlags();
    }

    return true;
}

bool ScrolledWindowGenerator::SettingsCode(Code& code)
{
    if (code.HasValue(prop_scroll_rate_x) || code.HasValue(prop_scroll_rate_y))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetScrollRate(");
        code.as_string(prop_scroll_rate_x).Comma().as_string(prop_scroll_rate_y).EndFunction();
    }

    return true;
}

bool ScrolledWindowGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/scrolwin.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_wizrd.cpp
// ../../../wxWidgets/src/xrc/xh_wizrd.cpp

int ScrolledWindowGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxScrolledWindow");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (node->as_int(prop_scroll_rate_x) >= 0 || node->as_int(prop_scroll_rate_y) >= 0)
    {
        wxue::string scroll_rate;
        scroll_rate << node->as_int(prop_scroll_rate_x) << ',' << node->as_int(prop_scroll_rate_y);
        item.append_child("scrollrate").text().set(scroll_rate);
    }

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void ScrolledWindowGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxScrolledWindowXmlHandler");
}
