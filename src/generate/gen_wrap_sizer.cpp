/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxWrapSizer generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <wx/sizer.h>
#include <wx/wrapsizer.h>

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "mockup_parent.h"  // Top-level MockUp Parent window
#include "node.h"           // Node class

#include "pugixml.hpp"  // xml read/write/create/process

#include "gen_wrap_sizer.h"

wxObject* WrapSizerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* sizer = new wxWrapSizer(node->as_int(prop_orientation), node->as_int(prop_flags));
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

void WrapSizerGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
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

// ConstructionCode() reads the orientation and the wrap flags. The constructor is the class
// factory, not `Class(...)`: kwxFortran `wx_wrap_sizer_create(orient, flags)`, kwxGO
// `wx.NewWrapSizer(orient, flags)`, kwxRust `WrapSizer::new(orient, flags)`, kwxLuaJIT
// `wx_classes.wxWrapSizer.Create(...)`, kwxTypeScript `createWxWrapSizer(...)!` and kwxJulia
// `wxWrapSizer(orient, flags)` -- each requires exactly (orientation, flags).
//
// Both arguments go through GetFfiFlagExpression(): Code::Add() spells a Fortran constant
// `wx_HORIZONTAL` (the class-prefix form), which the wrapper does not declare — it publishes
// `wxHORIZONTAL()` and the wrap flag functions (kwxffi_global.f90:8236/6578/13058).
bool WrapSizerGenerator::ConstructionCode(Code& code)
{
    if (code.is_ffi())
    {
        GenFfiSizerCtorHead(code);
        code.Str(GetFfiFlagExpression(code, code.node()->as_string(prop_orientation))).Comma();
        if (code.HasValue(prop_wrap_flags))
        {
            code.Str(GetFfiFlagExpression(code, code.node()->as_string(prop_wrap_flags)));
        }
        else
        {
            code.Str("0");
        }
        GenFfiSizerCtorTail(code);

        const wxSize min_size = code.node()->as_wxSize(prop_minimum_size);
        if (min_size.GetX() != -1 || min_size.GetY() != -1)
        {
            GenFfiSizerSetMinSize(code, min_size);
        }
        return true;
    }

    code.AddAuto().NodeName().CreateClass().as_string(prop_orientation).Comma();
    if (code.HasValue(prop_wrap_flags))
    {
        code.as_string(prop_wrap_flags);
    }
    else
    {
        code += "0";
    }
    code.EndFunction();

    if (code.HasValue(prop_minimum_size))
    {
        code.Eol().NodeName().Function("SetMinSize(").WxSize(prop_minimum_size).EndFunction();
    }

    return true;
}

bool WrapSizerGenerator::AfterChildrenCode(Code& code)
{
    if (code.is_ffi())
    {
        if (code.IsTrue(prop_hide_children))
        {
            GenFfiSizerShowItems(code, false);
        }
        GenFfiSizerAttachToParent(code);
        return true;
    }

    if (code.IsTrue(prop_hide_children))
    {
        code.NodeName().Function("ShowItems(").False().EndFunction();
    }

    const Node* parent = code.node()->get_Parent();
    if (!parent->is_Sizer() && !parent->is_Gen(gen_wxDialog) && !parent->is_Gen(gen_PanelForm) &&
        !parent->is_Gen(gen_wxPopupTransientWindow))
    {
        code.NewLine(true);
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

bool WrapSizerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/wrapsizer.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_sizer.cpp
// ../../../wxWidgets/src/xrc/xh_sizer.cpp
// See Handle_wxWrapSizer()

int WrapSizerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t /* xrc_flags */)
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

    item.append_attribute("class").set_value("wxWrapSizer");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));
    item.append_child("orient").text().set(node->as_string(prop_orientation));

    ADD_ITEM_PROP(prop_wrap_flags, "flag")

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

void WrapSizerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSizerXmlHandler");
}
