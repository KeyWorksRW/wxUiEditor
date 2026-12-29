//////////////////////////////////////////////////////////////////////////
// Purpose:   wxInfoBar generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/infobar.h>   // declaration of wxInfoBarBase defining common API of wxInfoBar
#include <wx/stattext.h>  // wxStaticText base header
#include <wx/timer.h>     // wxTimer, wxStopWatch and global time-related functions

#include "ffi_names.h"        // GetRustParentRef and friends
#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "pugixml.hpp"        // xml read/write/create/process
#include "utils.h"            // Utility functions that work with properties

#include "gen_infobar.h"

wxObject* InfoBarGenerator::CreateMockup(Node* node, wxObject* parent)
{
    if (Project.get_CodePreference() == GenLang::ruby)
    {
        auto* widget = new wxStaticText(wxStaticCast(parent, wxWindow), wxID_ANY,
                                        "wxInfoBar not available in wxRuby3", wxDefaultPosition,
                                        wxDefaultSize, wxALIGN_CENTER_HORIZONTAL | wxBORDER_RAISED);
        widget->Wrap(DlgPoint(150));
        return widget;
    }
    m_infobar = new wxInfoBar(wxStaticCast(parent, wxWindow));

    // Show the message before effects are added in case the show_effect has a delay (which would
    // delay the display of the dialog)

    m_infobar->ShowMessage("Message ...", wxICON_INFORMATION);

    m_infobar->SetShowHideEffects((wxShowEffect) node->as_mockup(prop_show_effect, "info_"),
                                  (wxShowEffect) node->as_mockup(prop_hide_effect, "info_"));
    m_infobar->SetEffectDuration(node->as_int(prop_duration));

    m_infobar->Bind(wxEVT_BUTTON, &InfoBarGenerator::OnButton, this);
    m_infobar->Bind(wxEVT_TIMER, &InfoBarGenerator::OnTimer, this);
    m_infobar->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return m_infobar;
}

void InfoBarGenerator::AfterCreation(wxObject* wxobject, wxWindow* /* wxparent */, Node* node,
                                     bool /* is_preview */)
{
    wxInfoBar* infobar = wxDynamicCast(wxobject, wxInfoBar);

    // The wxRuby3 mockup for this node is a wxStaticText, not a wxInfoBar.
    if (infobar == nullptr)
    {
        return;
    }

    int next_free_id = wxID_HIGHEST + 1;
    for (const auto& child_node: node->get_ChildNodePtrs())
    {
        int button_id = child_node->as_int(prop_id);
        if (button_id == wxID_ANY)
        {
            // wxID_ANY is not valid; assign a unique id so each mockup button can be
            // distinguished (e.g. by OnButton when re-showing the message).
            button_id = next_free_id;
            ++next_free_id;
        }

        infobar->AddButton(button_id, child_node->as_wxString(prop_label));
    }
}

bool InfoBarGenerator::OnPropertyChange(wxObject* /* widget */, Node* /* node */,
                                        NodeProperty* prop)
{
    // The buttons displayed by the wxInfoBar are created from each child infobar_btn node's id
    // and label in AfterCreation(). Changing either property requires a full Mockup rebuild so
    // that the buttons are redrawn with the new values -- there is no wxInfoBar API to update a
    // button's id or label in place.

    if (prop && (prop->isProp(prop_id) || prop->isProp(prop_label)))
    {
        return false;
    }

    return BaseGenerator::OnPropertyChange(nullptr, nullptr, prop);
}

bool InfoBarGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the wrapper factory: the class name is a type, never
    // callable (TypeScript reported `Value of type 'typeof wxInfoBar' is not callable`), and the
    // id is a required argument even when prop_id is wxID_ANY. Unlike every other control the
    // factory takes only (parent, id) -- there is no pos/size/style overload:
    //   Go         infoBar := wx.NewInfoBar(state.frame.Ptr(), wx.ID_ANY)
    //   TypeScript const infoBar = createWxInfoBar(frame.ptr, ID_ANY)!;
    //   Julia      infoBar = wxInfoBar(frame, KwxFFI.ID_ANY())
    //   LuaJIT     local infoBar = wx_classes.wxInfoBar.Create(frame, wx.ID_ANY)
    //   Rust       let info_bar = InfoBar::new_full(&frame, constants::ID_ANY());
    //   Fortran    infoBar = wx_info_bar_create(form_window, wxID_ANY())
    // Sources: infobar_gen.go:21, wxInfoBar_gen.ts:109, wxinfobar_gen.jl:3, wxinfobar_gen.lua:22,
    // src/info_bar.rs:59, wx_info_bar.f90:39. (Rust's short InfoBar::new(parent) drops the id.)
    if (code.is_ffi())
    {
        Node* node = code.node();
        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxInfoBar"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }
        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxInfoBar(")
                .Str(GetJuliaParentRef(node))
                .Comma()
                .Str(GetJuliaIdExpression(node))
                .Str(")");
            return true;
        }
        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxInfoBar.Create(")
                .Str(GetLuaJITParentRef(node))
                .Comma()
                .Str(GetLuaJITIdExpression(node))
                .Str(")");
            return true;
        }
        if (code.is_fortran())
        {
            code.NodeName()
                .Str(" = wx_info_bar_create(")
                .Str(GetFortranParentRef(node))
                .Comma()
                .Str(GetFortranIdExpression(node))
                .Str(")");
            return true;
        }
        if (code.is_rust())
        {
            code.Str("let ")
                .NodeName()
                .Str(" = InfoBar::new_full(")
                .Str(GetRustParentRef(node))
                .Comma()
                .Str(GetRustIdExpression(node))
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }
        // TypeScript: the class name is a type, never callable; createWxInfoBar returns a nullable
        // wrapper and is asserted.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxInfoBar"))
            .Str("(")
            .Str(GetTypeScriptParentRef(node))
            .Str(", ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName();
    if (code.node()->as_string(prop_id) != "wxID_ANY")
    {
        code.Comma().as_string(prop_id);
    }
    code.EndFunction();

    return true;
}

bool InfoBarGenerator::SettingsCode(Code& code)
{
    if (code.is_ffi())
    {
        // SetShowHideEffects(show, hide) and SetEffectDuration(ms) are receiver-first wrapper
        // members: wx_info_bar_set_show_hide_effects(infoBar, a, b) (wx_info_bar.f90:121),
        // set_show_hide_effects!(obj, a, b) (wxinfobar_gen.jl:80), and the C++
        // `.SetShowHideEffects(` operator form is absent from every binding.
        const std::string show =
            GetFfiWxConstant(code, code.node()->as_constant(prop_show_effect, "info_"));
        const std::string hide =
            GetFfiWxConstant(code, code.node()->as_constant(prop_hide_effect, "info_"));
        GenFfiCall(code, { "wxInfoBar", "SetShowHideEffects", "set_show_hide_effects!", "" },
                   [&](Code& call)
                   {
                       call.Str(show).Comma().Str(hide);
                   });

        code.Eol();
        GenFfiCall(code, { "wxInfoBar", "SetEffectDuration", "set_effect_duration!", "" },
                   [&](Code& call)
                   {
                       call.as_string(prop_duration);
                   });
        return true;
    }

    code.NodeName().Function("SetShowHideEffects(");
    code.AddConstant(code.node()->as_constant(prop_show_effect, "info_"));
    code.Comma().AddConstant(code.node()->as_constant(prop_hide_effect, "info_"));
    code.EndFunction();

    code.Eol().NodeName().Function("SetEffectDuration(").as_string(prop_duration).EndFunction();

    return true;
}

void InfoBarGenerator::OnButton(wxCommandEvent& event)
{
    m_timer.SetOwner(m_infobar);
    m_timer.StartOnce(m_infobar->GetEffectDuration() + 1000);

    event.Skip();
}

void InfoBarGenerator::OnTimer(wxTimerEvent& /* event */)
{
    m_infobar->ShowMessage("Message ...");
}

bool InfoBarGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                   std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/infobar.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_infobar.cpp
// ../../../wxWidgets/src/xrc/xh_infobar.cpp

int InfoBarGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxInfoBar");

    if (node->HasValue(prop_show_effect))
    {
        item.append_child("showeffect").text().set(node->as_constant(prop_show_effect, "info_"));
    }
    if (node->HasValue(prop_hide_effect))
    {
        item.append_child("hideeffect").text().set(node->as_constant(prop_hide_effect, "info_"));
    }

    ADD_ITEM_PROP(prop_duration, "effectduration")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void InfoBarGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxInfoBarXmlHandler");
}
