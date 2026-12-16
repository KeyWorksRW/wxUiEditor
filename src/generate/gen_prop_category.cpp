/////////////////////////////////////////////////////////////////////////////
// Purpose:   PropertyGridCategory (propGridItem) generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_prop_category.h"

bool PropertyGridCategoryGenerator::ConstructionCode(Code& code)
{
    // All six kwxFFI lanes build the category and append it to the owning grid in one expression;
    // the shape is shared with propGridItem, so it lives in GenFfiPropertyGridAppend(). Without
    // this branch the native `Grid.Append(new wxPropertyCategory(...))` shape reached Fortran as
    // `use prop_grid_category`/`type(propgridcategory_t)` (no such module) and Julia as
    // `propertyGridappend(...)`.
    if (code.is_ffi())
    {
        GenFfiPropertyGridAppend(code, "wxPropertyCategory");
        return true;
    }

    code.AddAuto().NodeName().Str(" = ").ParentName();
    code.Function("Append(").AddIfCpp("new ");
    if (code.is_python())
    {
        // wxPython exposes the property-grid classes only in the wx.propgrid submodule -- the
        // top-level wx module has no PropertyCategory, so an unqualified name raises
        // AttributeError when the generated form runs.
        code.Str("wx.propgrid.PropertyCategory");
    }
    else
    {
        code.Add("wxPropertyCategory");
    }
    code.AddIfRuby(".new").Str("(");
    code.QuotedString(prop_label).Comma().QuotedString(prop_label).Str(")").EndFunction();

    return true;
}

wxue::string PropertyGridCategoryGenerator::GetHelpURL(Node* /* node */)
{
    wxue::string url = "wx_";
    url << "property_category.html";

    return url;
}

wxue::string PropertyGridCategoryGenerator::GetHelpText(Node* /* node */)
{
    wxue::string help_text("wxPropertyCategory");
    return help_text;
}
