/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxListView generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/listctrl.h>  // wxListCtrl class

#include "gen_common.h"                         // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"                      // Common XRC generating functions
#include "node.h"                               // Node class
#include "utils.h"                              // Utility functions that work with properties
#include "write_code.h"                         // WriteCode -- Write code to Scintilla or file
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

#include "gen_listview.h"

wxObject* ListViewGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxListView(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                       DlgSize(node, prop_size), GetStyleInt(node));

    if (node->as_string(prop_mode) == "wxLC_REPORT" && node->HasValue(prop_column_labels))
    {
        auto headers = node->as_ArrayString(prop_column_labels);
        for (auto& label: headers)
        {
            widget->AppendColumn(label.wx());
        }

        if (node->HasValue(prop_contents))
        {
            wxListItem info;
            info.Clear();

            auto strings = node->as_ArrayString(prop_contents);
            long row_id = -1;
            for (auto& row: strings)
            {
                info.SetId(++row_id);
                auto index = widget->InsertItem(info);
                wxue::StringVector columns(row, ';', wxue::TRIM::both);
                for (size_t column = 0; column < columns.size() && column < headers.size();
                     ++column)
                {
                    widget->SetItem(index, (to_int) column, columns[column].wx());
                }
            }
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool ListViewGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI list-view factory takes the full positional list (parent, id, x, y, w, h,
    // style); the mode (`wxLC_REPORT`) is a style bit and is always emitted so the generated line
    // states which view is created (GetFfiStyleExpression appends it).
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxListView", FfiCtorKind::plain_window);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName().Comma().Add(prop_id);

    // Note that the default style is not specified, so that it will always be generated. That makes
    // the generated code easier to understand since you know exactly which type of list view is
    // being created instead of having to know what the default is.
    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool ListViewGenerator::SettingsCode(Code& code)
{
    // The report-mode initializer builds a wxListItem object and calls InsertItem/SetItem with it.
    // No kwxFFI binding wraps wxListItem's setters, so this whole block is C++/Python/Ruby only --
    // the same reason the column-label loop is skipped for the FFI languages.
    if (code.is_ffi())
    {
        return true;
    }

    if (code.is_PropValue(prop_mode, "wxLC_REPORT") && code.HasValue(prop_column_labels))
    {
        if (code.HasValue(prop_contents))
        {
            code.OpenBrace();
        }

        auto headers = code.node()->as_ArrayString(prop_column_labels);
        for (auto& iter: headers)
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("AppendColumn(")
                .QuotedString(iter)
                .EndFunction();
        }

        if (code.HasValue(prop_contents))
        {
            code.Eol(eol_if_needed);
            if (code.is_cpp())
            {
                code.Str("auto ");
            }
            code.Str("info").Assign().Add("wxListItem").AddIfRuby(".new").Str("(").EndFunction();
            code.Eol().Str("info");
            if (code.is_ruby())
            {
                code.Str(".clear");
            }
            else
            {
                code.Str(".Clear(").EndFunction();
            }
            auto strings = code.node()->as_ArrayString(prop_contents);
            int row_id = -1;
            for (auto& row: strings)
            {
                ++row_id;
                code.Eol().Str("info");
                if (code.is_ruby())
                {
                    code.Str(".set_id(");
                }
                else
                {
                    code.Add(".SetId(");
                }
                code.itoa(row_id).EndFunction();
                if (row_id == 0)
                {
                    code.Eol().Str(code.is_cpp() ? "auto " : "").Str("idx").Assign();
                }
                else
                {
                    code.Eol().Str("idx = ");
                }
                code.NodeName().Function("InsertItem(info").EndFunction();
                wxue::StringVector columns(row, ';', wxue::TRIM::both);
                for (size_t column = 0; column < columns.size() && column < headers.size();
                     ++column)
                {
                    code.Eol().NodeName().Function("SetItem(idx").Comma().itoa(column);
                    code.Comma().QuotedString(columns[column]).EndFunction();
                }
            }
            code.CloseBrace();
        }
    }

    return true;
}

bool ListViewGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/listctrl.h>", set_src, set_hdr);
    return true;
}

int ListViewGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    // XRC doesn't support wxListView
    GenXrcObjectAttributes(node, item, "wxListCtrl");

    GenXrcStylePosSize(node, item, prop_mode);
    GenXrcWindowSettings(node, item);

    auto headers = node->as_ArrayString(prop_column_labels);
    for (auto& iter: headers)
    {
        auto child = item.append_child("object");
        child.append_attribute("class").set_value("listcol");
        auto text = child.append_child("text");
        text.text().set(iter);
    }

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void ListViewGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxListCtrlXmlHandler");
}
