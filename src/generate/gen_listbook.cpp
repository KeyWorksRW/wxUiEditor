//////////////////////////////////////////////////////////////////////////
// Purpose:   wxListbook generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/listbook.h>  // wxListbook: wxListBox and wxNotebook combination

#include "gen_book_utils.h"  // Common Book utilities
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mockup_parent.h"   // Top-level MockUp Parent window
#include "node.h"            // Node class
#include "pugixml.hpp"       // xml read/write/create/process
#include "utils.h"           // Utility functions that work with properties

#include "gen_listbook.h"

wxObject* ListbookGenerator::CreateMockup(Node* node, wxObject* parent)
{
    // Note the currently, wxListbook does not have a "style" property since the only thing that can
    // be set is the label (tab) position
    auto* widget =
        new wxListbook(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                       DlgSize(node, prop_size), GetStyleInt(node));

    AddBookImageList(node, widget);

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    widget->Bind(wxEVT_LISTBOOK_PAGE_CHANGED, &ListbookGenerator::OnPageChanged, this);

    return widget;
}

void ListbookGenerator::OnPageChanged(wxListbookEvent& event)
{
    const wxListbook* book = wxDynamicCast(event.GetEventObject(), wxListbook);
    if (book && event.GetSelection() != wxNOT_FOUND)
    {
        getMockup()->SelectNode(book->GetPage(event.GetSelection()));
    }
    event.Skip();
}

bool ListbookGenerator::ConstructionCode(Code& code)
{
    // All six kwxFFI lanes construct through the plain-window factory shape (parent, id, x, y,
    // width, height, style), which GenFfiWindowCtor() spells per language: wx_listbook_create
    // (wx_listbook.f90:66), wxListbook (wxlistbook_gen.jl:3), wx_classes.wxListbook.Create
    // (wxlistbook_gen.lua:22), wx.NewListbook (listbook_gen.go:35), Listbook::new_full
    // (src/listbook.rs:79) and createWxListbook (wxListbook_gen.ts:123, which returns
    // `wxListbook | null` and is asserted). Without this branch the native shape fell through and
    // the binding saw a bare `wxListbook(this, id)` with no factory.
    //
    // wxBK_DEFAULT is this class's declared style default (src/xml/containers.xml:165-176) and its
    // value is 0, so the helper's default stays "0": GetFfiFactoryStyle() appends prop_style after
    // the default, and the node already carries wxBK_DEFAULT in that property.
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxListbook", FfiCtorKind::plain_window, "0");
        // Do NOT call BookCtorAddImagelist() here: it has no FFI branch and asserts on an unknown
        // language, and the other book classes (Choicebook, Notebook) likewise skip it for the
        // kwxFFI lanes -- neither binding exposes a wxImageList builder the emitter can reach.
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).PosSizeFlags(code::allow_scaling, false,
                                                                   "wxBK_DEFAULT");
    BookCtorAddImagelist(code);

    return true;
}

bool ListbookGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/listbook.h>", set_src, set_hdr);
    if (node->HasValue(prop_persist_name))
    {
        set_src.insert("#include <wx/persist/bookctrl.h>");
    }

    return true;
}

// ../../wxSnapShot/src/xrc/xh_listbk.cpp
// ../../../wxWidgets/src/xrc/xh_listbk.cpp

int ListbookGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxListbook");

    wxue::string styles(node->as_string(prop_style));
    if (node->as_string(prop_tab_position) != "wxBK_DEFAULT")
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
        if (node->as_bool(prop_persist))
        {
            item.append_child(pugi::node_comment).set_value(" persist is not supported in XRC. ");
        }

        GenXrcComments(node, item);
    }

    return result;
}

void ListbookGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxListbookXmlHandler");
}
