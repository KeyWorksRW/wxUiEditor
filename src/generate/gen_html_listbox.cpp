/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxSimpleHtmlListBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/htmllbox.h>  // wxHtmlListBox is a listbox whose items are wxHtmlCells

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_html_listbox.h"

wxObject* HtmlListBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxSimpleHtmlListBox(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                                DlgSize(node, prop_size), 0, nullptr, GetStyleInt(node));

    if (node->HasValue(prop_contents))
    {
        auto array = node->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            widget->Append(iter.wx());
        }

        if (node->HasValue(prop_selection_string))
        {
            widget->SetStringSelection(node->as_wxString(prop_selection_string));
        }
        else
        {
            int sel = node->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) array.size())
            {
                widget->SetSelection(sel);
            }
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool HtmlListBoxGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI simple-html-listbox factory takes the full positional list (parent, id, x, y,
    // w, h, style); the items are added by Append() in SettingsCode().
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxSimpleHtmlListBox", FfiCtorKind::plain_window);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id);
    if (auto params_needed = code.WhatParamsNeeded("wxHLB_DEFAULT_STYLE");
        params_needed != nothing_needed)
    {
        code.Comma().Pos().Comma().WxSize();
        if (code.is_cpp())
        {
            code.Comma().CheckLineLength(sizeof("0, nullptr, ") +
                                         code.node()->as_string(prop_style).size());
            code += "0, nullptr";
        }
        else
        {
            code.Comma().CheckLineLength(sizeof("[], ") +
                                         code.node()->as_string(prop_style).size());
            code.Add("[]");
        }
        code.Comma().Style();
        if (params_needed & window_name_needed)
        {
            code.Comma().Add("wxDefaultValidator").Comma().QuotedString(prop_window_name);
        }
    }

    code.EndFunction();
    return true;
}

bool HtmlListBoxGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form) && !code.is_ffi())
        {
            code.Eol(eol_if_empty);
            code.NodeName().Function("SetFocus(").EndFunction();
        }
    }

    if (code.HasValue(prop_contents))
    {
        auto array = code.node()->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            if (code.is_ffi())
            {
                // wxSimpleHtmlListBox.Append returns integer(c_int) in kwxFortran
                // (wx_simple_html_list_box.f90:103), which Fortran cannot discard.
                code.Eol(eol_if_empty);
                GenFfiCall(
                    code,
                    { "wxSimpleHtmlListBox", "Append", "append", {}, FfiFortranResult::integer },
                    [&](Code& call)
                    {
                        call.QuotedString(iter);
                    });
            }
            else
            {
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("Append(")
                    .QuotedString(iter)
                    .EndFunction();
            }
        }

        if (code.HasValue(prop_selection_string))
        {
            // No binding exposes a string-selection member on this class: the wrapper declares
            // SetSelection(index) only (simplehtmllistbox_gen.go:58,
            // wxsimplehtmllistbox_gen.lua:50, wxSimpleHtmlListBox_gen.ts:50,
            // simple_html_list_box.rs:95, wx_simple_html_list_box.f90:97). Resolve the string to
            // its index with FindString and pass that, which is what the control does internally.
            if (code.is_ffi())
            {
                const std::string index_local = "selection_index";
                if (code.is_rust())
                {
                    code.Eol(eol_if_needed);
                    code.Str("let ").Str(index_local).Str(" = ").NodeName().Str(".find_string(");
                    code.QuotedString(prop_selection_string)
                        .Str(", true)")
                        .Str(code.get_traits().stmt_end);
                }
                else if (!code.is_fortran())
                {
                    code.Eol(eol_if_needed);
                    // Declaration keyword per language: Go derives with :=, LuaJIT needs `local`,
                    // TypeScript needs `const`, Julia assigns plainly.
                    if (code.is_go())
                    {
                        code.Str(index_local).Str(" := ").NodeName().Str(".FindString(");
                        code.QuotedString(prop_selection_string).Str(", true)");
                    }
                    else if (code.is_luajit())
                    {
                        code.Str("local ")
                            .Str(index_local)
                            .Str(" = ")
                            .NodeName()
                            .Str(":FindString(");
                        code.QuotedString(prop_selection_string).Str(", true)");
                    }
                    else if (code.is_julia())
                    {
                        // find_string(obj, str, caseSensitive) -- free function, receiver first.
                        code.Str(index_local)
                            .Str(" = find_string(")
                            .NodeName()
                            .Str(", ")
                            .QuotedString(prop_selection_string)
                            .Str(", true)");
                    }
                    else
                    {
                        code.Str("const ")
                            .Str(index_local)
                            .Str(" = ")
                            .NodeName()
                            .Str(".FindString(");
                        code.QuotedString(prop_selection_string).Str(", true)");
                    }
                    code.Str(code.get_traits().stmt_end);
                }

                if (code.is_rust())
                {
                    code.Eol(eol_if_needed);
                    code.NodeName().Str(".set_selection(").Str(index_local);
                    code.Str(")").Str(code.get_traits().stmt_end);
                }
                else if (code.is_go())
                {
                    code.Eol(eol_if_needed);
                    code.NodeName().Str(".SetSelection(").Str(index_local);
                    code.Str(")").Str(code.get_traits().stmt_end);
                }
                else if (code.is_fortran())
                {
                    // Fortran requires every local declared before the first statement, so the
                    // BLOCK construct scopes the index local. Both members are declared:
                    // find_string returns integer(c_int) (wx_simple_html_list_box.f90:147),
                    // set_selection is a subroutine (:97).
                    code.Eol(eol_if_needed);
                    code.Str("block")
                        .Eol()
                        .Tab()
                        .Str("integer(c_int) :: ")
                        .Str(index_local)
                        .Eol()
                        .Tab()
                        .Str(index_local)
                        .Str(" = wx_simple_html_list_box_find_string(")
                        .NodeName()
                        .Comma()
                        .QuotedString(prop_selection_string)
                        .Str(", .true.)")
                        .Eol()
                        .Tab()
                        .Str("call wx_simple_html_list_box_set_selection(")
                        .NodeName()
                        .Comma()
                        .Str(index_local)
                        .Str(")")
                        .Eol()
                        .Str("end block");
                }
                else
                {
                    code.Eol(eol_if_needed);
                    GenFfiCall(code,
                               { "wxSimpleHtmlListBox", "SetSelection", "set_selection!", {} },
                               [&](Code& call)
                               {
                                   call.Str(index_local);
                               });
                }
            }
            else
            {
                code.Eol(eol_if_empty);
                if (code.HasValue(prop_validator_variable))
                {
                    code.as_string(prop_validator_variable) << " = ";
                    code.QuotedString(prop_selection_string);
                    if (code.is_cpp())
                    {
                        code << ";  // set validator variable";
                    }
                    else
                    {
                        code << "  # set validator variable";
                    }
                }
                else
                {
                    code.NodeName().Function("SetStringSelection(");
                    code.QuotedString(prop_selection_string).EndFunction();
                }
            }
        }
        else
        {
            int sel = code.node()->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) array.size())
            {
                if (code.is_ffi())
                {
                    code.Eol(eol_if_empty);
                    GenFfiCall(code,
                               { "wxSimpleHtmlListBox", "SetSelection", "set_selection!", {} },
                               [&](Code& call)
                               {
                                   call.as_string(prop_selection_int);
                               });
                }
                else
                {
                    code.Eol(eol_if_empty)
                        .NodeName()
                        .Function("SetSelection(")
                        .as_string(prop_selection_int)
                        .EndFunction();
                }
            }
        }
    }

    return true;
}

bool HtmlListBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/htmllbox.h>", set_src, set_hdr);
    return true;
}

bool HtmlListBoxGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                      GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/html'");
        return true;
    }

    return false;
}

// ../../wxSnapShot/src/xrc/xh_simplehtmllbox.cpp
// ../../../wxWidgets/src/xrc/xh_simplehtmllbox.cpp

int HtmlListBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxSimpleHtmlListBox");

    if (node->HasValue(prop_contents))
    {
        auto content = item.append_child("content");
        auto array = node->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            content.append_child("item").text().set(iter);
        }
    }

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->HasValue(prop_selection_string))
        {
            ADD_ITEM_COMMENT("You cannot use selection_string for the selection in XRC.")
        }
        GenXrcComments(node, item);
    }

    return result;
}

void HtmlListBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSimpleHtmlListBoxXmlHandler");
}
