/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxGridBagSizer generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <wx/gbsizer.h>

#include "gen_gridbag_sizer.h"

#include "gen_common.h"                       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"                    // Common XRC generating functions
#include "mockup_parent.h"                    // Top-level MockUp Parent window
#include "node.h"                             // Node class
#include "wxue_namespace/wxue.h"              // wxue helpers for numeric and whitespace parsing
#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

#include "pugixml.hpp"  // xml read/write/create/process

wxObject* GridBagSizerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* sizer = new wxGridBagSizer(node->as_int(prop_vgap), node->as_int(prop_hgap));
    if (auto* dialog = wxDynamicCast(parent, wxDialog); dialog)
    {
        if (!dialog->GetSizer())
        {
            dialog->SetSizer(sizer);
        }
    }

    sizer->SetMinSize(node->as_wxSize(prop_minimum_size));
    sizer->SetFlexibleDirection(node->as_int(prop_flexible_direction));
    sizer->SetNonFlexibleGrowMode((wxFlexSizerGrowMode) node->as_int(prop_non_flexible_grow_mode));

    if (node->HasValue(prop_empty_cell_size))
    {
        sizer->SetEmptyCellSize(node->as_wxSize(prop_empty_cell_size));
    }

    return sizer;
}

void GridBagSizerGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                          bool is_preview)
{
    if (node->as_bool(prop_hide_children))
    {
        if (auto* sizer = wxStaticCast(wxobject, wxSizer); sizer)
        {
            sizer->ShowItems(getMockup()->IsShowingHidden());
        }
    }

    // For storing objects whose position needs to be determined
    std::vector<std::pair<wxObject*, wxGBSizerItem*>> newNodes;
    wxGBPosition lastPosition(0, 0);

    wxGridBagSizer* sizer = wxStaticCast(wxobject, wxGridBagSizer);
    if (!sizer)
    {
        FAIL_MSG("This should be a wxGridBagSizer!");
        return;
    }

    const size_t count = node->get_ChildCount();
    for (size_t i = 0; i < count; ++i)
    {
        Node* child_node = node->get_Child(i);

        const wxObject* child = nullptr;
        if (!is_preview)
        {
            child = getMockup()->get_Child(wxobject, i);
        }
        else
        {
            child = child_node->get_MockupObject();
        }

        if (!child)
        {
            continue;  // spacer's don't have objects
        }

        // Get the location of the item
        const wxGBSpan span(child_node->as_int(prop_rowspan), child_node->as_int(prop_colspan));

        const int column = child_node->as_int(prop_column);
        if (column < 0)
        {
            // Needs to be auto positioned after the other children are added

            if (auto* item =
                    GetGBSizerItem(child_node, lastPosition, span, const_cast<wxObject*>(child));
                item)
            {
                newNodes.push_back(
                    std::pair<wxObject*, wxGBSizerItem*>(const_cast<wxObject*>(child), item));
            }
            continue;
        }

        const wxGBPosition position(child_node->as_int(prop_row), column);

        if (sizer->CheckForIntersection(position, span))
        {
            // REVIEW: [KeyWorks - 10-22-2020] Not creating it in the Mockup isn't very helpful to
            // the user since they won't be able to see why the item hasn't been created.
            continue;
        }

        lastPosition = position;

        if (auto* item = GetGBSizerItem(child_node, position, span, const_cast<wxObject*>(child));
            item)
        {
            sizer->Add(item);
        }
    }

    for (auto& [obj, item]: newNodes)
    {
        wxGBPosition position = item->GetPos();
        const wxGBSpan span = item->GetSpan();
        int column = position.GetCol();
        while (sizer->CheckForIntersection(position, span))
        {
            ++column;
            position.SetCol(column);
        }
        item->SetPos(position);
        sizer->Add(item);
    }

    auto lambda = [&](GenEnum::PropName prop_name)
    {
        if (const auto& growable = node->as_string(prop_name); !growable.empty())
        {
            const wxue::ViewVector values(growable, ',');
            for (const auto& iter: values)
            {
                int proportion = 0;
                if (auto pos = iter.find(':'); wxue::is_found(pos))
                {
                    proportion = wxue::atoi(wxue::find_nonspace(iter.subview(pos + 1)));
                }

                // REVIEW: [Randalphwa - 03-14-2025] Forcing the column/row count to be at least one
                // more than the growable index is a bit of a hack to prevent an assertion warning.
                // What we should be doing is warning the user about setting a growable index that
                // is greater than the number of rows/columns.
                if (prop_name == prop_growablecols)
                {
                    const int new_column = iter.atoi();
                    if (new_column >= sizer->GetCols())
                    {
                        sizer->SetCols(new_column + 1);
                    }
                    sizer->AddGrowableCol(new_column, proportion);
                }
                else
                {
                    const int new_row = iter.atoi();
                    if (new_row >= sizer->GetRows())
                    {
                        sizer->SetRows(new_row + 1);
                    }
                    sizer->AddGrowableRow(new_row, proportion);
                }
            }
        }
    };
    lambda(prop_growablecols);
    lambda(prop_growablerows);
}

bool GridBagSizerGenerator::ConstructionCode(Code& code)
{
    if (code.is_ffi())
    {
        // Every wrapper declares `wxGridBagSizer(vgap, hgap)`; passing nothing is not an overload,
        // so the two integers are always emitted.
        GenFfiSizerCtorHead(code);
        code.as_string(prop_vgap).Comma().as_string(prop_hgap);
        GenFfiSizerCtorTail(code);

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            GenFfiSizerSetMinSize(code, min_size);
        }

        const wxSize empty_cell_size = code.node()->as_wxSize(prop_empty_cell_size);
        if (code.HasValue(prop_empty_cell_size) && empty_cell_size != wxDefaultSize)
        {
            GenFfiSizerSetEmptyCellSize(code, empty_cell_size);
        }

        const wxue::string& direction = code.node()->as_string(prop_flexible_direction);
        if (!direction.empty() && !direction.is_sameas("wxBOTH"))
        {
            code.Eol();
            GenFfiSizerFlagSetter(code, true, direction);

            const wxue::string& non_flex_growth =
                code.node()->as_string(prop_non_flexible_grow_mode);
            if (!non_flex_growth.empty() && !non_flex_growth.is_sameas("wxFLEX_GROWMODE_SPECIFIED"))
            {
                code.Eol();
                GenFfiSizerFlagSetter(code, false, non_flex_growth);
            }
        }
        return true;
    }

    code.AddAuto().NodeName().CreateClass();

    if (code.node()->as_int(prop_vgap) != 0 || code.node()->as_int(prop_hgap) != 0)
    {
        code.as_string(prop_vgap).Comma().as_string(prop_hgap);
    }
    code.EndFunction();

    const Node* node = code.node();
    if (code.HasValue(prop_empty_cell_size))
    {
        code.NodeName().Function("SetEmptyCellSize(").WxSize(prop_empty_cell_size).EndFunction();
    }

    const wxue::string& direction = node->as_string(prop_flexible_direction);
    if (direction.empty() || direction.is_sameas("wxBOTH"))
    {
        return true;
    }

    code.NodeName().Function("SetFlexibleDirection(").Add(direction).EndFunction();

    const wxue::string& non_flex_growth = node->as_string(prop_non_flexible_grow_mode);
    if (non_flex_growth.empty() || non_flex_growth.is_sameas("wxFLEX_GROWMODE_SPECIFIED"))
    {
        return true;
    }
    code.NodeName().Function("SetNonFlexibleGrowMode").Add(non_flex_growth).EndFunction();

    return true;
}

bool GridBagSizerGenerator::AfterChildrenCode(Code& code)
{
    Node* node = code.node();

    if (code.is_ffi())
    {
        // The growable row/column members are receiver-first in Fortran/Julia and snake_case in
        // Rust, so they cannot go through the generic NodeName().Function() spelling below.
        auto emit_growable = [&](GenEnum::PropName prop_name)
        {
            const wxue::string& growable = node->as_string(prop_name);
            if (growable.empty())
            {
                return;
            }
            const wxue::ViewVector values(growable, ',');
            for (const auto& iter: values)
            {
                const int val = iter.atoi();
                int proportion = 0;
                if (auto pos = iter.find(':'); wxue::is_found(pos))
                {
                    proportion = wxue::atoi(wxue::find_nonspace(iter.subview(pos + 1)));
                }
                code.Eol();
                GenFfiSizerGrowable(code, prop_name == prop_growablerows, val, proportion);
            }
        };
        emit_growable(prop_growablecols);
        emit_growable(prop_growablerows);

        if (code.IsTrue(prop_hide_children))
        {
            code.Eol();
            GenFfiSizerShowItems(code, false);
        }

        // The growable setters and ShowItems have already been emitted above; the form-level attach
        // is the last statement, exactly as the C++ emitter orders it.
        GenFfiSizerAttachToParent(code);
        return true;
    }

    // If growable settings are used, there can be a lot of lines of code generated. To make
    // it a bit clearer in C++, we put it in braces.
    bool is_within_braces = false;

    auto lambda = [&](GenEnum::PropName prop_name)
    {
        if (const auto& growable = node->as_string(prop_name); !growable.empty())
        {
            const wxue::ViewVector values(growable, ',');
            for (const auto& iter: values)
            {
                const int val = iter.atoi();
                if (!is_within_braces)
                {
                    code.OpenBrace();
                    is_within_braces = true;
                }
                int proportion = 0;
                if (auto pos = iter.find(':'); wxue::is_found(pos))
                {
                    proportion = wxue::atoi(wxue::find_nonspace(iter.subview(pos + 1)));
                }
                if (code.empty() || !wxue::is_whitespace(code.GetCode().back()))
                {
                    code.Eol();
                }

                // Note that iter may start with a space, so using itoa() ensures that we
                // don't add any extra space.
                if (prop_name == prop_growablerows)
                {
                    code.NodeName().Function("AddGrowableRow(").itoa(val);
                }
                else
                {
                    code.NodeName().Function("AddGrowableCol(").itoa(val);
                }
                if (proportion > 0)
                {
                    code.Comma().itoa(proportion);
                }
                code.EndFunction();
            }
        }
    };
    lambda(prop_growablecols);
    lambda(prop_growablerows);

    if (is_within_braces)
    {
        code.CloseBrace();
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

bool GridBagSizerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/gbsizer.h>", set_src, set_hdr);
    return true;
}

wxGBSizerItem* GridBagSizerGenerator::GetGBSizerItem(Node* sizeritem, const wxGBPosition& position,
                                                     const wxGBSpan& span, wxObject* child)
{
    const wxSizerFlags sizer_flags = sizeritem->getSizerFlags();

    if (sizeritem->is_Gen(gen_spacer))
    {
        return new wxGBSizerItem(sizeritem->as_int(prop_width), sizeritem->as_int(prop_height),
                                 position, span, sizer_flags.GetFlags(),
                                 sizer_flags.GetBorderInPixels());
    }

    // Add the child (window or sizer) to the sizer
    wxWindow* windowChild = wxDynamicCast(child, wxWindow);
    wxSizer* sizerChild = wxDynamicCast(child, wxSizer);

    if (windowChild)
    {
        return new wxGBSizerItem(windowChild, position, span, sizer_flags.GetFlags(),
                                 sizer_flags.GetBorderInPixels());
    }
    if (sizerChild)
    {
        return new wxGBSizerItem(sizerChild, position, span, sizer_flags.GetFlags(),
                                 sizer_flags.GetBorderInPixels());
    }

    FAIL_MSG("The GBSizerItem component's child is not a wxWindow or a wxSizer or a Spacer - "
             "this should not be "
             "possible!");
    return nullptr;
}

// ../../wxSnapShot/src/xrc/xh_sizer.cpp
// ../../../wxWidgets/src/xrc/xh_sizer.cpp
// See Handle_wxGridBagSizer()

int GridBagSizerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t /* xrc_flags */)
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

    item.append_attribute("class").set_value("wxGridBagSizer");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));

    ADD_ITEM_PROP(prop_vgap, "vgap")
    ADD_ITEM_PROP(prop_hgap, "hgap")
    ADD_ITEM_PROP(prop_growablerows, "growablerows")
    ADD_ITEM_PROP(prop_growablecols, "growablecols")
    ADD_ITEM_PROP(prop_flexible_direction, "flexibledirection")
    ADD_ITEM_PROP(prop_non_flexible_grow_mode, "nonflexiblegrowmode")
    ADD_ITEM_BOOL(prop_hide_children, "hideitems");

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

    if (node->HasValue(prop_empty_cell_size))
    {
        item.append_child("empty_cellsize").text().set(node->as_string(prop_empty_cell_size));
    }

    return result;
}

void GridBagSizerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSizerXmlHandler");
}
