//////////////////////////////////////////////////////////////////////////
// Purpose:   wxSimplebook generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/simplebook.h>  // wxBookCtrlBase-derived class without any controller.

#include "gen_book_utils.h"  // Common Book utilities
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mockup_parent.h"   // Top-level MockUp Parent window
#include "node.h"            // Node class
#include "pugixml.hpp"       // xml read/write/create/process
#include "utils.h"           // Utility functions that work with properties

#include "gen_simplebook.h"

wxObject* SimplebookGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxSimplebook(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                         DlgSize(node, prop_size), GetStyleInt(node));

    widget->SetEffects((wxShowEffect) node->as_mockup(prop_show_effect, "info_"),
                       (wxShowEffect) node->as_mockup(prop_hide_effect, "info_"));
    if (node->HasValue(prop_duration))
    {
        widget->SetEffectTimeout(node->as_int(prop_duration));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    widget->Bind(wxEVT_BOOKCTRL_PAGE_CHANGED, &SimplebookGenerator::OnPageChanged, this);

    return widget;
}

void SimplebookGenerator::OnPageChanged(wxBookCtrlEvent& event)
{
    const wxSimplebook* book = wxDynamicCast(event.GetEventObject(), wxSimplebook);
    if (book && event.GetSelection() != wxNOT_FOUND)
    {
        getMockup()->SelectNode(book->GetPage(event.GetSelection()));
    }
    event.Skip();
}

bool SimplebookGenerator::ConstructionCode(Code& code)
{
    // wxSimplebook constructs through the plain-window factory shape, which GenFfiWindowCtor()
    // spells per language: wx_simplebook_create (wx_simplebook.f90:69), wxSimplebook
    // (wxsimplebook_gen.jl:3), wx_classes.wxSimplebook.Create (wxsimplebook_gen.lua:22),
    // wx.NewSimplebook (simplebook_gen.go:35), Simplebook::new_full (src/simplebook.rs:77) and
    // createWxSimplebook (wxSimplebook_gen.ts:124, which returns `wxSimplebook | null` and is
    // asserted). Without this branch the native shape fell through and every binding saw a bare
    // `wxSimplebook(<parent>, id)` with no factory -- Julia and Fortran even lost the parent
    // entirely because ValidParentName() has no FFI spelling for a book class.
    //
    // wxBK_DEFAULT is absent from this class's XML, so the style default is the literal "0" that
    // every declared wxBK_* option is absent from too (src/xml/containers.xml:342-400).
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxSimplebook", FfiCtorKind::plain_window, "0");
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).PosSizeFlags();

    return true;
}

bool SimplebookGenerator::SettingsCode(Code& code)
{
    // The show effect is an FFI member of its own: wx_simplebook_set_effect
    // (wx_simplebook.f90:196), set_effect! (wxsimplebook_gen.jl:127), :SetEffect
    // (wxsimplebook_gen.lua:109), .SetEffect (simplebook_gen.go:110), .set_effect
    // (src/simplebook.rs:155) and .SetEffect (wxSimplebook_gen.ts:114). None of the bindings
    // exposes the combined SetEffects() the native path calls, and each SetEffect() member sets the
    // *show* effect only -- there is no set-hide-effect wrapper -- so only prop_show_effect is
    // expressed here. The hide effect and the duration member still emit, because
    // wx_simplebook_set_effect_timeout / set_effect_timeout! / :SetEffectTimeout /
    // .SetEffectTimeout exist in all six.
    if (code.is_ffi())
    {
        if (!code.IsEqualTo(prop_show_effect, "no effects"))
        {
            Node* node = code.node();
            const std::string show_effect =
                GetFfiWxConstant(code, node->as_constant(prop_show_effect, "info_"));
            GenFfiCall(code, { "wxSimplebook", "SetEffect", "set_effect!", {} },
                       [&](Code& call)
                       {
                           call.Str(show_effect);
                       });
        }

        if (code.IntValue(prop_duration) != 0)
        {
            if (!code.IsEqualTo(prop_show_effect, "no effects"))
            {
                code.Eol();
            }
            GenFfiCall(code, { "wxSimplebook", "SetEffectTimeout", "set_effect_timeout!", {} },
                       [&](Code& call)
                       {
                           call.as_string(prop_duration);
                       });
        }
        return true;
    }

    if (!code.IsEqualTo(prop_show_effect, "no effects") ||
        !code.IsEqualTo(prop_hide_effect, "no effects"))
    {
        Node* node = code.node();
        code.NodeName().Function("SetEffects(").Str(node->as_constant(prop_show_effect, "info_"));
        code.Comma().Str(node->as_constant(prop_hide_effect, "info_")).EndFunction();

        if (code.IntValue(prop_duration) != 0)
        {
            code.NodeName().Function("SetEffectTimeout(").as_string(prop_duration).EndFunction();
        }
    }
    return true;
}

bool SimplebookGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/simplebook.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_simplebook.cpp
// ../../../wxWidgets/src/xrc/xh_simplebook.cpp

int SimplebookGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxSimplebook");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (!node->is_PropValue(prop_show_effect, "no effects") ||
            !node->is_PropValue(prop_hide_effect, "no effects"))
        {
            item.append_child(pugi::node_comment)
                .set_value("SetEffects() are not supported in XRC");
        }
        GenXrcComments(node, item);
    }

    return result;
}

void SimplebookGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxSimplebookXmlHandler");
}
