/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxFlexGridSizer generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <wx/sizer.h>

#include "gen_flexgrid_sizer.h"

#include "gen_common.h"                       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"                    // Common XRC generating functions
#include "mockup_parent.h"                    // Top-level MockUp Parent window
#include "node.h"                             // Node class
#include "wxue_namespace/wxue.h"              // wxue helpers for numeric and whitespace parsing
#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

#include "pugixml.hpp"  // xml read/write/create/process

wxObject* FlexGridSizerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* sizer = new wxFlexGridSizer(node->as_int(prop_rows), node->as_int(prop_cols),
                                      node->as_int(prop_vgap), node->as_int(prop_hgap));
    if (auto* dialog = wxDynamicCast(parent, wxDialog); dialog)
    {
        if (!dialog->GetSizer())
        {
            dialog->SetSizer(sizer);
        }
    }

    auto lambda = [&](GenEnum::PropName prop_name)
    {
        if (const auto& growable = node->as_string(prop_name); !growable.empty())
        {
            const wxue::ViewVector values(growable, ',');
            const int rows = node->as_int(prop_rows);
            const int cols = node->as_int(prop_cols);
            const int row_or_col = (prop_name == prop_growablerows) ? rows : cols;
            for (const auto& iter: values)
            {
                const int value = iter.atoi();
                if (value <= row_or_col)
                {
                    int proportion = 0;
                    if (auto pos = iter.find(':'); wxue::is_found(pos))
                    {
                        proportion = wxue::atoi(wxue::find_nonspace(iter.subview(pos + 1)));
                    }
                    if (prop_name == prop_growablerows)
                    {
                        sizer->AddGrowableRow(value, proportion);
                    }
                    else
                    {
                        sizer->AddGrowableCol(value, proportion);
                    }
                }
            }
        }
    };
    lambda(prop_growablecols);
    lambda(prop_growablerows);

    sizer->SetMinSize(node->as_wxSize(prop_minimum_size));
    sizer->SetFlexibleDirection(node->as_int(prop_flexible_direction));
    sizer->SetNonFlexibleGrowMode((wxFlexSizerGrowMode) node->as_int(prop_non_flexible_grow_mode));

    return sizer;
}

bool FlexGridSizerGenerator::ConstructionCode(Code& code)
{
    Node* node = code.node();

    if (code.is_ffi())
    {
        // Every wrapper declares the four-argument factory (rows, cols, vgap, hgap), so rows is
        // always passed even when wxWidgets is expected to deduce it -- the C++ 3-argument
        // columns-only overload has no wrapper equivalent.
        GenFfiSizerCtorHead(code);
        code.as_string(prop_rows)
            .Comma()
            .as_string(prop_cols)
            .Comma()
            .as_string(prop_vgap)
            .Comma()
            .as_string(prop_hgap);
        GenFfiSizerCtorTail(code);

        // The growable row/col calls are receiver-first module functions in Fortran and Julia and
        // snake_case members in Rust, so the generic NodeName().Function() spelling cannot express
        // them. The C++ emitter wraps a long run of them in braces for readability; that construct
        // has no meaning in the other languages, so no brace is opened here.
        auto emit_growable = [&](GenEnum::PropName prop_name)
        {
            const wxue::string& growable = node->as_string(prop_name);
            if (growable.empty())
            {
                return;
            }
            const wxue::ViewVector values(growable, ',');
            const int rows = node->as_int(prop_rows);
            const int cols = node->as_int(prop_cols);
            const int row_or_col = (prop_name == prop_growablerows) ? rows : cols;
            for (const auto& iter: values)
            {
                const int val = iter.atoi();
                if (val > row_or_col)
                {
                    continue;
                }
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

        const wxue::string& direction = node->as_string(prop_flexible_direction);
        if (!direction.empty() && !direction.is_sameas("wxBOTH"))
        {
            code.Eol();
            GenFfiSizerFlagSetter(code, true, direction);

            const wxue::string& non_flex_growth = node->as_string(prop_non_flexible_grow_mode);
            if (!non_flex_growth.empty() && !non_flex_growth.is_sameas("wxFLEX_GROWMODE_SPECIFIED"))
            {
                code.Eol();
                GenFfiSizerFlagSetter(code, false, non_flex_growth);
            }
        }

        const wxSize min_size = node->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            GenFfiSizerSetMinSize(code, min_size);
        }
        return true;
    }

    code.AddAuto().NodeName().CreateClass();

    // If rows is empty, only columns are supplied and wxFlexGridSizer will deduece the number of
    // rows to use
    if (node->as_int(prop_rows) != 0)
    {
        code.as_string(prop_rows).Comma();
    }
    code.as_string(prop_cols)
        .Comma()
        .as_string(prop_vgap)
        .Comma()
        .as_string(prop_hgap)
        .EndFunction();

    // If growable settings are used, there can be a lot of lines of code generated. To make
    // it a bit clearer in C++, we put it in braces.
    bool is_within_braces = false;

    auto lambda = [&](GenEnum::PropName prop_name)
    {
        if (const auto& growable = node->as_string(prop_name); !growable.empty())
        {
            const wxue::ViewVector values(growable, ',');
            const int rows = node->as_int(prop_rows);
            const int cols = node->as_int(prop_cols);
            const int row_or_col = (prop_name == prop_growablerows) ? rows : cols;
            for (const auto& iter: values)
            {
                const int val = iter.atoi();
                if (val <= row_or_col)
                {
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
                    if (!wxue::is_whitespace(code.GetCode().back()))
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
        }
    };
    lambda(prop_growablecols);
    lambda(prop_growablerows);

    const wxue::string& direction = node->as_string(prop_flexible_direction);
    if (direction.empty() || direction.is_sameas("wxBOTH"))
    {
        if (is_within_braces)
        {
            code.CloseBrace();
        }
        return true;
    }

    code.Eol(eol_if_empty)
        .NodeName()
        .Function("SetFlexibleDirection(")
        .Add(direction)
        .EndFunction();

    const wxue::string& non_flex_growth = node->as_string(prop_non_flexible_grow_mode);
    if (non_flex_growth.empty() || non_flex_growth.is_sameas("wxFLEX_GROWMODE_SPECIFIED"))
    {
        if (is_within_braces)
        {
            code.CloseBrace();
        }
        return true;
    }
    code.NodeName().Function("SetNonFlexibleGrowMode").Add(non_flex_growth).EndFunction();
    if (is_within_braces)
    {
        code.CloseBrace();
    }

    return true;
}

void FlexGridSizerGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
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

bool FlexGridSizerGenerator::AfterChildrenCode(Code& code)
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

bool FlexGridSizerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                         std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/sizer.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_sizer.cpp
// ../../../wxWidgets/src/xrc/xh_sizer.cpp
// See Handle_wxFlexGridSizer()

int FlexGridSizerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t /* xrc_flags */)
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

    item.append_attribute("class").set_value("wxFlexGridSizer");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));

    ADD_ITEM_PROP(prop_rows, "rows")
    ADD_ITEM_PROP(prop_cols, "cols")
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
    return result;
}

void FlexGridSizerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSizerXmlHandler");
}
