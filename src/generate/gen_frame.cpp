/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxFrame generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/frame.h>              // wxFrame class interface
#include <wx/propgrid/propgrid.h>  // wxPropertyGrid

#include <array>  // std::to_array

#include "gen_frame.h"

#include "code.h"
#include "gen_base.h"          // BaseCodeGenerator -- Generate Src and Hdr files for Base Class
#include "gen_common.h"        // GeneratorLibrary -- Generator classes
#include "gen_frame_common.h"  // wxFrame and derivative common generator functions
#include "gen_xrc_utils.h"     // Common XRC generating functions
#include "node.h"              // Node class
#include "node_prop.h"         // NodeProperty -- NodeProperty class
#include "pugixml.hpp"         // xml_object_range
#include "utils.h"             // Utility functions that work with properties
#include "write_code.h"        // WriteCode -- Write code to Scintilla or file
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

bool FrameFormGenerator::ConstructionCode(Code& code)
{
    return FrameCommon::ConstructionCode(code, FrameCommon::frame_normal);
}

bool FrameFormGenerator::SettingsCode(Code& code)
{
    return FrameCommon::SettingsCode(code, FrameCommon::frame_normal);
}

bool FrameFormGenerator::AfterChildrenCode(Code& code)
{
    return FrameCommon::AfterChildrenCode(code, FrameCommon::frame_normal);
}

bool FrameFormGenerator::HeaderCode(Code& code)
{
    return FrameCommon::HeaderCode(code, FrameCommon::frame_normal);
}

bool FrameFormGenerator::BaseClassNameCode(Code& code)
{
    return FrameCommon::BaseClassNameCode(code);
}

// Read by FrameCommon::ConstructionCode/SettingsCode/AfterChildrenCode in the kwxFFI branches.
// The union covers every language: TypeScript's constructor reads title/id/size/style, the shared
// SettingsCode emits the min/max size and window extra style, and AfterChildrenCode turns center
// into Centre(). The C++-only icon and extra_style paths are deliberately absent.
auto FrameFormGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_title,
        prop_id,
        prop_size,
        prop_style,
        prop_variant,
        prop_minimum_size,
        prop_maximum_size,
        prop_window_extra_style,
        prop_center,
    });
    return handled;
}

int FrameFormGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    // We use item so that the macros in base_generator.h work, and the code looks the same as other
    // widget XRC generatorsl
    pugi::xml_node item = object;

    GenXrcObjectAttributes(node, item, "wxFrame");
    if (!node->is_PropValue(prop_variant, "normal"))
    {
        ADD_ITEM_PROP(prop_variant, "variant")
    }
    ADD_ITEM_PROP(prop_title, "title")

    if (node->HasValue(prop_center))
    {
        if (node->as_string(prop_center) == "wxVERTICAL" ||
            node->as_string(prop_center) == "wxHORIZONTAL" ||
            node->as_string(prop_center) == "wxBOTH")
        {
            object.append_child("centered").text().set(1);
        }
        else
        {
            object.append_child("centered").text().set(0);
        }
    }
    if (node->HasValue(prop_icon))
    {
        wxue::StringVector parts(node->as_string(prop_icon), ';', wxue::TRIM::both);
        ASSERT(parts.size() > 1)
        if (parts[IndexType].is_sameas("Art"))
        {
            wxue::StringVector art_parts(parts[IndexArtID], '|');
            if (art_parts.size() > 1)
            {
                pugi::xml_node icon = object.append_child("icon");
                icon.append_attribute("stock_id").set_value(art_parts[0]);
                icon.append_attribute("stock_client").set_value(art_parts[1]);
            }
        }
        else
        {
            object.append_child("icon").text().set(parts[IndexImage]);
        }
    }

    GenXrcWindowSettings(node, object);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, object);

        if (node->as_string(prop_center) == "wxVERTICAL")
        {
            object.append_child(pugi::node_comment)
                .set_value((" For centering, you cannot set only one direction in the XRC file "
                            "(set wxBOTH instead)."));
        }

        if (node->as_string(prop_style).contains("wxWANTS_CHARS"))
        {
            object.append_child(pugi::node_comment)
                .set_value("The wxWANTS_CHARS style will be ignored when the XRC is loaded.");
        }

        if (node->as_bool(prop_persist))
        {
            object.append_child(pugi::node_comment)
                .set_value(" persist is not supported in the XRC file. ");
        }
    }

    return xrc_updated;
}

void FrameFormGenerator::RequiredHandlers(Node* node, std::set<std::string>& handlers)
{
    handlers.emplace("wxFrameXmlHandler");
    if (node->HasValue(prop_icon))
    {
        handlers.emplace("wxIconXmlHandler");
        handlers.emplace("wxBitmapXmlHandler");
    }
}

bool FrameFormGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/frame.h>", set_src, set_hdr);

    return true;
}

bool FrameFormGenerator::AllowPropertyChange(wxPropertyGridEvent* event, NodeProperty* prop,
                                             Node* node)
{
    return FrameCommon::AllowPropertyChange(event, prop, node);
}
