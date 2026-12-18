/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxEditableListBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/editlbox.h>  // ListBox with editable items

#include "ffi_names.h"      // FfiLocalName
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_edit_listbox.h"

wxObject* EditListBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxEditableListBox(wxStaticCast(parent, wxWindow), wxID_ANY,
                                         node->as_wxString(prop_label), DlgPoint(node, prop_pos),
                                         DlgSize(node, prop_size), GetStyleInt(node));

    if (node->HasValue(prop_contents))
    {
        auto array = node->as_wxArrayString(prop_contents);
        widget->SetStrings(array);
    }

    // We don't bind with left-click since the control itself will use it and not pass it to us.

    return widget;
}

bool EditListBoxGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI editable-listbox factory takes the label between the id and the position
    // (editablelistbox_gen.go:21, wxeditablelistbox_gen.jl:3, wxeditablelistbox_gen.lua:22,
    // wx_editable_list_box.f90:30); kwxRust's builder is `new(parent, label)` /
    // `new_full(parent, id, label, rect, style)` (editable_list_box.rs:56/63).
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxEditableListBox", FfiCtorKind::labeled_window);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
    code.PosSizeFlags();

    return true;
}

bool EditListBoxGenerator::SettingsCode(Code& code)
{
    if (code.HasValue(prop_contents))
    {
        auto array = code.node()->as_ArrayString(prop_contents);
        if (code.is_ffi())
        {
            // SetStrings takes a wxArrayString handle in every binding, so the items are built
            // into a real array object first: kwxGO SetStrings(unsafe.Pointer), kwxLuaJIT
            // SetStrings(strings), kwxTypeScript SetStrings(Pointer), kwxRust
            // set_strings(&impl WxArrayString), kwxJulia set_strings!(obj, wxArrayStringBase) and
            // kwxFortran wx_editable_list_box_set_strings(self, wxarraystring_t). A Lua/JS array
            // literal is not accepted by any of them. The array local is `<node>_items` so several
            // editable listboxes in one form cannot collide.
            const std::string items_local =
                FfiLocalName(code.node(), code.get_language()) + "_items";

            if (code.is_fortran())
            {
                // Fortran requires every local declared before the first statement, so the BLOCK
                // construct scopes the array handle instead of extending the subroutine's
                // declaration block.
                code.Eol(eol_if_needed);
                code.Str("block")
                    .Eol()
                    .Tab()
                    .Str("type(wxarraystring_t) :: ")
                    .Str(items_local)
                    .Eol()
                    .Tab()
                    .Str(items_local)
                    .Str(" = wx_array_string_create()");
                for (const auto& iter: array)
                {
                    code.Eol().Tab();
                    GenFfiCall(
                        code,
                        { "wxArrayString", "Add", "add!", {}, FfiFortranResult::none, items_local },
                        [&](Code& call)
                        {
                            call.QuotedString(iter);
                        });
                }
                code.Eol()
                    .Tab()
                    .Str("call wx_editable_list_box_set_strings(")
                    .NodeName()
                    .Str(", ")
                    .Str(items_local)
                    .Str(")")
                    .Eol()
                    .Str("end block");
                return true;
            }

            code.Eol(eol_if_needed);
            switch (code.get_language())
            {
                case GenLang::go:
                    code.Str(items_local).Str(" := wx.NewArrayString()");
                    break;
                case GenLang::julia:
                    code.Str(items_local).Str(" = wxArrayString()");
                    break;
                case GenLang::luajit:
                    code.Str("local ").Str(items_local).Str(" = wx_classes.wxArrayString.Create()");
                    break;
                case GenLang::rust:
                    code.Str("let ").Str(items_local).Str(" = ArrayString::new();");
                    break;
                default:  // GenLang::typescript
                    code.Str("const ")
                        .Str(items_local)
                        .Str(" = createWxArrayString()!")
                        .Str(code.get_traits().stmt_end);
                    break;
            }

            for (const auto& iter: array)
            {
                code.Eol(eol_if_needed);
                GenFfiCall(
                    code,
                    { "wxArrayString", "Add", "add!", {}, FfiFortranResult::none, items_local },
                    [&](Code& call)
                    {
                        call.QuotedString(iter);
                    });
            }

            code.Eol(eol_if_needed);
            switch (code.get_language())
            {
                case GenLang::go:
                    code.NodeName().Str(".SetStrings(").Str(items_local).Str(".Ptr())");
                    break;
                case GenLang::julia:
                    code.Str("set_strings!(").NodeName().Str(", ").Str(items_local).Str(")");
                    break;
                case GenLang::luajit:
                    code.NodeName().Str(":SetStrings(").Str(items_local).Str(")");
                    break;
                case GenLang::rust:
                    code.NodeName().Str(".set_strings(&").Str(items_local).Str(")");
                    code.Str(code.get_traits().stmt_end);
                    break;
                default:  // GenLang::typescript
                    code.NodeName().Str(".SetStrings(").Str(items_local).Str(".ptr)");
                    code.Str(code.get_traits().stmt_end);
                    break;
            }
            return true;
        }

        if (code.is_cpp())
        {
            code.OpenBrace();
            if (UseStdContainers())
            {
                code.Str("std::vector<wxString> tmp_array;");
            }
            else
            {
                code.Str("wxArrayString tmp_array;");
            }
            for (auto& iter: array)
            {
                code.Eol().Str("tmp_array.push_back(wxString::FromUTF8(\"") << iter << "\"));";
            }
            code.Eol().NodeName() += "->SetStrings(tmp_array);";
            code.CloseBrace();
        }
        else
        {
            code.NodeName().Function("SetStrings([");
            for (auto& iter: array)
            {
                code.Eol().Tab().QuotedString(iter) += ",";
            }
            code.GetCode().pop_back();  // remove trailing comma
            code.Eol().Tab().Str("]").EndFunction();
        }
    }

    return true;
}

bool EditListBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/editlbox.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/listbase.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_editlbox.cpp
// ../../../wxWidgets/src/xrc/xh_editlbox.cpp

int EditListBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxEditableListBox");

    ADD_ITEM_PROP(prop_label, "label")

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
        GenXrcComments(node, item);
    }

    return result;
}

void EditListBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxEditableListBoxXmlHandler");
}
