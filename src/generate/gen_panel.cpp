/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxPanel generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/panel.h>  // Base header for wxPanel

#include "ffi_names.h"      // GetGoParentRef, GetTypeScriptParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_panel.h"

wxObject* PanelGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxPanel(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                               DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool PanelGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // panel = wx_panel_create(form_window, wxID_ANY(), -1, -1, -1, -1, 0) (wx_panel.f90:37)
        code.NodeName().Str(" = wx_panel_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // panel := wx.NewPanel(frame.Ptr(), wx.ID_ANY, -1, -1, -1, -1, 0) (panel_gen.go:29)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxPanel"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // panel = wxPanel(frame, KwxFFI.ID_ANY(), -1, -1, -1, -1, 0) (wxpanel_gen.jl:3) -- the
        // parent wrapper, the id, then the geometry and style.
        code.AddAuto()
            .NodeName()
            .Str(" = wxPanel(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma()
            .Str(GetJuliaIdExpression(code.node()));
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local panel = wx_classes.wxPanel.Create(frame, wx.ID_ANY, -1, -1, -1, -1, 0)
        // (wxpanel_gen.lua:22) -- the parent wrapper, the id, then the geometry and style.
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxPanel.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma()
            .Str(GetLuaJITIdExpression(code.node()));
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const panel = createWxPanel(frame.ptr, ID_ANY, -1, -1, -1, -1, 0)!;
        // (wxPanel_gen.ts:52)
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxPanel"))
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
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName();
    if (code.IsDefaultPosSizeFlags() && code.IsEqualTo(prop_id, "wxID_ANY"))
    {
        code.EndFunction();
    }
    else
    {
        code.Comma().as_string(prop_id);
        code.PosSizeFlags();
    }
    return true;
}

bool PanelGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                 std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/panel.h>", set_src, set_hdr);
    return true;
}

int PanelGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxPanel");
    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void PanelGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxPanelXmlHandler");
}
