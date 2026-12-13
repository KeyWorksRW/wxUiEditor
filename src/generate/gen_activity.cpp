//////////////////////////////////////////////////////////////////////////
// Purpose:   wxActivityIndicator generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/activityindicator.h>  // wxActivityIndicator declaration.

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // GetFortranParentRef / GetTypeScriptParentRef and friends
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_activity.h"

wxObject* ActivityIndicatorGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxActivityIndicator(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                                DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    if (node->as_bool(prop_auto_start))
    {
        widget->Start();
    }

    return widget;
}

bool ActivityIndicatorGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI factories declare (parent, id, x, y, w, h, style):
    //   Fortran  wx_activity_indicator_create(parent, id, x, y, w, h, style)
    //            (wx_activity_indicator.f90:18)
    //   Julia    wxActivityIndicator(parent, id, x, y, w, h, style)
    //            (wxactivityindicator_gen.jl:3)
    //   LuaJIT   wx_classes.wxActivityIndicator.Create(parent, id, x, y, w, h, style)
    //            (wxactivityindicator_gen.lua:22)
    //   Go       wx.NewActivityIndicator(parent, id, x, y, w, h, style)
    //            (activityindicator_gen.go:21)
    //   Rust     ActivityIndicator::new_full(&parent, id, x, y, w, h, style)
    //            (activity_indicator.rs:57; the short `new` drops the id and style)
    //   TS       createWxActivityIndicator(parent, id, x, y, w, h, style)
    //            (wxActivityIndicator_gen.ts:28)
    if (code.is_fortran())
    {
        code.NodeName()
            .Str(" = wx_activity_indicator_create(")
            .Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        code.AddAuto()
            .NodeName()
            .Str(" = wxActivityIndicator(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
        code.Str(GetJuliaIdExpression(code.node()));
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxActivityIndicator.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node()));
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxActivityIndicator"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let indicator = ActivityIndicator::new_full(&page, constants::ID_ANY(), -1, -1, -1, -1,
        //     0);
        code.Str("let ").NodeName().Str(" = ActivityIndicator::new_full(");
        code.Str(GetRustParentRef(code.node())).Comma().Str(GetRustIdExpression(code.node()));
        GenRustWindowXywh(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "0")).Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxActivityIndicator"))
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
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags();

    return true;
}

bool ActivityIndicatorGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_auto_start))
    {
        // A no-argument call: GenFfiCall() requires at least one argument (Julia and Fortran put
        // the receiver inside the parenthesis), so the four spellings are emitted directly.
        if (code.is_fortran())
        {
            // call wx_activity_indicator_start(indicator) -- a void subroutine, so it needs `call `
            // and the receiver first (wx_activity_indicator.f90:37).
            code.Str("call wx_activity_indicator_start(").NodeName().Str(")");
        }
        else if (code.is_julia())
        {
            // start!(indicator) -- receiver first, void so the `!` stays
            // (wxactivityindicator_gen.jl:17).
            code.Str("start!(").NodeName().Str(")");
        }
        else
        {
            // indicator.Start() / indicator:Start() / indicator.start();
            code.NodeName().Function("Start(").EndFunction();
        }
    }
    return true;
}

bool ActivityIndicatorGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                             std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/activityindicator.h>", set_src, set_hdr);
    return true;
}

int ActivityIndicatorGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxActivityIndicator");
    GenXrcStylePosSize(node, item);

    ADD_ITEM_BOOL(prop_auto_start, "running")

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void ActivityIndicatorGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxActivityIndicatorXmlHandler");
}
