/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxPropertyGrid generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/propgrid/propgrid.h>  // wxPropertyGrid

#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "node.h"             // Node class
#include "pugixml.hpp"        // xml read/write/create/process
#include "utils.h"            // Utility functions that work with general properties
#include "utils_prop_grid.h"  // PropertyGrid utilities

#include "gen_prop_grid.h"

wxObject* PropertyGridGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxPropertyGrid(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                           DlgSize(node, prop_size), GetStyleInt(node));

    if (node->HasValue(prop_extra_style))
    {
        widget->SetExtraStyle(node->as_int(prop_extra_style));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

void PropertyGridGenerator::AfterCreation(wxObject* wxobject, wxWindow* /* wxparent */, Node* node,
                                          bool /* is_preview */)
{
    AfterCreationAddItems(wxStaticCast(wxobject, wxPropertyGrid), node);
}

bool PropertyGridGenerator::ConstructionCode(Code& code)
{
    if (code.is_ffi())
    {
        // All six kwxFFI lanes construct through the plain-window factory shape (parent, id, x, y,
        // width, height, style): wx_property_grid_create (wx_property_grid.f90:995),
        // wxPropertyGrid (wxpropertygrid_gen.jl:3), wx_classes.wxPropertyGrid.Create
        // (wxpropertygrid_gen.lua:27), wx.NewPropertyGrid (propertygrid_gen.go:551),
        // PropertyGrid::new_full (src/property_grid.rs:675) and createWxPropertyGrid
        // (wxPropertyGrid_gen.ts:1043). Without this branch the native `new wxPropertyGrid(...)`
        // shape reached Go as `undefined: wx.PG_DEFAULT_STYLE` plus an arity mismatch.
        //
        // wxPG_DEFAULT_STYLE is not exported by any of the six bindings (every surface manifest
        // reports it missing); wxWidgets defines it as 0L (propgrid.h:313), so GetFfiFlagAlias()
        // drops the token and the style arg falls back to the "0" default.
        //
        // SetExtraStyle is declared on wxWindow in every binding: Fortran
        // wx_window_set_extra_style (wx_window.f90:2250, receiver-first, integer(c_long) dummy),
        // Go/Rust/TypeScript/Julia/LuaJIT as the inherited SetExtraStyle/set_extra_style! member
        // (window_gen.go:1204, src/window.rs:1494, wxWindow_gen.ts:1256, wxwindow_gen.jl:1549,
        // wxwindow_gen.lua:1151).
        GenFfiWindowCtor(code, "wxPropertyGrid", FfiCtorKind::plain_window, "0");
        if (code.HasValue(prop_extra_style))
        {
            // The extra-style bitlist is a wx flag mask, so GetFfiFlagExpression() rewrites each
            // wxPG_EX_* token to this language's constant spelling (Fortran nests ior(), LuaJIT
            // sums, the rest join with `|`). Fortran's dummy is integer(c_long) while the constants
            // are integer(c_int), so the mask needs the explicit conversion.
            const std::string extra_style =
                GetFfiFlagExpression(code, code.node()->as_string(prop_extra_style));
            code.Eol();
            if (code.is_fortran())
            {
                code.Str("call wx_window_set_extra_style(")
                    .NodeName()
                    .Str(", int(")
                    .Str(extra_style)
                    .Str(", kind=c_long)");
            }
            else if (code.is_julia())
            {
                code.Str("set_extra_style!(").NodeName().Comma().Str(extra_style).Str(")");
            }
            else if (code.is_luajit())
            {
                code.NodeName().Str(":SetExtraStyle(").Str(extra_style).Str(")");
            }
            else if (code.is_rust())
            {
                // src/window.rs:1494 declares `ex_style: c_long`, but every constants::PG_EX_*
                // accessor returns i32; Rust does not widen implicitly, so the mask is cast.
                code.NodeName()
                    .Str(".set_extra_style((")
                    .Str(extra_style)
                    .Str(") as std::os::raw::c_long)")
                    .Str(code.get_traits().stmt_end);
            }
            else if (code.is_typescript())
            {
                // wxWindow_gen.ts:1256 declares `exStyle: bigint`; the constants are numbers.
                code.NodeName()
                    .Str(".SetExtraStyle(BigInt(")
                    .Str(extra_style)
                    .Str("))")
                    .Str(code.get_traits().stmt_end);
            }
            else  // GenLang::go
            {
                code.NodeName()
                    .Str(".SetExtraStyle(")
                    .Str(extra_style)
                    .Str(")")
                    .Str(code.get_traits().stmt_end);
            }
        }
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags(code::allow_scaling, false, "wxPG_DEFAULT_STYLE");

    if (code.HasValue(prop_extra_style))
    {
        code.Eol().NodeName().Function("SetExtraStyle(").Add(prop_extra_style).EndFunction();
    }

    return true;
}

bool PropertyGridGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/propgrid/propgrid.h>", set_src, set_hdr);

    if (CheckAdvancePropertyInclude(node))
    {
        InsertGeneratorInclude(node, "#include <wx/propgrid/advprops.h>", set_src, set_hdr);
    }

    return true;
}

bool PropertyGridGenerator::GetImports([[maybe_unused]] Node* node,
                                       std::set<std::string>& set_imports, GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/pg'");
        return true;
    }
    return false;
}

int PropertyGridGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxPropertyGrid");
    GenXrcPreStylePosSize(node, item, GetXrcPropertyGridStyle(node, "wxPG_DEFAULT_STYLE"));
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    GenXrcPropertyGridChildren(node, item);

    return result;
}

void PropertyGridGenerator::RequiredHandlers([[maybe_unused]] Node* node,
                                             std::set<std::string>& handlers)
{
    handlers.emplace("wxPropertyGridXmlHandler");
}
