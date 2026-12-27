/////////////////////////////////////////////////////////////////////////////
// Purpose:   Menu Generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [10-03-2026]

#include <wx/menu.h>               // wxMenu and wxMenuBar classes
#include <wx/propgrid/manager.h>   // wxPropertyGridManager
#include <wx/propgrid/propgrid.h>  // wxPropertyGrid

#include <array>  // std::to_array

#include "ffi_names.h"      // GetGoFormReceiver
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "mainframe.h"      // MainFrame -- Main window frame
#include "node.h"           // Node class
#include "node_creator.h"   // NodeCreator -- NodeCreator class
#include "undo_cmds.h"      // InsertNodeAction -- Undoable command classes derived from UndoAction

#include "gen_menu.h"

bool MenuGenerator::ConstructionCode(Code& code)
{
    if (code.is_rust())
    {
        // let menu = Menu::new("&File"); -- the wrapper's short constructor is title-only
        // (menu.rs:190).
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxMenu")).Str("::new(");
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_fortran())
    {
        // menu = wx_menu_create("", 0) -- the kwxFortran factory takes the title and the style
        // (wx_menu.f90:292). The constructor title must stay empty: the label is passed to
        // wx_menu_bar_append(menubar, menu, "&File") in AfterChildrenCode(). On MSW,
        // wxMenu::Init()/SetTitle() inserts a bold wxID_NONE popup item plus separator for a
        // non-empty title, and wxMenuBar::Append() calls only the base SetTitle() setter, so a
        // non-empty constructor title would duplicate the menu label inside the popup.
        code.NodeName().Str(" = wx_menu_create(\"\", 0)");
        return true;
    }

    if (code.is_julia())
    {
        // menu = wxMenu("", 0) -- the constructor title must stay empty: the label is passed to
        // append(menubar, menu, "&File") in AfterChildrenCode(). On MSW, wxMenu::Init()/SetTitle()
        // inserts a bold wxID_NONE popup item plus separator for a non-empty title, and
        // wxMenuBar::Append() calls only the base SetTitle() setter, so a non-empty constructor
        // title would duplicate the menu label inside the popup.
        code.AddAuto().NodeName().Str(" = wxMenu(\"\", 0)");
        return true;
    }

    if (code.is_go())
    {
        // menu := wx.NewMenu("", 0) -- the constructor title must stay empty: the label is passed
        // to menubar.Append(menu.Ptr(), "&File") in AfterChildrenCode(). On MSW, wxMenu::Init()/
        // SetTitle() inserts a bold wxID_NONE popup item plus separator for a non-empty title, and
        // wxMenuBar::Append() calls only the base SetTitle() setter, so a non-empty constructor
        // title would duplicate the menu label inside the popup (menu_gen.go:90).
        code.NodeName().Str(" := wx.NewMenu(\"\", 0)");
        return true;
    }

    if (code.is_luajit())
    {
        // menu = wx_classes.wxMenu.Create("", 0) -- the kwxLuaJIT factory takes the title and the
        // style (wxmenu_gen.lua:31). The constructor title must stay empty: the label is passed to
        // menubar:Append(menu, "&File") in AfterChildrenCode(). On MSW, wxMenu::Init()/SetTitle()
        // inserts a bold wxID_NONE popup item plus separator for a non-empty title, and
        // wxMenuBar::Append() calls only the base SetTitle() setter, so a non-empty constructor
        // title would duplicate the menu label inside the popup.
        code.Str("local ").NodeName().Str(" = wx_classes.wxMenu.Create(\"\", 0)");
        return true;
    }

    if (code.is_typescript())
    {
        // const menu = createWxMenuNew(createWxString("").ptr, 0)!
        // The constructor title must stay empty: the label is passed to menubar.Append() in
        // AfterChildrenCode(). On MSW, wxMenu::Init()/SetTitle() inserts a bold wxID_NONE popup
        // item plus separator for a non-empty title, and wxMenuBar::Append() calls the base
        // SetTitle() setter (wxWidgets src/msw/menu.cpp:127-145, 751-798, 1201-1232), so a
        // non-empty title would duplicate the menu label inside the popup.
        code.Str("const ").NodeName();
        code.Str(" = createWxMenuNew(createWxString(\"\").ptr, 0)!")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().EndFunction();

    return true;
}

// ConstructionCode() emits only the constructor; AfterChildrenCode() appends the menu to its
// parent and reads exactly these two properties (the stock id, or the label). The C++-only
// context-menu binding of prop_context_menu is not emitted for the kwx languages, so it is
// deliberately not listed.
auto MenuGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_label,
        prop_stock_id,
    });
    return handled;
}

bool MenuGenerator::AfterChildrenCode(Code& code)
{
    Node* node =
        code.node();  // This is just for code readability -- could just use code.node() everywhere

    // A Menu node is never nested inside another Menu: nested menus are type_submenu nodes
    // handled by SubMenuGenerator, which emits AppendSubMenu(). Cache the parent once and
    // guard against a null parent before dereferencing it.
    Node* parent = node->get_Parent();
    if (!parent)
    {
        return true;
    }
    const GenType parent_type = parent->get_GenType();
    if (parent_type == type_menubar)
    {
        if (code.is_julia())
        {
            // append(menubar, menu, "&File") -- receiver first, then the menu and the bar title
            // (wxmenubar_gen.jl:44). A stock id is not used here -- the bar title comes from the
            // menu's own label, which is what the wxMenuBar shows.
            code.Str("append(").ParentName().Comma().NodeName().Comma();
            code.QuotedString(prop_label).EndFunction();
            return true;
        }
        if (code.is_rust())
        {
            // menubar.append(&menu, "&File"): MenuBar::append takes &impl WxMenu and the title
            // (menu_bar.rs:85). A stock id is not used here -- the bar title comes from the menu's
            // own label, which is what the wxMenuBar shows.
            code.ParentName().Function("Append(").Str("&").NodeName().Comma();
            code.QuotedString(prop_label).Str(")").Str(code.get_traits().stmt_end);
            return true;
        }
        if (code.is_go())
        {
            // menubar.Append(menu.Ptr(), "&File"): the wrapper's menu append takes the
            // wxMenu handle and the title string. A stock id is not used here -- the bar title
            // comes from the menu's own label, which is what the wxMenuBar shows.
            code.ParentName().Function("Append(").NodeName().Str(".Ptr()").Comma();
            code.QuotedString(prop_label).EndFunction();
            return true;
        }
        if (code.is_fortran())
        {
            // menu_index = wx_menu_bar_append(menubar, menu, "&File") -- wx_menu_bar_append is a
            // function, so Fortran cannot discard its integer result (wx_menu_bar.f90:90). A stock
            // id is not used here: the bar title is the menu's own label.
            code.Str("menu_index = wx_menu_bar_append(").ParentName().Comma().NodeName().Comma();
            code.QuotedString(prop_label).EndFunction();
            return true;
        }
        if (code.is_typescript())
        {
            // menubar.Append(menu.ptr, createWxString("&File").ptr)
            code.ParentName().Function("Append(").NodeName().Str(".ptr, createWxString(");
            code.QuotedString(prop_label).Str(").ptr");
            code.EndFunction();
            return true;
        }
        if (code.is_luajit())
        {
            // menubar:Append(menu, "&File") -- the wrapper takes the menu wrapper and unwraps it
            // itself (wxmenubar_gen.lua:52). A stock id is not used here: the bar title comes from
            // the menu's own label, which is what the wxMenuBar shows.
            code.ParentName().Function("Append(").NodeName().Comma();
            code.QuotedString(prop_label).EndFunction();
            return true;
        }
        code.ParentName().Function("Append(").NodeName().Comma();
        if (node->as_string(prop_stock_id) != "none")
        {
            // Pass add_operator=false so no receiver is emitted: C++ gets the bare
            // wxGetStockLabel() call while Ruby converts it to Wx::get_stock_label().
            code.Function("wxGetStockLabel(", false).Add(prop_stock_id).Str(")");
        }
        else
        {
            code.QuotedString(prop_label);
        }
        code.EndFunction();
    }
    else if (parent_type == type_menubar_form)
    {
        // This branch is only valid for targets that supply the receiver implicitly: Python
        // via AddIfPython("self."), and C++ where the menu is appended from inside the
        // wxMenuBar-derived constructor so a bare Append() call resolves to this->Append().
        code.AddIfPython("self.");
        code.Add("Append(").NodeName().Comma().QuotedString(prop_label).EndFunction();
    }
    else if (code.is_cpp())
    {
        // The parent can disable generation of Bind by shutting off the context menu
        if (!parent->as_bool(prop_context_menu))
        {
            return true;
        }

        // The wxEVT_RIGHT_DOWN handler name is the parent node's name with an "OnContextMenu"
        // suffix, matching the wxEVT_CONTEXT_MENU handler name emitted by GenEvent() in
        // CtxMenuGenerator. The class qualifier is always the enclosing form's name.
        if (parent_type == type_form || parent_type == type_frame_form ||
            parent_type == type_panel_form || parent_type == type_wizard)
        {
            code << "Bind(wxEVT_RIGHT_DOWN, &" << node->get_FormName()
                 << "::" << node->get_ParentName(code.get_language()) << "OnContextMenu, this);";
        }
        else
        {
            code.ValidParentName().Function("Bind(wxEVT_RIGHT_DOWN, &")
                << node->get_FormName() << "::" << node->get_ParentName(code.get_language())
                << "OnContextMenu, this);";
        }
    }
    code.Eol(eol_if_needed);

    return true;
}

bool MenuGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/menu.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_menu.cpp
// ../../../wxWidgets/src/xrc/xh_menu.cpp

int MenuGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxMenu");

    ADD_ITEM_PROP(prop_label, "label")
    GenXrcBitmap(node, item, xrc_flags);

    return BaseGenerator::xrc_updated;
}

void MenuGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxMenuXmlHandler");
}

void MenuGenerator::ChangeEnableState(wxPropertyGridManager* prop_grid, NodeProperty* changed_prop)
{
    if (changed_prop->isProp(prop_stock_id))
    {
        const std::map<GenEnum::PropName, std::string_view>::const_iterator label_iter =
            map_PropNames.find(prop_label);
        if (label_iter == map_PropNames.end())
        {
            return;
        }

        if (auto* pg_setting = prop_grid->GetProperty(wxString(label_iter->second)); pg_setting)
        {
            pg_setting->Enable(changed_prop->as_string() == "none");
        }
    }
}

bool MenuGenerator::ModifyProperty(NodeProperty* prop, wxue::string_view value)
{
    if (prop->isProp(prop_stock_id))
    {
        if (value != "none")
        {
            auto undo_stock_id = std::make_shared<ModifyProperties>("Stock ID");
            undo_stock_id->addProperty(prop, value);
            // Only update the label when value names a known stock id; otherwise
            // wxGetStockLabel() would be called with a bogus id.
            if (const int stock_id = NodeCreation.get_ConstantAsInt(value.as_str()); stock_id > 0)
            {
                undo_stock_id->addProperty(prop->getNode()->get_PropPtr(prop_label),
                                           wxGetStockLabel(stock_id).utf8_string());
            }
            wxGetFrame().PushUndoAction(undo_stock_id);
            return true;
        }
    }
    return false;
}
