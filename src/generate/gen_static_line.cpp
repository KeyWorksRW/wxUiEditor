//////////////////////////////////////////////////////////////////////////
// Purpose:   wxStaticLine generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/statline.h>  // wxStaticLine class interface

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // Get<Lang>ParentRef / Get<Lang>IdExpression
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_static_line.h"

wxObject* StaticLineGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxStaticLine(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                         DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool StaticLineGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the per-language factory, never the C++ `new` form:
    // wx.NewStaticLine (staticline_gen.go:21), wxStaticLine (wxstaticline_gen.jl:3),
    // wx_classes.wxStaticLine.Create (wxstaticline_gen.lua:22), wx_static_line_create
    // (wx_static_line.f90:17), StaticLine::new_full (src/static_line.rs:59) and createWxStaticLine
    // (wxStaticLine_gen.ts:24). That is the plain-window shape (parent, id, x, y, w, h, style), so
    // GenFfiWindowPosSize()/GetFfiFactoryStyle() spell the geometry and style for every lane.
    //
    // The style is a real control bit: the XML defaults prop_style to wxLI_HORIZONTAL, so
    // HasValue(prop_style) is true and GetFfiFactoryStyle() rewrites it per language
    // (("wxLI_HORIZONTAL") in Fortran, KwxFFI.LI_HORIZONTAL() in Julia). The fallback is "0" for
    // the same reason gen_gauge.cpp passes "0": a wx-prefixed fallback would be appended *in
    // addition to* prop_style and duplicate the bit.
    //
    // Rust is spelled explicitly rather than through GenFfiWindowCtor(): that helper emits a bare
    // `StaticLine` type, and the generated Rust import list carries no `static_line` module, so a
    // qualified `wx::static_line::StaticLine` is the only spelling that resolves.
    if (code.is_ffi())
    {
        const std::string style = GetFfiFactoryStyle(code, "0");

        if (code.is_fortran())
        {
            code.NodeName().Str(" = wx_static_line_create(").Str(GetFortranParentRef(code.node()));
            code.Comma().Str(GetFortranIdExpression(code.node()));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxStaticLine(")
                .Str(GetJuliaParentRef(code.node()))
                .Comma();
            code.Str(GetJuliaIdExpression(code.node()));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxStaticLine.Create(")
                .Str(GetLuaJITParentRef(code.node()))
                .Comma();
            code.Str(GetLuaJITIdExpression(code.node()));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxStaticLine"))
                .Str("(")
                .Str(GetGoParentRef(code.node()));
            GenGoWindowIdArg(code);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style);
            code.Str(")");
            return true;
        }

        if (code.is_rust())
        {
            // StaticLine::new_full takes a wx::support::Rect instead of four integers
            // (src/static_line.rs:59).
            code.Str("let ")
                .NodeName()
                .Str(" = wx::static_line::StaticLine::new_full(")
                .Str(GetRustParentRef(code.node()))
                .Comma()
                .Str(GetRustIdExpression(code.node()))
                .Comma();
            // Match GenFfiWindowPosSize(): a child always exists inside a sizer, so a control with
            // no explicit size falls back to its minimum_size instead of being built at zero size.
            wxSize rect_size = code.node()->as_wxSize(prop_size);
            if (rect_size == wxDefaultSize && !code.node()->is_Form())
            {
                rect_size = code.node()->as_wxSize(prop_minimum_size);
            }
            if (rect_size == wxDefaultSize)
            {
                code.Str("wx::support::Rect::default()");
            }
            else
            {
                code.Str("wx::support::Rect { x: -1, y: -1, width: ")
                    .itoa(rect_size.x)
                    .Str(", height: ")
                    .itoa(rect_size.y)
                    .Str(" }");
            }
            code.Comma().Str(style);
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        // TypeScript: createWxStaticLine returns a nullable wrapper, so the result is asserted
        // non-null.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxStaticLine"))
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
        GenFfiWindowPosSize(code);
        code.Comma().Str(style);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName();
    if (!code.IsEqualTo(prop_id, "wxID_ANY") || code.HasValue(prop_pos) ||
        code.HasValue(prop_size) || code.HasValue(prop_window_name) ||
        code.PropContains(prop_style, "wxLI_VERTICAL"))
    {
        code.Comma().as_string(prop_id).PosSizeFlags();
    }
    else
    {
        code.EndFunction();
    }

    return true;
}

bool StaticLineGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/statline.h>", set_src, set_hdr);
    return true;
}

int StaticLineGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxStaticLine");
    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void StaticLineGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxStaticLineXmlHandler");
}
