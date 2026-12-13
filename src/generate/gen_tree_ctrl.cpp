/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxTreeCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

// clang-format off
#include <wx/treectrl.h>          // wxTreeCtrl base header
#include <wx/generic/treectlg.h>  // wxGenericTreeCtrl
// clang-format on

#include <string>

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // Get*ParentRef / Get*IdExpression
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_tree_ctrl.h"

wxObject* TreeCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    wxTreeCtrlBase* widget;
    if (node->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        widget = new wxGenericTreeCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                       DlgPoint(node, prop_pos), DlgSize(node, prop_size),
                                       GetStyleInt(node));
    }
    else
    {
        widget = new wxTreeCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                                DlgSize(node, prop_size), GetStyleInt(node));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool TreeCtrlGenerator::ConstructionCode(Code& code)
{
    const bool use_generic_version =
        code.is_cpp() && code.node()->as_string(prop_subclass).starts_with("wxGeneric");

    // The six kwxFFI lanes use the wrapper's two-parent factory (the Create2 overload): the binding
    // puts the compare function and the object data before the parent, and no lane wraps
    // wxGenericTreeCtrl. Each spelling is:
    //   Fortran    wx_tree_ctrl_create2(parent, id, x, y, w, h, style) (wx_tree_ctrl.f90:192)
    //   Julia      wxTreeCtrl(parent, id, x, y, w, h, style) (wxtreectrl_gen.jl:3)
    //   LuaJIT     wx_classes.wxTreeCtrl.Create2(parent, ...) (wxtreectrl_gen.lua:27)
    //   Go         wx.NewTreeCtrl2(parent.Ptr(), id, ...) (treectrl_gen.go:29)
    //   Rust       TreeCtrl::create2(&parent, id, x, y, w, h, style) (src/tree_ctrl.rs:70)
    //   TypeScript createWxTreeCtrl2(parent.ptr, id, ...)! (wxTreeCtrl_gen.ts:603)
    // wx.NewTreeCtrl (the Create overload) takes two extra raw handles the emitter cannot build, so
    // the sizer-parented control uses Create2.
    if (code.is_ffi())
    {
        Node* node = code.node();
        // src/xml/data_ctrls.xml:816 declares wxTR_DEFAULT_STYLE as the class default, so it is the
        // fallback only when the node sets no style of its own; GetFfiFactoryStyle() would
        // otherwise append the same bit twice.
        std::string style = GetFfiFactoryStyle(code, "0");
        if (style == "0")
        {
            style = GetFfiWxConstant(code, "wxTR_DEFAULT_STYLE");
        }

        if (code.is_fortran())
        {
            code.NodeName().Str(" = wx_tree_ctrl_create2(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto().NodeName().Str(" = wxTreeCtrl(").Str(GetJuliaParentRef(node));
            code.Comma().Str(GetJuliaIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).Str(")");
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxTreeCtrl.Create2(")
                .Str(GetLuaJITParentRef(node));
            code.Comma().Str(GetLuaJITIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).Str(")");
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxTreeCtrl2"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).Str(")");
            return true;
        }

        if (code.is_rust())
        {
            // create2(parent, id, x, y, width, height, style) -- the four geometry integers, not a
            // Rect, and the style dummy is i32.
            const wxPoint position = node->as_wxPoint(prop_pos);
            wxSize size = node->as_wxSize(prop_size);
            if (size == wxDefaultSize)
            {
                size = node->as_wxSize(prop_minimum_size);
            }
            const int pos_x = position == wxDefaultPosition ? -1 : position.x;
            const int pos_y = position == wxDefaultPosition ? -1 : position.y;
            const int size_w = size == wxDefaultSize ? -1 : size.x;
            const int size_h = size == wxDefaultSize ? -1 : size.y;

            code.Str("let ")
                .NodeName()
                .Str(" = ")
                .Str(GetRustFactoryName("wxTreeCtrl"))
                .Str("::create2(")
                .Str(GetRustParentRef(node))
                .Str(", ")
                .Str(GetRustIdExpression(node))
                .Str(", ")
                .itoa(pos_x)
                .Str(", ")
                .itoa(pos_y)
                .Str(", ")
                .itoa(size_w)
                .Str(", ")
                .itoa(size_h)
                .Str(", ")
                .Str(style)
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxTreeCtrl2"))
            .Str("(")
            .Str(GetTypeScriptParentRef(node))
            .Str(", ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenFfiWindowPosSize(code);
        code.Str(", ").Str(style).Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto()
        .NodeName()
        .CreateClass(use_generic_version)
        .ValidParentName()
        .Comma()
        .as_string(prop_id);
    code.PosSizeFlags(code::allow_scaling, true, "wxTR_DEFAULT_STYLE");

    return true;
}

bool TreeCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/treectrl.h>", set_src, set_hdr);
    if (node->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        InsertGeneratorInclude(node, "#include <wx/generic/treectlg.h>", set_src, set_hdr);
    }
    return true;
}

// ../../wxSnapShot/src/xrc/xh_tree.cpp
// ../../../wxWidgets/src/xrc/xh_tree.cpp

int TreeCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxTreeCtrl");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void TreeCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxTreeCtrlXmlHandler");
}
