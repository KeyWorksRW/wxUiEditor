//////////////////////////////////////////////////////////////////////////
// Purpose:   wxChoicebook generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/choicebk.h>  // wxChoicebook: wxChoice and wxNotebook combination

#include "code.h"           // Code -- Helper class for generating code
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "mockup_parent.h"  // Top-level MockUp Parent window
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_choicebook.h"

wxObject* ChoicebookGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxChoicebook(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                         DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    widget->Bind(wxEVT_CHOICEBOOK_PAGE_CHANGED, &ChoicebookGenerator::OnPageChanged, this);

    return widget;
}
void ChoicebookGenerator::OnPageChanged(wxBookCtrlEvent& event)
{
    const wxChoicebook* book = wxDynamicCast(event.GetEventObject(), wxChoicebook);
    if (book && event.GetSelection() != wxNOT_FOUND)
    {
        getMockup()->SelectNode(book->GetPage(event.GetSelection()));
    }
    event.Skip();
}

bool ChoicebookGenerator::ConstructionCode(Code& code)
{
    // All six kwxFFI lanes construct through the plain-window factory shape (parent, id, x, y,
    // width, height, style), which GenFfiWindowCtor() already spells for the other controls:
    // wx_choicebook_create (wx_choicebook.f90:66), wxChoicebook (wxchoicebook_gen.jl:3),
    // wx_classes.wxChoicebook.Create (wxchoicebook_gen.lua:22), wx.NewChoicebook
    // (choicebook_gen.go:35), Choicebook::new_full (choicebook.rs:79), and createWxChoicebook
    // (wxChoicebook_gen.ts:123, which returns `wxChoicebook | null` and is asserted).
    //
    // wxCHB_DEFAULT is this class's declared style default (src/xml/containers.xml:138-149), and
    // the node is initialized with it, so prop_style already carries it. The helper's own default
    // stays "0": GetFfiFactoryStyle() appends the default and then prop_style without de-duping,
    // so passing the constant there as well would emit the same bit twice.
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxChoicebook", FfiCtorKind::plain_window, "0");
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).PosSizeFlags(code::allow_scaling, false,
                                                                   "wxCHB_DEFAULT");

    return true;
}

bool ChoicebookGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/choicebk.h>", set_src, set_hdr);
    if (node->HasValue(prop_persist_name))
    {
        set_src.insert("#include <wx/persist/bookctrl.h>");
    }
    return true;
}

// ../../wxSnapShot/src/xrc/xh_choicbk.cpp
// ../../../wxWidgets/src/xrc/xh_choicbk.cpp

int ChoicebookGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxChoicebook");

    wxue::string styles(node->as_string(prop_style));
    if (node->as_string(prop_tab_position) != "wxCHB_DEFAULT")
    {
        if (!styles.empty())
        {
            styles << '|';
        }
        styles << node->as_string(prop_tab_position);
    }

    GenXrcPreStylePosSize(node, item, styles);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void ChoicebookGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxChoicebookXmlHandler");
}
