/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxListBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/listbox.h>  // wxListBox class interface

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "utils.h"          // Utility functions that work with properties

#include "gen_listbox.h"

using namespace code;

wxObject* ListBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxListBox(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                                 DlgSize(node, prop_size), 0, nullptr,
                                 node->as_int(prop_type) | GetStyleInt(node));

    if (node->HasValue(prop_contents))
    {
        auto array = node->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            widget->Append(iter.wx());
        }

        if (node->as_string(prop_selection_string).size())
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

bool ListBoxGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI listbox factory takes the full positional list (parent, id, x, y, w, h, count,
    // items, style). The C++ shape `wxListBox(page, id)` names nothing callable in any binding --
    // the wrapper factories have no default arguments -- so the FFI lanes go through the shared
    // constructor emitter (gen_common.cpp).
    if (code.is_ffi())
    {
        // prop_type is the list's own selection style; wxLB_SINGLE is the wrapper default and is
        // spelled as no flags (every compiled sample passes 0 for it), so only a non-default type
        // contributes to the style argument.
        const std::string list_type = code.node()->as_string(prop_type);
        GenFfiWindowCtor(code, "wxListBox", FfiCtorKind::item_list,
                         list_type == "wxLB_SINGLE" ? "0" : list_type);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id);
    auto params_needed = code.WhatParamsNeeded();
    if (params_needed != nothing_needed || !code.IsEqualTo(prop_type, "wxLB_SINGLE"))
    {
        code.Comma().Pos().Comma().WxSize();
        code.Comma();
        if (code.is_cpp())
        {
            code += "0, nullptr";
        }
        else
        {
            code += "[]";
        }
        code.Comma().Style(nullptr, code.node()->as_string(prop_type));

        if (params_needed & window_name_needed)
        {
            code.Comma().Add("wxDefaultValidator").QuotedString(prop_window_name);
        }
    }
    code.EndFunction();

    return true;
}

bool ListBoxGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form) && !code.is_ffi())
        {
            code.Eol(eol_if_empty).NodeName().Function("SetFocus(").EndFunction();
        }
    }

    if (code.HasValue(prop_contents))
    {
        auto array = code.node()->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            if (code.is_ffi())
            {
                // wxListBox.Append(item) is a subroutine in Fortran and void in every other
                // binding, so the emitter must not capture a result (wx_list_box.f90:174).
                code.Eol(eol_if_empty);
                GenFfiCall(code, { "wxListBox", "Append", "append", {} },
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
            if (code.is_ffi())
            {
                // The wrappers disagree on the arity: kwxGO, kwxLuaJIT, kwxRust and kwxTypeScript
                // declare SetStringSelection(str, sel) (listbox_gen.go:148, wxlistbox_gen.lua:144,
                // listbox.rs:188, wxListBox_gen.ts:168), kwxFortran takes
                // (str, logical sel) and kwxJulia has the one-argument query
                // `set_string_selection(obj, s)` (wxlistbox_gen.jl:108).
                std::string_view extra;
                if (code.is_fortran())
                {
                    extra = ", .true.";
                }
                else if (code.is_julia())
                {
                    extra = {};
                }
                else
                {
                    extra = ", true";
                }
                code.Eol(eol_if_empty);
                GenFfiCall(code,
                           { "wxListBox", "SetStringSelection",
                             code.is_julia() ? "set_string_selection" : "set_string_selection!",
                             extra },
                           [&](Code& call)
                           {
                               call.QuotedString(prop_selection_string);
                           });
            }
            else
            {
                code.Eol(eol_if_empty).NodeName().Function("SetStringSelection(");
                code.QuotedString(prop_selection_string).EndFunction();
            }
        }
        else
        {
            int sel = code.IntValue(prop_selection_int);
            if (sel > -1 && sel < (to_int) array.size())
            {
                if (code.is_ffi())
                {
                    // wxListBox.SetSelection takes an integer in Go (sel int), LuaJIT (the raw
                    // `select` is passed through to the C int) and Fortran (select integer(c_int)),
                    // a boolean in Rust/TypeScript, and kwxJulia has the one-argument
                    // `set_selection!(obj, n)` (wxlistbox_gen.jl:97).
                    std::string_view extra;
                    if (code.is_fortran() || code.is_go() || code.is_luajit())
                    {
                        extra = ", 1";
                    }
                    else if (code.is_julia())
                    {
                        extra = {};
                    }
                    else
                    {
                        extra = ", true";
                    }
                    code.Eol(eol_if_empty);
                    GenFfiCall(code, { "wxListBox", "SetSelection", "set_selection!", extra },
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

bool ListBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                   std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/listbox.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

// ../../wxSnapShot/src/xrc/xh_listb.cpp
// ../../../wxWidgets/src/xrc/xh_listb.cpp

int ListBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxListBox");

    if (node->HasValue(prop_contents))
    {
        auto content = item.append_child("content");
        auto array = node->as_ArrayString(prop_contents);
        for (auto& iter: array)
        {
            content.append_child("item").text().set(iter);
        }
    }

    // TODO: [KeyWorks - 06-04-2022] This needs to be supported in XRC
    if (node->HasValue(prop_selection_string))
    {
        item.append_child("value").text().set(node->as_string(prop_selection_string));
    }

    // Older versions of wxWidgets didn't support setting the selection via the value property,
    // so we add the property here even if the above is set.
    if (node->as_int(prop_selection_int) >= 0)
    {
        item.append_child("selection").text().set(node->as_string(prop_selection_int));
    }

    GenXrcStylePosSize(node, item, prop_type);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void ListBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxListBoxXmlHandler");
}
