//////////////////////////////////////////////////////////////////////////
// Purpose:   wxAuiNotebook generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/aui/auibook.h>  // wxaui: wx advanced user interface - notebook
#include <wx/bookctrl.h>     // wxBookCtrlBase: common base class for wxList/Tree/Notebook

#include <string>

#include "code.h"            // Code -- Helper class for generating code
#include "ffi_names.h"       // Get*ParentRef / Get*IdExpression
#include "gen_book_utils.h"  // Common Book utilities
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mockup_parent.h"   // Top-level MockUp Parent window
#include "node.h"            // Node class
#include "utils.h"           // Utility functions that work with properties

#include "pugixml.hpp"  // xml read/write/create/process

#include "gen_aui_notebook.h"

wxObject* AuiNotebookGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxAuiNotebook(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                          DlgSize(node, prop_size), GetStyleInt(node));
    if (node->as_string(prop_art_provider).is_sameas("wxAuiGenericTabArt"))
    {
        widget->SetArtProvider(new wxAuiGenericTabArt());
    }
    else if (node->as_string(prop_art_provider).is_sameas("wxAuiSimpleTabArt"))
    {
        widget->SetArtProvider(new wxAuiSimpleTabArt());
    }

    if (node->as_int(prop_tab_height) > 0)
    {
        widget->SetTabCtrlHeight(node->as_int(prop_tab_height));
    }

    AddBookImageList(node, widget);

    for (size_t idx = 0; idx < node->get_ChildCount(); ++idx)
    {
        const Node* child = node->get_Child(idx);
        if (child->HasValue(prop_tooltip))
        {
            widget->SetPageToolTip(idx, child->as_string(prop_tooltip));
        }
    }

    if (node->HasValue(prop_selected_tab_font))
    {
        if (auto font = node->as_wxFont(prop_selected_tab_font); font.IsOk())
        {
            widget->SetSelectedFont(font);
        }
    }

    if (node->HasValue(prop_non_selected_tab_font))
    {
        if (auto font = node->as_wxFont(prop_non_selected_tab_font); font.IsOk())
        {
            widget->SetNormalFont(font);
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    widget->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, &AuiNotebookGenerator::OnPageChanged, this);

    return widget;
}

void AuiNotebookGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                         bool /* is_preview */)
{
    if (auto* notebook = wxStaticCast(wxobject, wxAuiNotebook); notebook)
    {
        for (size_t idx = 0; idx < node->get_ChildCount(); ++idx)
        {
            const Node* child = node->get_Child(idx);
            if (child->HasValue(prop_tooltip))
            {
                notebook->SetPageToolTip(idx, child->as_string(prop_tooltip));
            }
        }
    }
}

void AuiNotebookGenerator::OnPageChanged(wxNotebookEvent& event)
{
    const wxAuiNotebook* book = wxDynamicCast(event.GetEventObject(), wxAuiNotebook);
    if (book && event.GetSelection() != wxNOT_FOUND)
    {
        getMockup()->SelectNode(book->GetPage(event.GetSelection()));
    }
    event.Skip();
}

bool AuiNotebookGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct a wxAuiNotebook through the wrapper factory. Its style dummy
    // is c_long in Fortran (wx_aui_notebook.f90:159) and bigint in TypeScript
    // (wxAuiNotebook_gen.ts:351), so neither the generic Class(...) path nor GenFfiWindowCtor()
    // (which spells an int/number style) fits; each lane is written explicitly:
    //   Fortran    wx_aui_notebook_create(parent, id, x, y, w, h, int(style, kind=c_long))
    //   Julia      wxAuiNotebook(parent, id, x, y, w, h, style) (wxauinotebook_gen.jl:10)
    //   LuaJIT     wx_classes.wxAuiNotebook.Create(parent, ...) (wxauinotebook_gen.lua:29)
    //   Go         wx.NewAuiNotebook(parent.Ptr(), id, ...) (auinotebook_gen.go:63)
    //   Rust       AuiNotebook::new_full(&parent, id, Point, Size, style) (src/aui_notebook.rs:107)
    //   TypeScript createWxAuiNotebook(parent.ptr, id, ..., BigInt(style))!
    //   (wxAuiNotebook_gen.ts:351)
    if (code.is_ffi())
    {
        Node* node = code.node();

        if (code.is_fortran())
        {
            code.NodeName().Str(" = wx_aui_notebook_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str("int(" + GetFfiFactoryStyle(code, "0") + ", kind=c_long)").Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto().NodeName().Str(" = wxAuiNotebook(").Str(GetJuliaParentRef(node));
            code.Comma().Str(GetJuliaIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(GetFfiFactoryStyle(code, "0")).Str(")");
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxAuiNotebook.Create(")
                .Str(GetLuaJITParentRef(node));
            code.Comma().Str(GetLuaJITIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(GetFfiFactoryStyle(code, "0")).Str(")");
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxAuiNotebook"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            GenFfiWindowPosSize(code);
            code.Comma().Str(GetFfiFactoryStyle(code, "0")).Str(")");
            return true;
        }

        if (code.is_rust())
        {
            // AuiNotebook::new_full takes a Point and a Size, not a Rect. An unset position or
            // size is spelled -1 (the value wxAuiNotebook::Create already accepts).
            const wxPoint position = node->as_wxPoint(prop_pos);
            wxSize size = node->as_wxSize(prop_size);
            if (size == wxDefaultSize)
            {
                size = node->as_wxSize(prop_minimum_size);
            }
            const int pos_x = position == wxDefaultPosition ? -1 : position.x;
            const int pos_y = position == wxDefaultPosition ? -1 : position.y;
            const int size_w = size == wxDefaultSize ? -1 : size.x;
            const int size_h = size == wxDefaultSize ? -1 : size.y;
            std::string style = GetFfiFactoryStyle(code, "0");
            if (style != "0")
            {
                // The style dummy is c_long while the constant accessors yield i32.
                style = "(" + style + ") as std::os::raw::c_long";
            }

            code.Str("let ")
                .NodeName()
                .Str(" = ")
                .Str(GetRustFactoryName("wxAuiNotebook"))
                .Str("::new_full(")
                .Str(GetRustParentRef(node))
                .Str(", ")
                .Str(GetRustIdExpression(node))
                .Str(", wx::support::Point { x: ")
                .itoa(pos_x)
                .Str(", y: ")
                .itoa(pos_y)
                .Str(" }, wx::support::Size { width: ")
                .itoa(size_w)
                .Str(", height: ")
                .itoa(size_h)
                .Str(" }, ")
                .Str(style)
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxAuiNotebook"))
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
        GenFfiWindowPosSize(code);
        code.Str(", BigInt(").Str(GetFfiFactoryStyle(code, "0")).Str("))!");
        code.Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).PosSizeFlags();
    BookCtorAddImagelist(code);

    // The kwxFFI lanes have no wrapper for either tab-art class (the surface manifest binds
    // wxAuiGenericTabArt / wxAuiSimpleTabArt as standalone classes with no SetArtProvider overload
    // taking them), so the provider is only expressed for the native lanes. Emitting
    // `CreateClass(...)` here would have written a C++ spelling into every kwx file.
    if (!code.is_ffi() && code.IsEqualTo(prop_art_provider, "wxAuiGenericTabArt"))
    {
        if (code.is_cpp())
        {
            code.Eol().NodeName().Function("SetArtProvider(");
            code.Str("new wxAuiGenericTabArt()").EndFunction();
        }
        else if (code.is_python())
        {
            code.Eol() += "# wxPython does not support wxAuiGenericTabArt";
        }
        else if (code.is_ruby())
        {
            code.Eol() += "# wxRuby does not support wxAuiGenericTabArt";
        }
    }
    else if (!code.is_ffi() && code.IsEqualTo(prop_art_provider, "wxAuiSimpleTabArt"))
    {
        code.Eol().NodeName().Function("SetArtProvider(");
        code.CreateClass(false, "wxAuiSimpleTabArt", false).Str(")").EndFunction();
    }

    return true;
}

bool AuiNotebookGenerator::SettingsCode(Code& code)
{
    bool is_changed = false;
    // Note that currently there is no UI to set this -- it's simply here to handle importing from
    // other designers. See issue #936
#if 0
    if (code.IntValue(prop_tab_height) > 0)
    {
        code.Eol().NodeName().Function("SetTabCtrlHeight(").as_string(prop_tab_height).EndFunction();
        is_changed = true;
    }
#endif

    if (code.node()->HasValue(prop_selected_tab_font))
    {
        code.GenFont(prop_selected_tab_font, "SetSelectedFont(");
        is_changed = true;
    }
    if (code.node()->HasValue(prop_non_selected_tab_font))
    {
        code.GenFont(prop_non_selected_tab_font, "SetNormalFont(");
        is_changed = true;
    }

    return is_changed;
}

bool AuiNotebookGenerator::AfterChildrenCode(Code& code)
{
    bool is_tooltip_set = false;
    for (size_t idx = 0; idx < code.node()->get_ChildCount(); ++idx)
    {
        const Node* child = code.node()->get_Child(idx);
        if (child->HasValue(prop_tooltip))
        {
            is_tooltip_set = true;
            if (code.is_ffi())
            {
                // wx_aui_notebook_set_page_tool_tip(notebook, page, text) returns logical
                // (wx_aui_notebook.f90:402), so Fortran captures the result. The Julia spelling is
                // set_page_tool_tip (no trailing '!', wxauinotebook_gen.jl:251 -- it returns Bool);
                // the other four declare the same (page, text) member.
                code.Eol(eol_if_needed);
                GenFfiCall(code,
                           { "wxAuiNotebook",
                             "SetPageToolTip",
                             "set_page_tool_tip",
                             {},
                             FfiFortranResult::logical },
                           [&](Code& call)
                           {
                               call.itoa(idx).Comma().QuotedString(child->as_string(prop_tooltip));
                           });
                continue;
            }
            code.Eol().NodeName().Function("SetPageToolTip(").itoa(idx).Comma();
            code.CheckLineLength(child->as_string(prop_tooltip).size() + 2)
                .QuotedString(child->as_string(prop_tooltip))
                .EndFunction();
        }
    }
    return is_tooltip_set;
}

bool AuiNotebookGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/aui/auibook.h>", set_src, set_hdr);
    if (node->HasValue(prop_persist_name))
    {
        set_src.insert("#include <wx/persist/bookctrl.h>");
    }

    return true;
}

// ../../wxSnapShot/src/xrc/xh_aui.cpp
// ../../../wxWidgets/src/xrc/xh_aui.cpp
// wxAuiNotebook handler is near the end of this file.

int AuiNotebookGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxAuiNotebook");

    if (node->as_string(prop_art_provider) == "wxAuiSimpleTabArt")
    {
        item.append_child("art-provider").text().set("simple");
    }

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void AuiNotebookGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxAuiXmlHandler");
}

bool AuiNotebookGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                      GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/aui'");
        return true;
    }
    return false;
}
