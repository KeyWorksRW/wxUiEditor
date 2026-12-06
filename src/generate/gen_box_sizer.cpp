/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxBoxSizer generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <wx/sizer.h>

#include <array>  // std::to_array

#include "ffi_names.h"      // GetGoFormReceiver
#include "gen_common.h"     // Common component functions
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "mockup_parent.h"  // Top-level MockUp Parent window
#include "node.h"           // Node class

#include "pugixml.hpp"  // xml read/write/create/process

#include "gen_box_sizer.h"

wxObject* BoxSizerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* sizer = new wxBoxSizer(node->as_int(prop_orientation));
    sizer->SetMinSize(node->as_wxSize(prop_minimum_size));
    if (auto* dialog = wxDynamicCast(parent, wxDialog); dialog)
    {
        if (!dialog->GetSizer())
        {
            dialog->SetSizer(sizer);
        }
    }
    return sizer;
}

void BoxSizerGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                      bool /* is_preview */)
{
    if (node->as_bool(prop_hide_children))
    {
        if (auto* sizer = wxStaticCast(wxobject, wxSizer); sizer)
        {
            sizer->ShowItems(getMockup()->IsShowingHidden());
        }
    }
}

bool BoxSizerGenerator::ConstructionCode(Code& code)
{
    if (code.is_julia())
    {
        // delta_sizer = wxBoxSizer(KwxFFI.VERTICAL()) -- the kwxJulia factory takes the orientation
        // (wxboxsizer_gen.jl:3), which is a zero-argument KwxFFI constant function.
        code.AddAuto().NodeName().Str(" = wxBoxSizer(");
        code.Str(GetJuliaFlagExpression(code.node(), code.node()->as_string(prop_orientation)));
        code.EndFunction();

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            // set_min_size!(sizer, width, height) -- receiver first (wxsizer_gen.jl:236).
            code.Eol()
                .Str("set_min_size!(")
                .NodeName()
                .Comma()
                .itoa(min_size.GetX())
                .Comma()
                .itoa(min_size.GetY())
                .EndFunction();
        }
        return true;
    }

    if (code.is_fortran())
    {
        // delta_sizer = wx_box_sizer_create(wxVERTICAL()) -- the kwxFortran factory takes the
        // orientation (wx_box_sizer.f90:47), a zero-argument constant function.
        code.NodeName()
            .Str(" = wx_box_sizer_create(")
            .Str(GetFortranFlagExpression(code, code.node()->as_string(prop_orientation)))
            .EndFunction();

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            // call wx_sizer_set_min_size(sizer, width, height) takes the receiver first
            // (wx_sizer.f90:402).
            code.Eol()
                .Str("call wx_sizer_set_min_size(")
                .NodeName()
                .Comma()
                .itoa(min_size.GetX())
                .Comma()
                .itoa(min_size.GetY())
                .EndFunction();
        }
        return true;
    }

    if (code.is_rust())
    {
        // let delta_sizer = BoxSizer::new(constants::VERTICAL());
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxBoxSizer")).Str("::new(");
        code.Str(GetRustFlagExpression(code.node(), code.node()->as_string(prop_orientation)));
        code.Str(")").Str(code.get_traits().stmt_end);

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            code.Eol()
                .NodeName()
                .Str(".set_min_size(wx::support::Size { width: ")
                .itoa(min_size.GetX())
                .Str(", height: ")
                .itoa(min_size.GetY())
                .Str(" })")
                .Str(code.get_traits().stmt_end);
        }
        return true;
    }

    if (code.is_luajit())
    {
        // local deltaSizer = wx_classes.wxBoxSizer.Create(wx.VERTICAL) -- the kwxLuaJIT factory
        // takes the orientation (wxboxsizer_gen.lua:22).
        code.Str("local ")
            .NodeName()
            .Str(" = wx_classes.wxBoxSizer.Create(")
            .Str(GetLuaJITFlagExpression(code.node(), code.node()->as_string(prop_orientation)))
            .EndFunction();

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            // Sizer:SetMinSize(width, height) -- receiver first (wxsizer_gen.lua:177).
            code.Eol()
                .NodeName()
                .Function("SetMinSize(")
                .itoa(min_size.GetX())
                .Comma()
                .itoa(min_size.GetY())
                .EndFunction();
        }
        return true;
    }

    if (code.is_typescript())
    {
        // const deltaSizer = createWxBoxSizer(VERTICAL)!
        code.Str("const ").NodeName();
        code.Str(" = ").Str(GetTypeScriptFactoryName("wxBoxSizer")).Str("(");
        code.Add(prop_orientation).Str(")!").Str(code.get_traits().stmt_end);

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            code.Eol()
                .NodeName()
                .Str(".SetMinSize(")
                .itoa(min_size.GetX())
                .Comma()
                .itoa(min_size.GetY())
                .EndFunction();
        }
        return true;
    }

    code.AddAuto().NodeName().CreateClass().Add(prop_orientation).EndFunction();

    const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
    if (min_size.GetX() != -1 || min_size.GetY() != -1)
    {
        code.Eol().NodeName().Function("SetMinSize(") << min_size.GetX() << ", " << min_size.GetY();
        code.EndFunction();
    }

    return true;
}

// ConstructionCode() reads the orientation (and the framework-handled minimum_size);
// AfterChildrenCode() reads hide_children to emit ShowItems(false).
auto BoxSizerGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_orientation,
        prop_hide_children,
    });
    return handled;
}

bool BoxSizerGenerator::AfterChildrenCode(Code& code)
{
    if (code.IsTrue(prop_hide_children))
    {
        code.NodeName().Function("ShowItems(").False().EndFunction();
    }

    const Node* parent = code.node()->get_Parent();
    if (!parent->is_Sizer() && !parent->is_Gen(gen_wxDialog) && !parent->is_Gen(gen_PanelForm) &&
        !parent->is_Gen(gen_wxPopupTransientWindow))
    {
        code.Eol(eol_if_empty);

        // The parent node is not a sizer -- which is expected if this is the parent sizer
        // underneath a form or wxPanel.

        if (code.is_typescript())
        {
            // kwxTypeScript attaches the form's sizer with Window.SetSizer(sizer, deleteOld).
            code.Str(GetTypeScriptFormVar(code.node()->get_Form()))
                .Str(".SetSizer(")
                .NodeName()
                .Str(".ptr, true")
                .EndFunction();
            return true;
        }

        if (code.is_go())
        {
            // kwxGO attaches the form's sizer with Window.SetSizer(sizer, deleteOld).
            code.Str(GetGoFormReceiver(code.node()->get_Form()))
                .Str(".SetSizer(")
                .NodeName()
                .Str(".Ptr(), true")
                .EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            // kwxLuaJIT attaches the form's sizer with Window:SetSizer(sizer, deleteOld) or
            // Window:SetSizerAndFit(sizer, deleteOld) (wxwindow_gen.lua:1207/1211). The receiver
            // is the generated form local; the wrapper unwraps the sizer itself.
            code.Str(GetLuaJITFormVar(code.node()->get_Form()));
            if (parent->as_wxSize(prop_size) == wxDefaultSize &&
                (!parent->is_Type(type_frame_form) || !parent->HasProp(prop_set_sizer_and_fit) ||
                 parent->as_bool(prop_set_sizer_and_fit)))
            {
                code.Function("SetSizerAndFit(");
            }
            else
            {
                code.Function("SetSizer(");
            }
            code.NodeName().Str(", true").EndFunction();
            return true;
        }

        if (code.is_julia())
        {
            // kwxJulia attaches the form's sizer with set_sizer_and_fit!(form, sizer, true) or
            // set_sizer!(form, sizer, true) (wxwindow_gen.jl:1644, wxwindow_gen.jl:1637).
            code.Str("set_sizer");
            if (parent->as_wxSize(prop_size) == wxDefaultSize &&
                (!parent->is_Type(type_frame_form) || !parent->HasProp(prop_set_sizer_and_fit) ||
                 parent->as_bool(prop_set_sizer_and_fit)))
            {
                code.Str("_and_fit!(");
            }
            else
            {
                code.Str("!(");
            }
            code.Str(GetJuliaFormVar(code.node()->get_Form()))
                .Comma()
                .NodeName()
                .Str(", true")
                .EndFunction();
            return true;
        }

        if (code.is_fortran())
        {
            // kwxFortran attaches the form's sizer with either
            // `call wx_window_set_sizer_and_fit(form_window, sizer, .true.)` or
            // `call wx_window_set_sizer(form_window, sizer, .true.)` (wx_window.f90:2348,
            // wx_window.f90:2355).
            code.Str("call wx_window_set_sizer");
            if (parent->as_wxSize(prop_size) == wxDefaultSize &&
                (!parent->is_Type(type_frame_form) || !parent->HasProp(prop_set_sizer_and_fit) ||
                 parent->as_bool(prop_set_sizer_and_fit)))
            {
                code.Str("_and_fit(");
            }
            else
            {
                code.Str("(");
            }
            code.Str(GetFortranFormVar(code.node()->get_Form()))
                .Comma()
                .NodeName()
                .Str(", .true.")
                .EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            // kwxRust attaches the form's sizer with Window::set_sizer(&sizer, delete_old)
            // (window.rs:1548).
            code.Str(GetRustFormVar(code.node()->get_Form()))
                .Str(".set_sizer(&")
                .NodeName()
                .Str(", true)")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        if (parent->is_Gen(gen_wxRibbonPanel))
        {
            code.ParentName().Function("SetSizerAndFit(").NodeName().EndFunction();
        }
        else
        {
            if (get_ParentName(code.node(), code.get_language()) != "this")
            {
                if (parent->is_Gen(gen_wxScrolledWindow) || parent->is_Gen(gen_wxScrolledCanvas))
                {
                    // A wxScrolled window must keep the size the layout gives it. The sizer
                    // sets the virtual size and FitInside() updates the scrollbars.
                    code.ValidParentName().Function("SetSizer(");
                    code.NodeName().EndFunction();
                    code.Eol().ValidParentName().Function("FitInside(").EndFunction();
                }
                else
                {
                    code.ValidParentName().Function("SetSizerAndFit(");
                    code.NodeName().EndFunction();
                }
            }
            else
            {
                if (parent->as_wxSize(prop_size) == wxDefaultSize &&
                    (!parent->is_Type(type_frame_form) ||
                     !parent->HasProp(prop_set_sizer_and_fit) ||
                     parent->as_bool(prop_set_sizer_and_fit)))
                {
                    code.FormFunction("SetSizerAndFit(");
                }
                else  // Size specified, or set_sizer_and_fit is false
                {
                    code.FormFunction("SetSizer(");
                }
                code.NodeName().EndFunction();
            }
        }
    }

    return true;
}

bool BoxSizerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/sizer.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_sizer.cpp
// ../../../wxWidgets/src/xrc/xh_sizer.cpp

int BoxSizerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t /* xrc_flags */)
{
    pugi::xml_node item;
    int result = BaseGenerator::xrc_sizer_item_created;

    if (node->get_Parent()->is_Sizer())
    {
        GenXrcSizerItem(node, object);
        item = object.append_child("object");
    }
    else
    {
        item = object;
        result = BaseGenerator::xrc_updated;
    }

    item.append_attribute("class").set_value("wxBoxSizer");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));
    item.append_child("orient").text().set(node->as_string(prop_orientation));

    ADD_ITEM_BOOL(prop_hide_children, "hideitems");

    if (node->HasValue(prop_minimum_size))
    {
        item.append_child("minsize").text().set(node->as_string(prop_minimum_size));
    }
    else if (node->get_Parent()->is_Form() && node->get_Parent()->HasValue(prop_minimum_size))
    {
        // In wxWidgets 3.2.x, minsize can only be used for sizers, and wxSplitterWindow. That's
        // a problem for forms which often can specify their own minimum size. The workaround is to
        // set the minimum size of the parent sizer that we create for most forms.

        item.append_child("minsize").text().set(node->get_Parent()->as_string(prop_minimum_size));
    }
    return result;
}

void BoxSizerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSizerXmlHandler");
}
