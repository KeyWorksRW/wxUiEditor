/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxGridSizer generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <wx/sizer.h>

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "mockup_parent.h"  // Top-level MockUp Parent window
#include "node.h"           // Node class

#include "pugixml.hpp"  // xml read/write/create/process

#include "gen_grid_sizer.h"

wxObject* GridSizerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* sizer = new wxGridSizer(node->as_int(prop_rows), node->as_int(prop_cols),
                                  node->as_int(prop_vgap), node->as_int(prop_hgap));

    if (auto* dialog = wxDynamicCast(parent, wxDialog); dialog)
    {
        if (!dialog->GetSizer())
        {
            dialog->SetSizer(sizer);
        }
    }

    sizer->SetMinSize(node->as_wxSize(prop_minimum_size));

    return sizer;
}

void GridSizerGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                       bool /* is_preview */)
{
    if (node->as_bool(prop_hide_children))
    {
        if (auto* sizer = wxStaticCast(wxobject, wxSizer); sizer)
        {
            sizer->ShowItems(getMockup()->IsShowingHidden());
        }
    }
}

bool GridSizerGenerator::ConstructionCode(Code& code)
{
    if (code.is_ffi())
    {
        // Every wrapper declares the four-argument factory -- NewGridSizer(rows, cols, vgap, hgap)
        // / wx_grid_sizer_create(rows, cols, vgap, hgap) / wxGridSizer(rows, cols, vgap, hgap) --
        // so rows is always passed. The C++ 3-argument overload (cols, vgap, hgap) has no wrapper
        // equivalent; a rows==0 node passes 0 and wxWidgets computes the row count.
        GenFfiSizerCtorHead(code);
        code.as_string(prop_rows)
            .Comma()
            .as_string(prop_cols)
            .Comma()
            .as_string(prop_vgap)
            .Comma()
            .as_string(prop_hgap);
        GenFfiSizerCtorTail(code);

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            GenFfiSizerSetMinSize(code, min_size);
        }
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    if (code.node()->as_int(prop_rows) != 0)
    {
        code.as_string(prop_rows).Comma();
    }
    code.as_string(prop_cols)
        .Comma()
        .as_string(prop_vgap)
        .Comma()
        .as_string(prop_hgap)
        .EndFunction();

    if (code.HasValue(prop_minimum_size))
    {
        code.Eol().NodeName().Function("SetMinSize(").WxSize(prop_minimum_size).EndFunction();
    }

    return true;
}

bool GridSizerGenerator::AfterChildrenCode(Code& code)
{
    if (code.is_ffi())
    {
        if (code.IsTrue(prop_hide_children))
        {
            GenFfiSizerShowItems(code, false);
        }
        GenFfiSizerAttachToParent(code);
        return true;
    }

    if (code.IsTrue(prop_hide_children))
    {
        code.NodeName().Function("ShowItems(").False().EndFunction();
    }

    const Node* parent = code.node()->get_Parent();
    if (!parent->is_Sizer() && !parent->is_Gen(gen_wxDialog) && !parent->is_Gen(gen_PanelForm) &&
        !parent->is_Gen(gen_wxPopupTransientWindow))
    {
        code.Eol(eol_if_needed);
        if (parent->is_Gen(gen_wxRibbonPanel))
        {
            code.ParentName().Function("SetSizerAndFit(").NodeName().EndFunction();
        }
        else
        {
            if (get_ParentName(code.node(), code.get_language()) != "this")
            {
                if (parent->is_Gen(gen_wxScrolledWindow) || parent->is_Gen(gen_wxScrolledCanvas))
                {
                    // A wxScrolled window must keep the size the layout gives it. The sizer
                    // sets the virtual size and FitInside() updates the scrollbars.
                    code.ValidParentName().Function("SetSizer(");
                    code.NodeName().EndFunction();
                    code.Eol().ValidParentName().Function("FitInside(").EndFunction();
                }
                else
                {
                    code.ValidParentName().Function("SetSizerAndFit(");
                    code.NodeName().EndFunction();
                }
            }
            else
            {
                if (parent->as_wxSize(prop_size) == wxDefaultSize &&
                    (!parent->is_Type(type_frame_form) ||
                     !parent->HasProp(prop_set_sizer_and_fit) ||
                     parent->as_bool(prop_set_sizer_and_fit)))
                {
                    code.FormFunction("SetSizerAndFit(");
                }
                else  // Size specified, or set_sizer_and_fit is false
                {
                    code.FormFunction("SetSizer(");
                }
                code.NodeName().EndFunction();
            }
        }
    }

    return true;
}

bool GridSizerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/sizer.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_sizer.cpp
// ../../../wxWidgets/src/xrc/xh_sizer.cpp
// See Handle_wxGridSizer()

int GridSizerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t /* xrc_flags */)
{
    pugi::xml_node item;
    int result = BaseGenerator::xrc_sizer_item_created;

    if (node->get_Parent()->is_Sizer())
    {
        GenXrcSizerItem(node, object);
        item = object.append_child("object");
    }
    else
    {
        item = object;
        result = BaseGenerator::xrc_updated;
    }

    item.append_attribute("class").set_value("wxGridSizer");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));

    ADD_ITEM_PROP(prop_rows, "rows")
    ADD_ITEM_PROP(prop_cols, "cols")
    ADD_ITEM_PROP(prop_vgap, "vgap")
    ADD_ITEM_PROP(prop_hgap, "hgap")

    if (node->HasValue(prop_minimum_size))
    {
        item.append_child("minsize").text().set(node->as_string(prop_minimum_size));
    }
    else if (node->get_Parent()->is_Form() && node->get_Parent()->HasValue(prop_minimum_size))
    {
        // In wxWidgets 3.2.x, minsize can only be used for sizers, and wxSplitterWindow. That's
        // a problem for forms which often can specify their own minimum size. The workaround is to
        // set the minimum size of the parent sizer that we create for most forms.

        item.append_child("minsize").text().set(node->get_Parent()->as_string(prop_minimum_size));
    }
    return result;
}

void GridSizerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSizerXmlHandler");
}
