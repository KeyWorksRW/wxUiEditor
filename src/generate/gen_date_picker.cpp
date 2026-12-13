/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxDatePickerCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-06-2026]

#include <wx/datectrl.h>  // implements wxDatePickerCtrl

#include "gen_date_picker.h"

#include "ffi_names.h"      // GetGoParentRef, GetJuliaParentRef, ...
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

wxObject* DatePickerCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxDatePickerCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, wxDefaultDateTime,
                             DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    if (node->as_string(prop_style).contains("wxDP_ALLOWNONE"))
    {
        widget->SetNullText(node->as_wxString(prop_null_text));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool DatePickerCtrlGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI date-picker factories take the full positional list (parent, id, date, x, y,
    // width, height, style); the C++ shape `wxDatePickerCtrl(parent, id, date, ...)` names nothing
    // callable there (datepickerctrl_gen.go:21, wx_date_picker_ctrl.f90:23). Only Go, LuaJIT and
    // TypeScript declare the date argument nullable; Julia wants `nothing` and kwxRust takes
    // `&impl WxDateTime`, so those two lanes build a real DateTime and Fortran has to as well
    // (its dummy is `class(wxdatetime_t)`, which cannot be null).
    if (code.is_ffi())
    {
        Node* node = code.node();
        const std::string style =
            node->HasValue(prop_style) ? node->as_string(prop_style) : "wxDP_DEFAULT";

        const bool needs_datetime = code.is_fortran() || code.is_rust();
        const std::string date_var =
            std::string(FfiLocalName(node, code.get_language())) + "_date";
        if (needs_datetime)
        {
            if (code.is_fortran())
            {
                // dt = wx_date_time_create()  (wx_date_time.f90:432; free it after the picker
                // has copied it).
                code.Str(date_var).Str(" = wx_date_time_create()").Eol();
            }
            else
            {
                // let date_picker_date = wx::date_time::DateTime::new();
                code.Str("let ")
                    .Str(date_var)
                    .Str(" = wx::date_time::DateTime::new()")
                    .Str(code.get_traits().stmt_end)
                    .Eol();
            }
        }

        auto emit_date = [&](Code& emit)
        {
            emit.Comma();
            if (code.is_go())
            {
                emit.Str("nil");
            }
            else if (code.is_typescript())
            {
                emit.Str("null");
            }
            else if (code.is_fortran())
            {
                emit.Str(date_var);
            }
            else if (code.is_rust())
            {
                emit.Str("&").Str(date_var);
            }
            else
            {
                // Julia's dummy is `Union{wxDateTime, Nothing}`; LuaJIT unwraps nil with _H.ptr().
                emit.Str(code.is_julia() ? "nothing" : "nil");
            }
        };

        GenFfiPickerCtor(code, "wxDatePickerCtrl", FfiPickerArgs::before_size, emit_date, style);

        if (code.is_fortran())
        {
            // The picker copied the value, so the wrapper can be released.
            code.Eol().Str("call wx_date_time_delete(").Str(date_var).Str(")");
        }

        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma();
    if (code.is_ruby())
    {
        code.Str("DateTime.now");
    }
    else
    {
        code.Add("wxDefaultDateTime");
    }

    code.PosSizeFlags(code::allow_scaling, true, "wxDP_DEFAULT|wxDP_SHOWCENTURY");

    return true;
}

bool DatePickerCtrlGenerator::SettingsCode(Code& code)
{
    if (code.PropContains(prop_style, "wxDP_ALLOWNONE"))
    {
        if (code.is_fortran())
        {
            // call wx_date_picker_ctrl_set_null_text(obj, text) -- receiver first, a subroutine
            // (wx_date_picker_ctrl.f90:64).
            code.Str("call wx_date_picker_ctrl_set_null_text(")
                .NodeName()
                .Comma()
                .QuotedString(prop_null_text)
                .EndFunction();
        }
        else if (code.is_julia())
        {
            // set_null_text!(obj, text) (wxdatepickerctrl_gen.jl:42).
            code.Str("set_null_text!(")
                .NodeName()
                .Comma()
                .QuotedString(prop_null_text)
                .EndFunction();
        }
        else
        {
            // Unchanged shape for C++/Python/Ruby: the original emitter omits the open paren here,
            // and this fix must not alter their output.
            code.NodeName().Function("SetNullText").QuotedString(prop_null_text).EndFunction();
        }
    }

    return true;
}

bool DatePickerCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/datectrl.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/dateevt.h>", set_src, set_hdr);
    if (node->HasValue(prop_validator_variable))
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

// ../../wxSnapShot/src/xrc/xh_datectrl.cpp
// ../../../wxWidgets/src/xrc/xh_datectrl.cpp

int DatePickerCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxDatePickerCtrl");

    if (node->as_string(prop_style).contains("wxDP_ALLOWNONE"))
    {
        item.append_child("null-text").text().set(node->as_string(prop_null_text));
    }

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void DatePickerCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxDateCtrlXmlHandler");
}
