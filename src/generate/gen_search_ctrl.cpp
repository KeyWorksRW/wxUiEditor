/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxSearchCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/srchctrl.h>  // wxSearchCtrlBase class

#include "ffi_names.h"      // GetFortranParentRef / GetTypeScriptParentRef and friends
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_search_ctrl.h"

wxObject* SearchCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxSearchCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_value),
                         DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    if (node->HasValue(prop_hint))
    {
        // REVIEW: [Randalphwa - 10-17-2023] In 3.3, this now generates an assertion error,
        // even though it works fine. I have entered issue #23975 for this in the wxWidgets
        // repo.
        widget->SetHint(node->as_wxString(prop_hint));
    }

    if (node->HasValue(prop_search_button))
    {
        widget->ShowSearchButton(node->as_bool(prop_search_button));
    }

    if (node->HasValue(prop_cancel_button))
    {
        widget->ShowCancelButton(node->as_bool(prop_cancel_button));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool SearchCtrlGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI lanes construct through their own factory, never the C++ `new` form. Every call
    // below is the declared signature of that binding: wx_search_ctrl_create
    // (wx_search_ctrl.f90:91), wxSearchCtrl (wxsearchctrl_gen.jl:3), wx_classes.wxSearchCtrl.Create
    // (wxsearchctrl_gen.lua:27), wx.NewSearchCtrl (searchctrl_gen.go:21), SearchCtrl::new
    // (search_ctrl.rs:56) and createWxSearchCtrl (wxSearchCtrl_gen.ts:293).
    //
    // LuaJIT is the one lane whose facade table has no `wx.SearchCtrl`: the factory is a member of
    // the generated module table (`wx_classes.wxSearchCtrl.Create`), which is why the old
    // `wx.SearchCtrl(...)` form failed at run time.
    if (code.is_fortran())
    {
        // searchCtrl = wx_search_ctrl_create(page, wxID_ANY(), "", -1, -1, -1, -1, 0)
        // The style dummy is integer(c_int) (wx_search_ctrl.f90:91), so no kind conversion.
        code.NodeName().Str(" = wx_search_ctrl_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node())).Comma().QuotedString(prop_value);
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // searchCtrl = wxSearchCtrl(page, KwxFFI.ID_ANY(), "", -1, -1, -1, -1, 0) -- the factory
        // takes the parent wrapper, not its pointer (wxsearchctrl_gen.jl:3).
        code.AddAuto()
            .NodeName()
            .Str(" = wxSearchCtrl(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma().QuotedString(prop_value);
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local searchCtrl = wx_classes.wxSearchCtrl.Create(page, wx.ID_ANY, "", -1, -1, -1, -1, 0)
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxSearchCtrl.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma().QuotedString(prop_value);
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // searchCtrl := wx.NewSearchCtrl(page.Ptr(), wx.ID_ANY, "", -1, -1, -1, -1, 0)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxSearchCtrl"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        code.Comma().QuotedString(prop_value);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let search_ctrl = SearchCtrl::new(&page, ""); -- the short constructor takes the parent
        // and the value only (search_ctrl.rs:56).
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxSearchCtrl")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Comma().QuotedString(prop_value);
        code.EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const searchCtrl = createWxSearchCtrl(page.ptr, ID_ANY, "", -1, -1, -1, -1, 0)!;
        // -- the factory declares `value: string | Pointer` and a `style: number`, and returns a
        // nullable wrapper, so the literal is passed and the result asserted non-null
        // (wxSearchCtrl_gen.ts:293).
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxSearchCtrl"))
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
        code.Str(", ").QuotedString(prop_value);
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_value);
    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool SearchCtrlGenerator::SettingsCode(Code& code)
{
    if (code.HasValue(prop_hint))
    {
        code.Eol(eol_if_empty);
        if (code.is_ffi())
        {
            // wx_search_ctrl_set_hint returns a logical (wx_search_ctrl.f90:403), so Fortran
            // captures it in the scratch local; Julia's free function returns Bool and carries no
            // `!` (wxsearchctrl_gen.jl:257); LuaJIT inherits SetHint from its wxTextEntry mixin
            // (wxtextentry_gen.lua:178).
            GenFfiCall(code,
                       { "wxSearchCtrl", "SetHint", "set_hint", {}, FfiFortranResult::logical },
                       [&](Code& call)
                       {
                           call.QuotedString(prop_hint);
                       });
        }
        else
        {
            code.NodeName().Function("SetHint(").QuotedString(prop_hint).EndFunction();
        }
    }

    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            code.Eol(eol_if_empty);
            if (code.is_ffi())
            {
                GenFfiSetFocus(code);
            }
            else
            {
                code.NodeName().Function("SetFocus(").EndFunction();
            }
        }
    }

    if (code.IsTrue(prop_search_button))
    {
        code.Eol(eol_if_empty);
        if (code.is_ffi())
        {
            // Fortran's dummy is a logical, and Code::True() spells it `.TRUE.` for that lane.
            GenFfiCall(code, { "wxSearchCtrl", "ShowSearchButton", "show_search_button!" },
                       [&](Code& call)
                       {
                           call.True();
                       });
        }
        else
        {
            code.NodeName().Function("ShowSearchButton(").True().EndFunction();
        }
    }

    if (code.IsTrue(prop_cancel_button))
    {
        code.Eol(eol_if_empty);
        if (code.is_ffi())
        {
            GenFfiCall(code, { "wxSearchCtrl", "ShowCancelButton", "show_cancel_button!" },
                       [&](Code& call)
                       {
                           call.True();
                       });
        }
        else
        {
            code.NodeName().Function("ShowCancelButton(").True().EndFunction();
        }
    }

    return true;
}

bool SearchCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/srchctrl.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_srchctrl.cpp
// ../../../wxWidgets/src/xrc/xh_srchctrl.cpp

int SearchCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxSearchCtrl");

    ADD_ITEM_PROP(prop_value, "value")

    // Note that XRC calls SetDescriptiveText() instead of SetHint() which has a different
    // appearance (SetDescription text is not greyed out).
    ADD_ITEM_PROP(prop_hint, "hint")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->as_bool(prop_search_button))
        {
            ADD_ITEM_COMMENT("XRC does not support ShowSearchButton()")
        }
        if (node->as_bool(prop_cancel_button))
        {
            ADD_ITEM_COMMENT("XRC does not support ShowCancelButton()")
        }
        GenXrcComments(node, item);
    }

    return result;
}

void SearchCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSearchCtrlXmlHandler");
}
