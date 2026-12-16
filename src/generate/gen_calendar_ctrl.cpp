/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxCalendarCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/calctrl.h>           // date-picker control
#include <wx/generic/calctrlg.h>  // date-picker control

#include "ffi_names.h"      // GetFortranParentRef / GetTypeScriptParentRef and friends
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "code.h"  // Code -- Helper class for generating code

#include "gen_calendar_ctrl.h"

namespace
{
    [[nodiscard]] auto IsGenericVersion(Node* node) -> bool
    {
        return node->as_view(prop_subclass).starts_with("wxGeneric") ||
               node->as_bool(prop_use_generic);
    }
}  // namespace

auto CalendarCtrlGenerator::CreateMockup(Node* node, wxObject* parent) -> wxObject*
{
    wxCalendarCtrlBase* widget = nullptr;
    if (IsGenericVersion(node))
    {
        widget = new wxGenericCalendarCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                           wxDefaultDateTime, DlgPoint(node, prop_pos),
                                           DlgSize(node, prop_size), GetStyleInt(node));
    }
    else
    {
        widget = new wxCalendarCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, wxDefaultDateTime,
                                    DlgPoint(node, prop_pos), DlgSize(node, prop_size),
                                    GetStyleInt(node));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

auto CalendarCtrlGenerator::ConstructionCode(Code& code) -> bool
{
    // The six kwxFFI lanes construct through their own factory, never the C++ `new` form. The date
    // sits between the id and the geometry, and only Go/LuaJIT/TypeScript accept a nullable one:
    //   - Fortran: wx_calendar_ctrl_create(parent, id, date, x, y, w, h, style)
    //     (wx_calendar_ctrl.f90:45)
    //   - Julia: wxCalendarCtrl(parent, id, nothing, x, y, w, h, style) (wxcalendarctrl_gen.jl:3)
    //   - LuaJIT: wx_classes.wxCalendarCtrl.Create(parent, id, nil, ...)
    //     (wxcalendarctrl_gen.lua:22)
    //   - Go: wx.NewCalendarCtrl(parent, id, nil, ...) (calendarctrl_gen.go:21)
    //   - Rust: CalendarCtrl::new_full(&parent, id, &date, rect, style) (calendar_ctrl.rs:61)
    //   - TypeScript: createWxCalendarCtrl(parent, id, null, ...) (wxCalendarCtrl_gen.ts:100)
    // The C wrapper substitutes wxDefaultDateTime for a null date (wx_calendarctrl.cpp:155), which
    // is what the C++ emitter passes, so no lane needs a materialized date except Fortran and Rust
    // -- their dummies are a derived type / `&impl WxDateTime` and cannot be null.
    if (code.is_ffi())
    {
        const std::string class_name =
            IsGenericVersion(code.node()) ? "wxGenericCalendarCtrl" : "wxCalendarCtrl";
        const bool needs_date = code.is_fortran() || code.is_rust();
        const std::string date_var =
            std::string(code.is_rust() ? FfiLocalName(code.node(), GenLang::rust) :
                                         FfiLocalName(code.node(), GenLang::fortran)) +
            "_date";

        if (needs_date)
        {
            if (code.is_fortran())
            {
                // dt = wx_date_time_create() (wx_date_time.f90:432); the wrapper copies the value,
                // so the local is released after the factory call.
                code.Str(date_var).Str(" = wx_date_time_create()").Eol();
            }
            else
            {
                // let calendar_date = wx::date_time::DateTime::new(); (date_time.rs:197)
                code.Str("let ")
                    .Str(date_var)
                    .Str(" = wx::date_time::DateTime::new()")
                    .Str(code.get_traits().stmt_end)
                    .Eol();
            }
        }

        if (code.is_fortran())
        {
            // calendar = wx_calendar_ctrl_create(page, wxID_ANY(), dt, -1, -1, -1, -1, style).
            // Always the native factory: the node's local is declared `type(wxcalendarctrl_t)` from
            // the declaration name (gen_fortran.cpp NeedsFortranLocal -> ClassTypeName), and
            // wx_generic_calendar_ctrl_create returns the sibling type(wxgenericcalendarctrl_t)
            // (wx_generic_calendar_ctrl.f90:26), which a wxcalendarctrl_t local cannot hold. The
            // generic variant is the hidden compatibility flag documented at
            // src/xml/widgets.xml:508.
            code.NodeName()
                .Str(" = wx_calendar_ctrl_create(")
                .Str(GetFortranParentRef(code.node()));
            code.Comma().Str(GetFortranIdExpression(code.node())).Comma().Str(date_var);
            GenFortranWindowPosSizeStyleArgs(code, "0");
            code.Str(")");
            code.Eol();
            code.Str("call wx_date_time_delete(").Str(date_var).Str(")");
            return true;
        }

        if (code.is_julia())
        {
            // calendar = wxCalendarCtrl(page, KwxFFI.ID_ANY(), nothing, -1, -1, -1, -1, style)
            code.AddAuto()
                .NodeName()
                .Str(" = ")
                .Str(class_name)
                .Str("(")
                .Str(GetJuliaParentRef(code.node()))
                .Comma();
            code.Str(GetJuliaIdExpression(code.node())).Str(", nothing");
            GenJuliaWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            // local calendar = wx_classes.wxCalendarCtrl.Create(page, wx.ID_ANY, nil, ...)
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.")
                .Str(class_name)
                .Str(".Create(")
                .Str(GetLuaJITParentRef(code.node()))
                .Comma();
            code.Str(GetLuaJITIdExpression(code.node())).Str(", nil");
            GenLuaJITWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_go())
        {
            // calendar := wx.NewCalendarCtrl(page.Ptr(), wx.ID_ANY, nil, -1, -1, -1, -1, style)
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName(class_name))
                .Str("(")
                .Str(GetGoParentRef(code.node()));
            GenGoWindowIdArg(code);
            code.Str(", nil");
            GenGoWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            // let calendar = CalendarCtrl::new_full(&page, constants::ID_ANY(), &calendar_date,
            //     wx::support::Rect::default(), style);
            code.Str("let ").NodeName().Str(" = ").Str(GetRustFactoryName(class_name));
            code.Str("::new_full(")
                .Str(GetRustParentRef(code.node()))
                .Comma()
                .Str(GetRustIdExpression(code.node()))
                .Comma()
                .Str("&")
                .Str(date_var)
                .Comma()
                .Str(GetRustRectFromNode(code.node()))
                .Comma()
                .Str(GetFfiFactoryStyle(code, "0"))
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        // TypeScript: const calendar = createWxCalendarCtrl(page.ptr, ID_ANY, null, -1, -1, -1,
        //     -1, CAL_SHOW_HOLIDAYS)!;
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName(class_name))
            .Str("(")
            .Str(GetTypeScriptParentRef(code.node()))
            .Str(", ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Str(", null");
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    bool const use_generic_version = IsGenericVersion(code.node());
    code.AddAuto().NodeName().CreateClass(use_generic_version);
    code.ValidParentName().Comma().as_string(prop_id).Comma();
    if (code.is_ruby())
    {
        code.Str("DateTime.now");
    }

    else
    {
        code.Add("wxDefaultDateTime");
    }
    code.PosSizeFlags();

    return true;
}

auto CalendarCtrlGenerator::SettingsCode(Code& code) -> bool
{
    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            code.Eol(eol_if_empty).NodeName().Function("SetFocus(").EndFunction();
        }
    }
    return true;
}

auto CalendarCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr,
                                        GenLang /* language unused */) -> bool
{
    if (IsGenericVersion(node))
    {
        InsertGeneratorInclude(node, "#include <wx/calctrl.h>\n#include <wx/generic/calctrlg.h>",
                               set_src, set_hdr);
    }
    else
    {
        InsertGeneratorInclude(node, "#include <wx/calctrl.h>", set_src, set_hdr);
    }

    return true;
}

auto CalendarCtrlGenerator::GetPythonImports(Node* /*unused*/, std::set<std::string>& set_imports)
    -> bool
{
    set_imports.insert("import wx.adv");
    return true;
}

// ../../wxSnapShot/src/xrc/xh_cald.cpp
// ../../../wxWidgets/src/xrc/xh_cald.cpp

auto CalendarCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
    -> int
{
    // REVIEW: [Randalphwa - 03-24-2026] I don't think XRC supports this, but need to check to be
    // sure.
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCalendarCtrl");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void CalendarCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCalendarCtrlXmlHandler");
}
