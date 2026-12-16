//////////////////////////////////////////////////////////////////////////
// Purpose:   wxTreebook generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/treebook.h>  // wxTreebook: wxNotebook-like control presenting pages in a tree

#include "gen_book_utils.h"  // Common Book utilities
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mockup_parent.h"   // Top-level MockUp Parent window
#include "node.h"            // Node class
#include "pugixml.hpp"       // xml read/write/create/process
#include "utils.h"           // Utility functions that work with properties

#include "gen_treebook.h"

wxObject* TreebookGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxTreebook(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                       DlgSize(node, prop_size), GetStyleInt(node));

    AddBookImageList(node, widget);

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    widget->Bind(wxEVT_TREEBOOK_PAGE_CHANGED, &TreebookGenerator::OnPageChanged, this);

    return widget;
}

void TreebookGenerator::OnPageChanged(wxBookCtrlEvent& event)
{
    const wxTreebook* book = wxDynamicCast(event.GetEventObject(), wxTreebook);
    if (book && event.GetSelection() != wxNOT_FOUND)
    {
        getMockup()->SelectNode(book->GetPage(event.GetSelection()));
    }
    event.Skip();
}

bool TreebookGenerator::ConstructionCode(Code& code)
{
    // wxTreebook is a book class, so the six kwxFFI lanes construct it through the plain-window
    // factory shape that GenFfiWindowCtor() spells: wx_treebook_create (wx_treebook.f90:87),
    // wxTreebook (wxtreebook_gen.jl:3), wx_classes.wxTreebook.Create (wxtreebook_gen.lua:22),
    // wx.NewTreebook (treebook_gen.go:41), Treebook::new_full (src/treebook.rs:84) and
    // createWxTreebook (wxTreebook_gen.ts:159, asserted non-null). Without this branch the native
    // shape fell through: Julia and Fortran emitted an empty parent argument (ValidParentName()
    // has no FFI spelling for a book) and Rust/TypeScript produced a C++ call in a .rs/.ts file.
    //
    // Do NOT call BookCtorAddImagelist() here: it has no FFI branch and asserts on an unknown
    // language, and no kwxFFI lane builds a wxImageList for a book (the TreePage labels carry -1).
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxTreebook", FfiCtorKind::plain_window, "0");
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).PosSizeFlags();
    BookCtorAddImagelist(code);

    return true;
}

bool TreebookGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/treebook.h>", set_src, set_hdr);
    if (node->HasValue(prop_persist_name))
    {
        set_src.insert("#include <wx/persist/treebook.h>");
    }

    return true;
}

// ../../wxSnapShot/src/xrc/xh_treebk.cpp
// ../../../wxWidgets/src/xrc/xh_treebk.cpp

int TreebookGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxTreebook");

    wxue::string styles;  // Ignore wxNB_NOPAGETHEM which is not supported by XRC

    if (node->as_string(prop_tab_position) != "wxBK_DEFAULT")
    {
        styles << node->as_string(prop_tab_position);
    }

    GenXrcPreStylePosSize(node, item, styles);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->as_bool(prop_persist))
        {
            item.append_child(pugi::node_comment).set_value(" persist is not supported in XRC. ");
        }

        GenXrcComments(node, item);
    }

    return result;
}

void TreebookGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxTreebookXmlHandler");
}
