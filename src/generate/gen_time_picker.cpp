/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxTimePickerCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-06-2026]

#include <wx/timectrl.h>  // Declaration of wxTimePickerCtrl class.

#include "gen_time_picker.h"

#include "ffi_names.h"      // GetGoParentRef, GetJuliaParentRef, ...
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

wxObject* TimePickerCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxTimePickerCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, wxDefaultDateTime,
                             DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool TimePickerCtrlGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI time-picker factories take the full positional list (parent, id, date, x, y,
    // width, height, style); the C++ shape `wxTimePickerCtrl(parent, id, date, ...)` names nothing
    // callable there (timepickerctrl_gen.go:21, wx_time_picker_ctrl.f90:19). Only Go, LuaJIT and
    // TypeScript declare the date argument nullable; Julia wants `nothing` and kwxRust takes
    // `&impl WxDateTime`, so those two lanes build a real DateTime and Fortran has to as well
    // (its dummy is `class(wxdatetime_t)`, which cannot be null).
    if (code.is_ffi())
    {
        Node* node = code.node();
        const std::string style =
            node->HasValue(prop_style) ? node->as_string(prop_style) : "wxTP_DEFAULT";

        const bool needs_datetime = code.is_fortran() || code.is_rust();
        const std::string date_var =
            std::string(FfiLocalName(node, code.get_language())) + "_date";
        if (needs_datetime)
        {
            if (code.is_fortran())
            {
                code.Str(date_var).Str(" = wx_date_time_create()").Eol();
            }
            else
            {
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
                emit.Str(code.is_julia() ? "nothing" : "nil");
            }
        };

        GenFfiPickerCtor(code, "wxTimePickerCtrl", FfiPickerArgs::before_size, emit_date, style);

        if (code.is_fortran())
        {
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
    code.PosSizeFlags(code::allow_scaling, true, "wxTP_DEFAULT");

    return true;
}

bool TimePickerCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/timectrl.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/dateevt.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_timectrl.cpp
// ../../../wxWidgets/src/xrc/xh_timectrl.cpp

int TimePickerCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxTimePickerCtrl");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void TimePickerCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxTimeCtrlXmlHandler");
}
