//////////////////////////////////////////////////////////////////////////
// Purpose:   wxSlider generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/propgrid/propgrid.h>  // wxPropertyGrid
#include <wx/slider.h>             // wxSlider interface

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // GetGoParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_slider.h"

wxObject* SliderGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxSlider(wxStaticCast(parent, wxWindow), wxID_ANY, node->as_int(prop_value),
                     node->as_int(prop_minValue), node->as_int(prop_maxValue),
                     DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    widget->SetValue(node->as_int(prop_position));
    if (node->as_int(prop_line_size) > 0)
    {
        widget->SetLineSize(node->as_int(prop_line_size));
    }
    if (node->as_int(prop_page_size) > 0)
    {
        widget->SetPageSize(node->as_int(prop_page_size));
    }
#if defined(_WIN32)
    if (node->as_int(prop_tick_frequency) > 0)
    {
        widget->SetTickFreq(node->as_int(prop_tick_frequency));
    }
    if (node->as_int(prop_thumb_length) > 0)
    {
        widget->SetThumbLength(node->as_int(prop_thumb_length));
    }
    if (node->as_int(prop_sel_start) >= 0 && node->as_int(prop_sel_end) >= 0)
    {
        widget->SetSelection(node->as_int(prop_sel_start), node->as_int(prop_sel_end));
    }
#endif  // _WIN32

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool SliderGenerator::OnPropertyChange(wxObject* widget, Node* /* node */, NodeProperty* prop)
{
    if (prop->isProp(prop_position))
    {
        wxStaticCast(widget, wxSlider)->SetValue(prop->as_int());
        return true;
    }

    return false;
}

bool SliderGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // level_slider = wx_slider_create(form_window, wxID_ANY(), 50, 0, 100, -1, -1, -1, -1,
        //     int(0, kind=c_long)) -- the factory takes init/minVal/maxVal after the id and its
        // style dummy is integer(c_long) (wx_slider.f90:61).
        code.NodeName().Str(" = wx_slider_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma()
            .as_string(prop_position)
            .Comma()
            .as_string(prop_minValue)
            .Comma()
            .as_string(prop_maxValue);
        GenFortranWindowPosSizeStyleArgs(code, "0", true);
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // level_slider = wxSlider(frame, KwxFFI.ID_ANY(), 50, 0, 100, -1, -1, -1, -1, 0)
        // The kwxJulia factory takes init/minVal/maxVal after the id (wxslider_gen.jl:3).
        code.AddAuto().NodeName().Str(" = wxSlider(").Str(GetJuliaParentRef(code.node())).Comma();
        code.Str(GetJuliaIdExpression(code.node()))
            .Comma()
            .as_string(prop_position)
            .Comma()
            .as_string(prop_minValue)
            .Comma()
            .as_string(prop_maxValue);
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local levelSlider = wx_classes.wxSlider.Create(frame, wx.ID_ANY, 50, 0, 100, -1, -1,
        //     -1, -1, 0) -- the kwxLuaJIT factory takes init/minVal/maxVal after the id
        // (wxslider_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxSlider.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node()))
            .Comma()
            .as_string(prop_position)
            .Comma()
            .as_string(prop_minValue)
            .Comma()
            .as_string(prop_maxValue);
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // levelSlider := wx.NewSlider(state.frame.Ptr(), wx.ID_ANY, 50, 0, 100, -1, -1, -1, -1, 0)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxSlider"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        code.Comma()
            .as_string(prop_position)
            .Comma()
            .as_string(prop_minValue)
            .Comma()
            .as_string(prop_maxValue);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let level_slider = Slider::new(&frame, 50, 0, 100);
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxSlider")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Comma();
        code.as_string(prop_position)
            .Comma()
            .as_string(prop_minValue)
            .Comma()
            .as_string(prop_maxValue)
            .EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const levelSlider = createWxSlider(frame.ptr, ID_ANY, 50, 0, 100, -1, -1, -1, -1,
        //     BigInt(0))!
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxSlider"))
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
        code.Str(", ")
            .as_string(prop_position)
            .Str(", ")
            .as_string(prop_minValue)
            .Str(", ")
            .as_string(prop_maxValue);
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", true);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma();
    code.as_string(prop_position).Comma().as_string(prop_minValue).Comma().as_string(prop_maxValue);
    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool SliderGenerator::SettingsCode(Code& code)
{
    if (code.is_fortran())
    {
        // Each kwxFortran setter is a subroutine taking the receiver first:
        // call wx_slider_set_value(level_slider, 50) and friends (wx_slider.f90:131-175).
        code.Str("call wx_slider_set_value(")
            .NodeName()
            .Comma()
            .as_string(prop_position)
            .EndFunction();

        const Node* node = code.node();
        if (node->as_int(prop_sel_start) >= 0 && node->as_int(prop_sel_end) >= 0)
        {
            code.Eol(eol_if_empty)
                .Str("call wx_slider_set_selection(")
                .NodeName()
                .Comma()
                .as_string(prop_sel_start)
                .Comma()
                .as_string(prop_sel_end)
                .EndFunction();
        }
        if (node->as_int(prop_line_size) > 0)
        {
            code.Eol(eol_if_empty)
                .Str("call wx_slider_set_line_size(")
                .NodeName()
                .Comma()
                .as_string(prop_line_size)
                .EndFunction();
        }
        if (node->as_int(prop_page_size) > 0)
        {
            code.Eol(eol_if_empty)
                .Str("call wx_slider_set_page_size(")
                .NodeName()
                .Comma()
                .as_string(prop_page_size)
                .EndFunction();
        }
        if (node->as_int(prop_tick_frequency) > 0)
        {
            code.Eol(eol_if_empty)
                .Str("call wx_slider_set_tick_freq(")
                .NodeName()
                .Comma()
                .as_string(prop_tick_frequency)
                .EndFunction();
        }
        if (node->as_int(prop_thumb_length) > 0)
        {
            code.Eol(eol_if_empty)
                .Str("call wx_slider_set_thumb_length(")
                .NodeName()
                .Comma()
                .as_string(prop_thumb_length)
                .EndFunction();
        }
        return true;
    }

    if (code.is_julia())
    {
        // set_value!(level_slider, 50) -- receiver first, void call carries `!`
        // (wxslider_gen.jl:123).
        code.Str("set_value!(").NodeName().Comma().as_string(prop_position).EndFunction();
    }
    else
    {
        // kwxLuaJIT and every other wrapper spell the member SetValue, invoked with its own
        // operator: levelSlider:SetValue(50) (wxslider_gen.lua:108).
        code.NodeName().Function("SetValue(").as_string(prop_position).EndFunction();
    }

    Node* node = code.node();
    if (node->as_int(prop_sel_start) >= 0 && node->as_int(prop_sel_end) >= 0)
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetSelection(")
            .as_string(prop_sel_start)
            .Comma()
            .as_string(prop_sel_end)
            .EndFunction();
    }
    if (node->as_int(prop_line_size) > 0)
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetLineSize(")
            .as_string(prop_line_size)
            .EndFunction();
    }
    if (node->as_int(prop_page_size) > 0)
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetPageSize(")
            .as_string(prop_page_size)
            .EndFunction();
    }
    if (node->as_int(prop_tick_frequency) > 0)
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetTickFreq(")
            .as_string(prop_tick_frequency)
            .EndFunction();
    }
    if (node->as_int(prop_thumb_length) > 0)
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetThumbLength(")
            .as_string(prop_thumb_length)
            .EndFunction();
    }

    return true;
}

bool SliderGenerator::AllowPropertyChange(wxPropertyGridEvent* event, NodeProperty* prop,
                                          Node* node)
{
    if (prop->isProp(prop_minValue))
    {
        auto newValue = event->GetValue();
        if (newValue.GetInteger() > node->as_int(prop_maxValue))
        {
            event->SetValidationFailureMessage("Slider minimum must be less than the maximum.");
            event->Veto();
            return false;
        }
        return true;
    }

    if (prop->isProp(prop_maxValue))
    {
        auto newValue = event->GetValue();
        if (newValue.GetInteger() < node->as_int(prop_minValue))
        {
            event->SetValidationFailureMessage("Slider maximum must be greater than the minimum.");
            event->Veto();
            return false;
        }
        return true;
    }

    return BaseGenerator::AllowPropertyChange(event, prop, node);
}

bool SliderGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                  std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/slider.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

int SliderGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxSlider");

    ADD_ITEM_PROP(prop_position, "value")
    ADD_ITEM_PROP(prop_minValue, "min")
    ADD_ITEM_PROP(prop_maxValue, "max")
    ADD_ITEM_PROP(prop_tick_frequency, "tickfreq")
    ADD_ITEM_PROP(prop_page_size, "pagesize")
    ADD_ITEM_PROP(prop_line_size, "linesize")
    ADD_ITEM_PROP(prop_thumb_length, "thumb")

    if (node->as_int(prop_sel_start) >= 0 && node->as_int(prop_sel_end) >= 0)
    {
        ADD_ITEM_PROP(prop_sel_start, "selmin")
        ADD_ITEM_PROP(prop_sel_end, "selmax")
    }

    GenXrcStylePosSize(node, item, prop_orientation);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void SliderGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSliderXmlHandler");
}
