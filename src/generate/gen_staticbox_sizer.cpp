/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxStaticBoxSizer generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <wx/sizer.h>
#include <wx/statbox.h>

#include "gen_staticbox_sizer.h"

#include "ffi_names.h"      // FfiLocalName, GetTypeScriptFormVar, GetTypeScriptParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "mockup_parent.h"  // Top-level MockUp Parent window
#include "node.h"           // Node class
#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "pugixml.hpp"  // xml read/write/create/process

wxObject* StaticBoxSizerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* sizer =
        new wxStaticBoxSizer(node->as_int(prop_orientation), wxStaticCast(parent, wxWindow),
                             node->as_wxString(prop_label));
    if (auto* dialog = wxDynamicCast(parent, wxDialog); dialog)
    {
        if (!dialog->GetSizer())
        {
            dialog->SetSizer(sizer);
        }
    }

    const wxSize min_size = node->as_wxSize(prop_minimum_size);
    if (min_size.x != -1 || min_size.y != -1)
    {
        sizer->SetMinSize(min_size);
    }

    if (node->as_bool(prop_hidden))
    {
        sizer->GetStaticBox()->Show(getMockup()->IsShowingHidden());
    }

    return sizer;
}

bool StaticBoxSizerGenerator::ConstructionCode(Code& code)
{
    const Node* node = code.node();

    if (code.is_typescript())
    {
        // createWxStaticBoxSizer takes the wxStaticBox handle (wxStaticBoxSizer_gen.ts:48), so
        // the box is created first and parented to the same window the sizer would have used.
        // The generated box local is `<sizer>_box`, which GetTypeScriptParentRef() returns for
        // the sizer's child controls.
        const std::string sizer_name = FfiLocalName(node, GenLang::typescript);
        const std::string box_name = sizer_name + "_box";
        code.Str("const ")
            .Str(box_name)
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxStaticBox"))
            .Str("(")
            .Str(GetTypeScriptParentRef(code.node()))
            .Comma()
            .Add("wxID_ANY")
            .Str(", createWxString(")
            .QuotedString(prop_label)
            .Str(").ptr, -1, -1, -1, -1, 0)!")
            .Str(code.get_traits().stmt_end);
        code.Eol()
            .Str("const ")
            .Str(sizer_name)
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxStaticBoxSizer"))
            .Str("(")
            .Str(box_name)
            .Str(".ptr, ")
            .Add(prop_orientation)
            .Str(")!")
            .Str(code.get_traits().stmt_end);
        if (code.HasValue(prop_minimum_size))
        {
            const wxSize min_size = node->as_wxSize(prop_minimum_size);
            code.Eol()
                .Str(sizer_name)
                .Str(".SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        return true;
    }

    if (code.is_rust())
    {
        // StaticBoxSizer::new takes the wxStaticBox handle (src/static_box_sizer.rs:65), so the box
        // is created first and parented to the same window the sizer would have used. The box local
        // is `<sizer>_box`, which GetRustParentRef() returns for the sizer's child controls.
        const std::string sizer_name = FfiLocalName(node, GenLang::rust);
        const std::string box_name = sizer_name + "_box";
        code.Str("let ")
            .Str(box_name)
            .Str(" = ")
            .Str(GetRustFactoryName("wxStaticBox"))
            .Str("::new_full(")
            .Str(GetRustParentRef(code.node()))
            .Comma()
            .Str(code.FfiConstant("ID_ANY"))
            .Comma()
            .QuotedString(prop_label)
            .Str(", wx::support::Rect::default(), 0)")
            .Str(code.get_traits().stmt_end);
        code.Eol()
            .Str("let ")
            .Str(sizer_name)
            .Str(" = ")
            .Str(GetRustFactoryName("wxStaticBoxSizer"))
            .Str("::new(&")
            .Str(box_name)
            .Str(", ")
            .Str(GetRustFlagExpression(code.node(), node->as_string(prop_orientation)))
            .Str(")")
            .Str(code.get_traits().stmt_end);
        if (code.HasValue(prop_minimum_size))
        {
            const wxSize min_size = node->as_wxSize(prop_minimum_size);
            code.Eol()
                .Str(sizer_name)
                .Str(".set_min_size(wx::support::Size { width: ")
                .itoa(min_size.x)
                .Str(", height: ")
                .itoa(min_size.y)
                .Str(" })")
                .Str(code.get_traits().stmt_end);
        }
        return true;
    }

    wxue::string parent_name(code.get_traits().self_reference);
    if (!node->get_Parent()->is_Form())
    {
        Node* parent = node->get_Parent();
        while (parent)
        {
            if (parent->is_Container())
            {
                // Code::NodeName() is the most accurate way to get the name that is
                // correct for all languages.
                Code name(parent, code.get_language());
                parent_name = name.NodeName();
                break;
            }
            if (parent->is_Gen(gen_wxStaticBoxSizer) ||
                parent->is_Gen(gen_StaticCheckboxBoxSizer) ||
                parent->is_Gen(gen_StaticRadioBtnBoxSizer))
            {
                parent_name = FfiLocalName(parent, code.get_language());
                if (code.is_cpp())
                {
                    parent_name << "->GetStaticBox()";
                }
                else if (code.is_python())
                {
                    parent_name << ".GetStaticBox()";
                }
                else if (code.is_ruby())
                {
                    parent_name << ".get_static_box";
                }
                break;
            }
            parent = parent->get_Parent();
        }
        if (parent)
        {
            if (code.is_python() && !parent->is_Local())
            {
                parent_name = "self." + parent_name;
            }
            else if (code.is_ruby() && !parent->is_Local())
            {
                parent_name = "@" + parent_name;
            }
        }
    }
    code.AddAuto().NodeName().CreateClass();
    code.Add(prop_orientation).Comma().Str(parent_name);
    if (const auto& label = node->as_string(prop_label); !label.empty())
    {
        code.Comma().QuotedString(label);
    }

    code.EndFunction();

    if (code.HasValue(prop_minimum_size))
    {
        code.Eol().NodeName().Function("SetMinSize(").WxSize(prop_minimum_size).EndFunction();
    }

    return true;
}

bool StaticBoxSizerGenerator::SettingsCode(Code& code)
{
    if (code.is_typescript())
    {
        const std::string box_name = FfiLocalName(code.node(), GenLang::typescript) + "_box";
        if (code.IsTrue(prop_disabled))
        {
            code.Eol().Str(box_name).Str(".Enable(false)").Str(code.get_traits().stmt_end);
        }
        if (code.IsTrue(prop_hidden))
        {
            code.Eol().Str(box_name).Str(".Show(false)").Str(code.get_traits().stmt_end);
        }
        return true;
    }

    if (code.is_rust())
    {
        // The disabled/hidden flags target the static box the generator created beside the sizer.
        // Window::enable(bool) -> bool and Window::hide() -> bool both exist (src/window.rs:1058,
        // :1353); `let _ =` discards the bool the wrapper returns.
        const std::string box_name = FfiLocalName(code.node(), GenLang::rust) + "_box";
        if (code.IsTrue(prop_disabled))
        {
            code.Eol()
                .Str("let _ = ")
                .Str(box_name)
                .Str(".enable(false)")
                .Str(code.get_traits().stmt_end);
        }
        if (code.IsTrue(prop_hidden))
        {
            code.Eol()
                .Str("let _ = ")
                .Str(box_name)
                .Str(".hide()")
                .Str(code.get_traits().stmt_end);
        }
        return true;
    }

    if (code.IsTrue(prop_disabled))
    {
        code.NodeName().Function("GetStaticBox()->Enable(").False().EndFunction();
    }

    if (code.IsTrue(prop_hidden))
    {
        code.NodeName().Function("GetStaticBox()").Function("Show(").False().EndFunction();
    }

    return true;
}

bool StaticBoxSizerGenerator::AfterChildrenCode(Code& code)
{
    const Node* parent = code.node()->get_Parent();
    if (!parent->is_Sizer() && !parent->is_Gen(gen_wxDialog) && !parent->is_Gen(gen_PanelForm) &&
        !parent->is_Gen(gen_wxPopupTransientWindow))
    {
        code.NewLine(true);
        if (parent->is_Gen(gen_wxRibbonPanel))
        {
            code.ParentName().Function("SetSizerAndFit(").NodeName().EndFunction();
        }
        else if (code.is_typescript())
        {
            // Attach through the wrapper Window.SetSizer/SetSizerAndFit(sizer, deleteOld).
            const std::string owner = get_ParentName(code.node(), code.get_language()) == "this" ?
                                          GetTypeScriptFormVar(code.node()->get_Form()) :
                                          FfiLocalName(parent, GenLang::typescript);
            const bool use_fit =
                parent->as_wxSize(prop_size) == wxDefaultSize &&
                (!parent->is_Type(type_frame_form) || !parent->HasProp(prop_set_sizer_and_fit) ||
                 parent->as_bool(prop_set_sizer_and_fit));
            code.Eol()
                .Str(owner)
                .Str(use_fit ? ".SetSizerAndFit(" : ".SetSizer(")
                .NodeName()
                .Str(".ptr, true")
                .EndFunction();
        }
        else if (code.is_rust())
        {
            // Attach through Window::set_sizer/set_sizer_and_fit(&impl WxSizer, delete_old)
            // (src/window.rs:1548/1552). The owner is the generated parent local; a form-level
            // parent is the form's own receiver (GetRustFormVar).
            const std::string owner = get_ParentName(code.node(), code.get_language()) == "this" ?
                                          GetRustFormVar(code.node()->get_Form()) :
                                          FfiLocalName(parent, GenLang::rust);
            const bool use_fit =
                parent->as_wxSize(prop_size) == wxDefaultSize &&
                (!parent->is_Type(type_frame_form) || !parent->HasProp(prop_set_sizer_and_fit) ||
                 parent->as_bool(prop_set_sizer_and_fit));
            code.Eol()
                .Str(owner)
                .Str(use_fit ? ".set_sizer_and_fit(" : ".set_sizer(")
                .Str("&")
                .NodeName()
                .Str(", true")
                .Str(code.get_traits().stmt_end);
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

bool StaticBoxSizerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/sizer.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/statbox.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_sizer.cpp
// ../../../wxWidgets/src/xrc/xh_sizer.cpp
// See Handle_wxStaticBoxSizer()

int StaticBoxSizerGenerator::GenXrcObject(Node* node, pugi::xml_node& object,
                                          size_t /* xrc_flags */)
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

    item.append_attribute("class").set_value("wxStaticBoxSizer");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));
    // item.append_child("orient").text().set(node->as_string(prop_orientation));
    // if (node->HasValue(prop_minimum_size))
    // {
    // item.append_child("minsize").text().set(node->as_string(prop_minimum_size));
    // }

    ADD_ITEM_PROP(prop_orientation, "orient")
    ADD_ITEM_PROP(prop_minimum_size, "minsize")
    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_hide_children, "hideitems");

    return result;
}

void StaticBoxSizerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSizerXmlHandler");
}
