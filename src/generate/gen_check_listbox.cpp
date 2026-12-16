/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxCheckListBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/checklst.h>  // wxCheckListBox class interface

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties
#include "write_code.h"     // WriteCode -- Write code to Scintilla or file

#include "gen_check_listbox.h"

using namespace code;

wxObject* CheckListBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxCheckListBox(wxStaticCast(parent, wxWindow), wxID_ANY,
                                      DlgPoint(node, prop_pos), DlgSize(node, prop_size), 0,
                                      nullptr, node->as_int(prop_type) | GetStyleInt(node));

    auto items = node->as_checklist_items(prop_contents);
    if (items.size())
    {
        for (auto& iter: items)
        {
            auto pos = widget->Append(iter.label.wx());
            if (iter.checked == "1")
            {
                widget->Check(pos);
            }
        }

        if (node->as_string(prop_selection_string).size())
        {
            widget->SetStringSelection(node->as_wxString(prop_selection_string));
        }
        else
        {
            int sel = node->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) widget->GetCount())
            {
                widget->SetSelection(sel);
            }
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool CheckListBoxGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI check-listbox factory takes the full positional list (parent, id, x, y, w, h,
    // count, items, style); the wrapper factories declare no default arguments.
    if (code.is_ffi())
    {
        const std::string list_type = code.node()->as_string(prop_type);
        GenFfiWindowCtor(code, "wxCheckListBox", FfiCtorKind::item_list,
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

bool CheckListBoxGenerator::SettingsCode(Code& code)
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
        Node* node = code.node();
        auto contents = node->as_checklist_items(prop_contents);

        if (code.is_ffi())
        {
            // Every item is appended in order, so the position of each item is its index. That
            // lets the check be spelled with a literal and avoids depending on Append's return
            // value, which the wrappers do not agree on (kwxGO and kwxRust return the index,
            // kwxLuaJIT and kwxTypeScript return void, kwxFortran returns integer(c_int) only
            // through wx_check_list_box_append).
            int position = 0;
            for (const auto& iter: contents)
            {
                code.Eol(eol_if_empty);
                // kwxFortran's wx_check_list_box_append returns integer(c_int) (a result Fortran
                // cannot discard), but wx_check_list_box_append_string is a plain subroutine
                // (wx_check_list_box.f90:129 vs :263), so the discarded-result append uses it.
                GenFfiCall(code,
                           { "wxCheckListBox",
                             code.is_fortran() ? "AppendString" : "Append",
                             "append",
                             {} },
                           [&](Code& call)
                           {
                               call.QuotedString(iter.label);
                           });
                if (iter.checked == "1")
                {
                    code.Eol();
                    GenFfiCall(code,
                               { "wxCheckListBox", "Check", "check!",
                                 code.is_fortran() ? ", .true." : ", true" },
                               [&](Code& call)
                               {
                                   call.itoa(position);
                               });
                }
                ++position;
            }

            if (code.HasValue(prop_selection_string))
            {
                code.Eol(eol_if_empty);
                if (code.is_rust())
                {
                    // kwxRust's CheckListBox declares the one-argument query overload
                    // (check_list_box.rs:167).
                    code.NodeName()
                        .Str(".set_string_selection(")
                        .QuotedString(prop_selection_string);
                    code.Str(")").Str(code.get_traits().stmt_end);
                }
                else if (code.is_fortran())
                {
                    // wx_check_list_box_set_string_selection returns logical
                    // (wx_check_list_box.f90:238).
                    code.Str("ignored_result = wx_check_list_box_set_string_selection(")
                        .NodeName()
                        .Comma()
                        .QuotedString(prop_selection_string)
                        .Str(")");
                }
                else
                {
                    // The wrappers declare three different arities. kwxGO's CheckListBox overrides
                    // the member with a single-argument query returning bool
                    // (checklistbox_gen.go:126), kwxJulia's is the same shape as a free function
                    // (wxlistbox_gen.jl:108 via wxCheckListBox), while kwxLuaJIT and kwxTypeScript
                    // inherit the two-argument SetStringSelection(str, sel) from wxListBox
                    // (wxlistbox_gen.lua:144, wxListBox_gen.ts:168).
                    GenFfiCall(code,
                               { "wxCheckListBox", "SetStringSelection", "set_string_selection",
                                 (code.is_go() || code.is_julia()) ? "" : ", true" },
                               [&](Code& call)
                               {
                                   call.QuotedString(prop_selection_string);
                               });
                }
            }
            else
            {
                int sel = node->as_int(prop_selection_int);
                if (sel > -1 && sel < (to_int) contents.size())
                {
                    code.Eol(eol_if_empty);
                    if (code.is_rust())
                    {
                        // Single-argument set_selection(n) (check_list_box.rs:159).
                        code.NodeName().Str(".set_selection(").as_string(prop_selection_int);
                        code.Str(")").Str(code.get_traits().stmt_end);
                    }
                    else if (code.is_go())
                    {
                        // Single-argument SetSelection(n) (checklistbox_gen.go:118).
                        code.NodeName().Str(".SetSelection(").as_string(prop_selection_int);
                        code.Str(")").Str(code.get_traits().stmt_end);
                    }
                    else if (code.is_fortran())
                    {
                        // Subroutine wx_check_list_box_set_selection(self, n)
                        // (wx_check_list_box.f90:226).
                        code.Str("call wx_check_list_box_set_selection(").NodeName().Comma();
                        code.as_string(prop_selection_int).Str(")");
                    }
                    else
                    {
                        // Inherited two-argument SetSelection(index, sel) in LuaJIT and
                        // TypeScript; Julia's one-argument set_selection!(obj, n).
                        GenFfiCall(code,
                                   { "wxCheckListBox", "SetSelection", "set_selection!",
                                     code.is_julia() ? "" : ", true" },
                                   [&](Code& call)
                                   {
                                       call.as_string(prop_selection_int);
                                   });
                    }
                }
            }
            return true;
        }

        bool checked_item = false;
        for (auto& iter: contents)
        {
            if (iter.checked == "1")
            {
                checked_item = true;
                break;
            }
        }

        if (!checked_item)
        {
            for (auto& iter: contents)
            {
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("Append(")
                    .QuotedString(iter.label)
                    .EndFunction();
            }
        }
        else
        {
            code.OpenBrace();
            if (code.is_cpp())
            {
                code += "int item_position;";
            }
            for (auto& iter: contents)
            {
                code.Eol(eol_if_empty);
                if (iter.checked == "1")
                {
                    code += "item_position = ";
                }
                code.NodeName().Function("Append(").QuotedString(iter.label).EndFunction();
                if (iter.checked == "1")
                {
                    code.Eol().NodeName().Function("Check(item_position").EndFunction();
                }
            }
            code.CloseBrace();
        }

        if (code.HasValue(prop_selection_string))
        {
            code.Eol(eol_if_empty).NodeName().Function("SetStringSelection(");
            code.QuotedString(prop_selection_string).EndFunction();
        }
        else
        {
            int sel = node->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) contents.size())
            {
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("SetSelection(")
                    .as_string(prop_selection_int)
                    .EndFunction();
            }
        }
    }
    return true;
}

int CheckListBoxGenerator::GetRequiredVersion(Node* node)
{
    if (node->HasValue(prop_contents))
    {
        return std::max(minRequiredVer + 1, BaseGenerator::GetRequiredVersion(node));
    }

    return BaseGenerator::GetRequiredVersion(node);
}

bool CheckListBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/checklst.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

// ../../wxSnapShot/src/xrc/xh_chckl.cpp
// ../../../wxWidgets/src/xrc/xh_chckl.cpp

int CheckListBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCheckListBox");

    if (node->HasValue(prop_contents))
    {
        auto content = item.append_child("content");
        auto array = node->as_checklist_items(prop_contents);
        for (auto& iter: array)
        {
            auto child = content.append_child("item");
            child.text().set(iter.label);
            if (iter.checked == "1")
            {
                child.append_attribute("checked").set_value("1");
            }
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

void CheckListBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCheckListBoxXmlHandler");
}
