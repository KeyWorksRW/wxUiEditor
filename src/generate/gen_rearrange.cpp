/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRearrangeCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/rearrangectrl.h>  // various controls for rearranging the items interactively
#include <wx/stattext.h>       // wxStaticText base header

#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "utils.h"            // Utility functions that work with properties
#include "write_code.h"       // WriteCode -- Write code to Scintilla or file

#include "gen_rearrange.h"

wxObject* RearrangeCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    if (Project.get_CodePreference() == GenLang::ruby ||
        Project.get_CodePreference() == GenLang::xrc)
    {
        wxString msg = "wxRearrangeCtrl not available in ";
        if (Project.get_CodePreference() == GenLang::ruby)
        {
            msg += "wxRuby3";
        }
        else
        {
            msg += "XRC";
        }
        auto* widget =
            new wxStaticText(wxStaticCast(parent, wxWindow), wxID_ANY, msg, wxDefaultPosition,
                             wxDefaultSize, wxALIGN_CENTER_HORIZONTAL | wxBORDER_RAISED);
        widget->Wrap(DlgPoint(150));
        return widget;
    }
    auto* widget =
        new wxRearrangeCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                            DlgSize(node, prop_size), wxArrayInt(), wxArrayString(),
                            node->as_int(prop_type) | GetStyleInt(node));

    auto items = node->as_checklist_items(prop_contents);
    if (items.size())
    {
        for (auto& iter: items)
        {
            auto pos = widget->GetList()->Append(iter.label.wx());
            if (iter.checked == "1")
            {
                widget->GetList()->Check(pos);
            }
        }

        if (node->as_string(prop_selection_string).size())
        {
            widget->GetList()->SetStringSelection(node->as_wxString(prop_selection_string));
        }
        else
        {
            int sel = node->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) widget->GetList()->GetCount())
            {
                widget->GetList()->SetSelection(sel);
            }
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool RearrangeCtrlGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI rearrange-ctrl factory takes two array arguments between the size and the
    // style: the order (wxArrayInt) and the items (wxArrayString). kwxGO and kwxFortran accept an
    // empty value in place of each (nil / a freshly created array object); kwxJulia's dummies are
    // `Union{..., Nothing}`, so `nothing` is the empty array; kwxLuaJIT and kwxTypeScript take
    // null; kwxRust's builder takes `&impl WxArrayInt`/`&impl WxArrayString`
    // (rearrange_ctrl.rs:55/61), so it passes fresh arrays.
    if (code.is_ffi())
    {
        // prop_type is the control's own selection style; wxLB_SINGLE is the wrapper default and
        // contributes no flags (the C++ path below treats it the same way).
        const std::string reorder_type = code.node()->as_string(prop_type);
        GenFfiWindowCtor(code, "wxRearrangeCtrl", FfiCtorKind::rearrange,
                         reorder_type == "wxLB_SINGLE" ? "0" : reorder_type);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id);
    code.Comma().Pos().Comma().WxSize();
    code.Comma();
    if (code.is_cpp())
    {
        // wxRearrangeCtrl's constructor requires wxArrayInt and wxArrayString arguments; wxArrayInt
        // has no converting constructor taking a standard vector, so the wx types must be used
        // even when generating wxWidgets 3.3 code.
        code += "wxArrayInt(), wxArrayString()";
    }
    else
    {
        code += "[], []";
    }

    Node* node = code.node();
    const auto& type = node->as_string(prop_type);
    const auto& style = node->as_string(prop_style);
    const auto& win_style = node->as_string(prop_window_style);

    if (type == "wxLB_SINGLE" && style.empty() && win_style.empty())
    {
        if (node->HasValue(prop_window_name))
        {
            code += ", 0";
        }
    }
    else
    {
        code.Comma().Add(type).Comma().Style();
    }

    if (node->HasValue(prop_window_name))
    {
        code.Comma().Add("wxDefaultValidator").Comma().QuotedString(prop_window_name);
    }
    code.EndFunction();

    return true;
}

bool RearrangeCtrlGenerator::SettingsCode(Code& code)
{
    // The FFI items are appended through `GetList()`: kwxGO returns an unsafe.Pointer, kwxRust an
    // `Option<RearrangeList>`, and kwxFortran publishes only `wx_rearrange_list_check` from
    // wx_rearrange_list.f90 (`append`/`set_string_selection` are not wrapped), so the chained C++
    // form cannot be expressed and the items are instead passed to the constructor, which every
    // binding's factory accepts.
    if (code.is_ffi())
    {
        return true;
    }

    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            code.Eol(eol_if_empty).NodeName().Function("SetFocus(").EndFunction();
        }
    }
    if (code.HasValue(prop_contents))
    {
        Node* node = code.node();
        auto contents = node->as_checklist_items(prop_contents);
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
                    .Function("GetList()")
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
                code.NodeName()
                    .Function("GetList()")
                    .Function("Append(")
                    .QuotedString(iter.label)
                    .EndFunction();
                if (iter.checked == "1")
                {
                    code.Eol()
                        .NodeName()
                        .Function("GetList()")
                        .Function("Check(item_position")
                        .EndFunction();
                }
            }
            code.CloseBrace();
        }

        if (code.HasValue(prop_selection_string))
        {
            code.Eol(eol_if_empty).NodeName().Function("GetList()").Function("SetStringSelection(");
            code.QuotedString(prop_selection_string).EndFunction();
        }
        else
        {
            int sel = node->as_int(prop_selection_int);
            if (sel > -1 && sel < (to_int) contents.size())
            {
                code.Eol(eol_if_empty)
                    .NodeName()
                    .Function("GetList()")
                    .Function("SetSelection(")
                    .as_string(prop_selection_int)
                    .EndFunction();
            }
        }
    }
    return true;
}

int RearrangeCtrlGenerator::GetRequiredVersion(Node* node)
{
    if (node->HasValue(prop_contents))
    {
        return std::max(minRequiredVer + 1, BaseGenerator::GetRequiredVersion(node));
    }

    return BaseGenerator::GetRequiredVersion(node);
}

bool RearrangeCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                         std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/rearrangectrl.h>", set_src, set_hdr);
    return true;
}
