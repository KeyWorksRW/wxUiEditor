//////////////////////////////////////////////////////////////////////////
// Purpose:   wxGauge generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/gauge.h>  // wxGauge interface

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // GetGoParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_gauge.h"

wxObject* GaugeGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxGauge(wxStaticCast(parent, wxWindow), wxID_ANY, node->as_int(prop_range),
                    DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));
    widget->SetValue(node->as_int(prop_position));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool GaugeGenerator::OnPropertyChange(wxObject* widget, Node* /* node */, NodeProperty* prop)
{
    if (prop->isProp(prop_position))
    {
        wxStaticCast(widget, wxGauge)->SetValue(prop->as_int());
        return true;
    }

    return false;
}

bool GaugeGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // level_gauge = wx_gauge_create(form_window, wxID_ANY(), 100, -1, -1, -1, -1, 0)
        // The kwxFortran factory takes the range after the id (wx_gauge.f90:20).
        code.NodeName().Str(" = wx_gauge_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma().as_string(prop_range);
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // level_gauge = wxGauge(frame, KwxFFI.ID_ANY(), 100, -1, -1, -1, -1, 0)
        // The kwxJulia factory takes the range after the id (wxgauge_gen.jl:3).
        code.AddAuto().NodeName().Str(" = wxGauge(").Str(GetJuliaParentRef(code.node())).Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma().as_string(prop_range);
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local levelGauge = wx_classes.wxGauge.Create(frame, wx.ID_ANY, 100, -1, -1, -1, -1, 0)
        // The kwxLuaJIT factory takes the range after the id (wxgauge_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxGauge.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma().as_string(prop_range);
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // levelGauge := wx.NewGauge(state.frame.Ptr(), wx.ID_ANY, 100, -1, -1, -1, -1, 0)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxGauge"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        code.Comma().as_string(prop_range);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let level_gauge = Gauge::new(&frame, 100);
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxGauge")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Comma().as_string(prop_range).EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const levelGauge = createWxGauge(frame.ptr, ID_ANY, 100, -1, -1, -1, -1, 0)!
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxGauge"))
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
        code.Str(", ").as_string(prop_range);
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().as_string(prop_range);
    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool GaugeGenerator::SettingsCode(Code& code)
{
    if (code.is_fortran())
    {
        // call wx_gauge_set_value(level_gauge, 25) -- receiver first (wx_gauge.f90:52).
        code.Str("call wx_gauge_set_value(")
            .NodeName()
            .Comma()
            .as_string(prop_position)
            .EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // set_value!(level_gauge, 25) -- receiver first, void call carries `!` (wxgauge_gen.jl:28).
        code.Str("set_value!(").NodeName().Comma().as_string(prop_position).EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // levelGauge:SetValue(25) -- receiver first (wxgauge_gen.lua:40).
        code.NodeName().Function("SetValue(").as_string(prop_position).EndFunction();
        return true;
    }

    // kwxRust's Gauge::set_value takes the position (gauge.rs:77); Code::Function() reshapes the
    // member name to snake_case. Every other language spells SetValue.
    code.NodeName().Function("SetValue(").as_string(prop_position).EndFunction();

    return true;
}

bool GaugeGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                 std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/gauge.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

int GaugeGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxGauge");

    ADD_ITEM_PROP(prop_range, "range")
    ADD_ITEM_PROP(prop_position, "value")

    GenXrcStylePosSize(node, item, prop_orientation);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void GaugeGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxGauge");
}
