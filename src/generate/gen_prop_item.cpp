/////////////////////////////////////////////////////////////////////////////
// Purpose:   PropertyGridItem (propGridItem) generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "utils.h"          // Utility functions that work with properties

#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "gen_prop_item.h"

bool PropertyGridItemGenerator::ConstructionCode(Code& code)
{
    // A propGridItem whose type is "Category" is the same operation as a propGridCategory node,
    // and every other type creates a wx<Type>Property -- both append to the owning wxPropertyGrid.
    // GenFfiPropertyGridAppend() spells the per-language create + append; without it Go reported
    // `too many arguments in conversion to wx.StringProperty` and TypeScript
    // `Cannot find name 'StringProperty'`.
    if (code.is_ffi())
    {
        std::string property_class("wx");
        if (code.view(prop_type) == "Category")
        {
            property_class += "PropertyCategory";
        }
        else
        {
            property_class += code.node()->as_string(prop_type);
            property_class += "Property";
        }
        GenFfiPropertyGridAppend(code, property_class);
        return true;
    }

    auto* parent = code.node()->get_Parent();
    if (parent->is_Gen(gen_propGridCategory))
    {
        parent = parent->get_Parent();
    }

    code.AddAuto().NodeName().Assign().NodeName(parent);
    // .Function("Append(new wx").PropAs(prop_type).Str("Property(");

    if (code.view(prop_type) == "Category")
    {
        code.Function("Append(").AddIfCpp("new ");
        if (code.is_python())
        {
            // wxPython exposes the property-grid classes only in the wx.propgrid submodule.
            code.Str("wx.propgrid.PropertyCategory");
        }
        else
        {
            code.Add("wxPropertyCategory");
        }
        code.AddIfRuby(".new").Str("(");
        code.QuotedString(prop_label).Comma().QuotedString(prop_label).Str(")").EndFunction();
    }
    else
    {
        wxue::string name(code.is_python() ? "wx.propgrid." : "wx");
        name << code.node()->as_string(prop_type) << "Property";
        code.Function("Append(").AddIfCpp("new ");
        if (code.is_python())
        {
            // The wx.propgrid submodule spelling above must bypass Add(), which would emit the
            // top-level `wx.` prefix and raise AttributeError at runtime.
            code.Str(name);
        }
        else
        {
            code.Add(name);
        }
        code.AddIfRuby(".new").Str("(");
        code.QuotedString(prop_label).Comma().QuotedString(prop_help).Str(")").EndFunction();
    }

    return true;
}

wxue::string PropertyGridItemGenerator::GetHelpURL(Node* node)
{
    wxue::string type = node->as_string(prop_type);
    type.MakeLower();
    wxue::string url = "wx_";

    if (type == "category")
    {
        url << "property_category.html";
    }

    else
    {
        if (!type.starts_with("string"))
        {
            type.Replace("string", "_string");
        }
        if (!type.starts_with("choice"))
        {
            type.Replace("choice", "_choice");
        }
        if (!type.starts_with("colour"))
        {
            type.Replace("colour", "_colour");
        }
        if (!type.starts_with("enum"))
        {
            type.Replace("enum", "_enum");
        }
        if (!type.starts_with("int"))
        {
            type.Replace("int", "_int");
        }
        if (!type.starts_with("file"))
        {
            type.Replace("file", "_file");
        }

        url << type << "_property.html";
    }

    return url;
}

wxue::string PropertyGridItemGenerator::GetHelpText(Node* node)
{
    wxue::string help_text("wx");
    if (node->as_string(prop_type) == "Category")
    {
        help_text << "PropertyCategory";
    }
    else
    {
        help_text << node->as_string(prop_type) << "Property";
    }
    return help_text;
}
