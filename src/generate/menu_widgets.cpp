/////////////////////////////////////////////////////////////////////////////
// Purpose:   Menu component classes
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [10-03-2026]

#include <wx/menu.h>      // wxMenu and wxMenuBar classes
#include <wx/sizer.h>     // provide wxSizer class for layout
#include <wx/statline.h>  // wxStaticLine class interface
#include <wx/stattext.h>  // wxStaticText base header

#include <array>  // std::to_array

#include "ffi_names.h"                   // GetGoFormReceiver
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "mockup_parent.h"               // Top-level MockUp Parent window
#include "node.h"                        // Node class
#include "node_creator.h"                // NodeCreator -- NodeCreator class
#include "utils.h"                       // Utility functions that work with properties
#include "write_code.h"                  // Write code to Scintilla or file
#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "menu_widgets.h"

//////////////////////////////////////////  MenuBarBase  //////////////////////////////////////////

wxObject* MenuBarBase::CreateMockup(Node* node, wxObject* parent)
{
    // A real wxMenubar requires a frame window, which we don't have in the Mockup panel.
    // Instead, we create a panel with static text for each top level menu. If the user clicks
    // on one of the static text controls, then we locate which child menu node contains that
    // label and then create a Popup menu to display it.

    auto* panel = new wxPanel(wxStaticCast(parent, wxWindow));
    auto* sizer = new wxBoxSizer(wxHORIZONTAL);

    if (node->is_Gen(gen_PopupMenu))
    {
        auto* label = new wxStaticText(panel, wxID_ANY, node->as_wxString(prop_class_name));
        sizer->Add(label, wxSizerFlags().Border(wxALL));
        label->Bind(wxEVT_LEFT_DOWN, &MenuBarBase::OnLeftMenuClick, this);
    }
    else
    {
        for (const auto& child: node->get_ChildNodePtrs())
        {
            wxString label;
            if (child->as_string(prop_stock_id) != "none")
            {
                label = wxGetStockLabel(
                    NodeCreation.get_ConstantAsInt(child->as_string(prop_stock_id)));
            }
            else
            {
                label = child->as_wxString(prop_label);
            }
            auto* menu_name = new wxStaticText(panel, wxID_ANY, label);
            sizer->Add(menu_name, wxSizerFlags().Border(wxALL));
            menu_name->Bind(wxEVT_LEFT_DOWN, &MenuBarBase::OnLeftMenuClick, this);
        }
    }

    panel->SetSizerAndFit(sizer);

    m_node_menubar = node;
    return panel;
}

void MenuBarBase::OnLeftMenuClick(wxMouseEvent& event)
{
    // To simulate what a real wxMenuBar would do, we get the label from the static text
    // control, find the matching child, and create a popup menu based on that child.

    const wxStaticText* menu_label = wxStaticCast(event.GetEventObject(), wxStaticText);
    const wxue::string text = menu_label->GetLabel().utf8_string();

    Node* menu_node = nullptr;

    if (m_node_menubar->is_Gen(gen_PopupMenu))
    {
        menu_node = m_node_menubar;
    }
    else
    {
        for (const auto& child: m_node_menubar->get_ChildNodePtrs())
        {
            wxString label;
            if (child->as_string(prop_stock_id) != "none")
            {
                label = wxGetStockLabel(
                    NodeCreation.get_ConstantAsInt(child->as_string(prop_stock_id)));
            }
            else
            {
                label = child->as_wxString(prop_label);
            }
            if (label.utf8_string() == text)
            {
                menu_node = child.get();
                break;
            }
        }
    }
    ASSERT_MSG(menu_node, "menu label and static text label don't match!");

    if (!menu_node)
    {
        return;
    }

    wxMenu* popup_menu = MakeSubMenu(menu_node);
    // wxWindow::PopupMenu runs a modal loop and does not return until the menu has been
    // dismissed, so it is safe to delete popup_menu immediately after the call returns.
    getMockup()->PopupMenu(popup_menu);
    delete popup_menu;
}

wxMenu* MenuBarBase::MakeSubMenu(Node* menu_node)
{
    auto* sub_menu = new wxMenu;

    for (const auto& menu_item: menu_node->get_ChildNodePtrs())
    {
        if (menu_item->is_Type(type_submenu))
        {
            wxMenu* result = MakeSubMenu(menu_item.get());
            wxMenuItem* item = sub_menu->AppendSubMenu(result, menu_item->as_wxString(prop_label));
            if (menu_item->as_bool(prop_disabled))
            {
                item->Enable(false);
            }
            if (menu_item->HasValue(prop_bitmap))
            {
                item->SetBitmap(menu_item->as_wxBitmapBundle(prop_bitmap));
            }
        }
        else if (menu_item->is_Gen(gen_separator))
        {
            sub_menu->AppendSeparator();
        }
        else
        {
            wxue::string menu_label = menu_item->as_string(prop_label);
            const wxue::string shortcut = menu_item->as_string(prop_shortcut);
            if (!shortcut.empty())
            {
                menu_label << "\t" << shortcut;
            }

            // If the user specified a stock ID, then we need to use that id in order to have
            // wxWidgets generate the label and bitmap.

            int menu_id = wxID_ANY;
            if (menu_item->as_string(prop_id) != "wxID_ANY" &&
                menu_item->as_string(prop_id).starts_with("wxID_"))
            {
                menu_id = NodeCreation.get_ConstantAsInt(menu_item->as_string(prop_id), wxID_ANY);
            }

            // node->as_int() resolves option-typed properties via
            // NodeCreation.get_ConstantAsInt(), and prop_kind is type_option, so
            // wxITEM_CHECK/wxITEM_RADIO map to their integer values here.
            auto* item =
                new wxMenuItem(sub_menu, menu_id, menu_label, menu_item->as_wxString(prop_help),
                               (wxItemKind) menu_item->as_int(prop_kind));

            if (menu_item->HasValue(prop_bitmap))
#if !defined(__WXMSW__)
            {
                item->SetBitmap(menu_item->as_wxBitmapBundle(prop_bitmap));
            }
#else  // defined(__WXMSW__)
            {
                if (menu_item->HasValue(prop_unchecked_bitmap))
                {
                    const wxBitmapBundle unchecked =
                        menu_item->as_wxBitmapBundle(prop_unchecked_bitmap);
                    item->SetBitmaps(menu_item->as_wxBitmapBundle(prop_bitmap), unchecked);
                }
                else
                {
                    item->SetBitmap(menu_item->as_wxBitmapBundle(prop_bitmap));
                }
            }
            else
            {
                if (menu_item->HasValue(prop_unchecked_bitmap))
                {
                    item->SetBitmaps(wxNullBitmap,
                                     menu_item->as_wxBitmapBundle(prop_unchecked_bitmap));
                }
            }
#endif

            sub_menu->Append(item);

            if (item->GetKind() == wxITEM_CHECK && menu_item->as_bool(prop_checked))
            {
                item->Check(true);
            }

            if (menu_item->as_bool(prop_disabled))
            {
                item->Enable(false);
            }
        }
    }

    return sub_menu;
}

///////////////////////////////////////  MenuBarGenerator ////////////////////////////////////////

bool MenuBarGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // menubar = wx_menu_bar_create(0) -- the kwxFortran factory takes the style
        // (wx_menu_bar.f90:108). The menu tree is appended by AfterChildrenCode().
        code.NodeName().Str(" = wx_menu_bar_create(");
        if (code.HasValue(prop_style))
        {
            code.Add(prop_style);
        }
        else
        {
            code.Str("0");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let menubar = MenuBar::new(); -- the wrapper's short constructor takes no style.
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxMenuBar")).Str("::new()");
        code.Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_julia())
    {
        // menubar = wxMenuBar(0) -- the kwxJulia factory takes the style
        // (wxmenubar_gen.jl:3). The menu tree is appended by AfterChildrenCode().
        code.AddAuto().NodeName().Str(" = wxMenuBar(");
        if (code.HasValue(prop_style))
        {
            code.Add(prop_style);
        }
        else
        {
            code.Str("0");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // menubar = wx_classes.wxMenuBar.Create(0) -- the kwxLuaJIT module table factory takes
        // the style (wxmenubar_gen.lua:22). The menu tree is appended by AfterChildrenCode().
        code.Str("local ").NodeName().Str(" = wx_classes.wxMenuBar.Create(");
        if (code.HasValue(prop_style))
        {
            code.Str(GetLuaJITFlagExpression(code.node(), code.node()->as_string(prop_style)));
        }
        else
        {
            code.Str("0");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // kwxGO: menubar := wx.NewMenuBar(style). The menu tree is appended by AfterChildrenCode().
        code.NodeName().Str(" := wx.NewMenuBar(");
        if (code.HasValue(prop_style))
        {
            code.Add(prop_style);
        }
        else
        {
            code.Str("0");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const menubar = createWxMenuBar(0)!
        code.Str("const ").NodeName();
        code.Str(" = createWxMenuBar(");
        if (code.HasValue(prop_style))
        {
            code.Add(prop_style);
        }
        else
        {
            code.Str("0");
        }
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    if (code.HasValue(prop_style))
    {
        code.Add(code.node()->as_string(prop_style));
    }
    code.EndFunction();

    return true;
}

bool MenuBarGenerator::AfterChildrenCode(Code& code)
{
    if (code.is_fortran())
    {
        // call wx_frame_set_menu_bar(form_window, menubar) -- receiver first (wx_frame.f90:303).
        code.Eol()
            .Str("call wx_frame_set_menu_bar(")
            .Str(GetFortranFormVar(code.node()->get_Form()))
            .Comma()
            .NodeName()
            .EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // set_menu_bar!(frame, menubar) -- the wrapper takes the frame first
        // (wxframe_gen.jl:198).
        code.Eol()
            .Str("set_menu_bar!(")
            .Str(GetJuliaFormVar(code.node()->get_Form()))
            .Comma()
            .NodeName()
            .EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // state.frame.SetMenuBar(menubar.Ptr()) -- the wrapper method takes the native handle.
        code.Eol()
            .Str(GetGoFormReceiver(code.node()->get_Form()))
            .Str(".SetMenuBar(")
            .NodeName()
            .Str(".Ptr()")
            .EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // frame.SetMenuBar(menubar.ptr) -- the wrapper method takes the native handle.
        code.Eol()
            .Str(GetTypeScriptFormVar(code.node()->get_Form()))
            .Str(".SetMenuBar(")
            .NodeName()
            .Str(".ptr")
            .EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // frame.set_menu_bar(&menubar); -- Frame::set_menu_bar takes &impl WxMenuBar
        // (frame.rs:245).
        code.Eol()
            .Str(GetRustFormVar(code.node()->get_Form()))
            .Str(".set_menu_bar(&")
            .NodeName()
            .Str(")")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_luajit())
    {
        // frame:SetMenuBar(menubar) -- the wrapper takes the menu-bar wrapper and unwraps it
        // itself (wxframe_gen.lua:161).
        code.Eol()
            .Str(GetLuaJITFormVar(code.node()->get_Form()))
            .Function("SetMenuBar(")
            .NodeName()
            .EndFunction();
        return true;
    }

    code.Eol().FormFunction("SetMenuBar(").NodeName().EndFunction();
    return true;
}

// MenuBarGenerator::ConstructionCode() emits only the style (when set); the SetMenuBar() attach
// happens in AfterChildrenCode(). A menu bar's labels live on its wxMenu children.
auto MenuBarGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_style,
    });
    return handled;
}

bool MenuBarGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                   std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/menu.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_menu.cpp
// ../../../wxWidgets/src/xrc/xh_menu.cpp

int MenuBarGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = (node->get_Parent() && node->get_Parent()->is_Sizer()) ?
                           BaseGenerator::xrc_sizer_item_created :
                           BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxMenuBar");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void MenuBarGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxMenuBarXmlHandler");
}

//////////////////////////////////////////  MenuBarFormGenerator
/////////////////////////////////////////////

bool MenuBarFormGenerator::ConstructionCode(Code& code)
{
    if (code.is_cpp())
    {
        code.as_string(prop_class_name).Str("::").as_string(prop_class_name);
        code.Str("(long style) : ");
        if (code.HasValue(prop_subclass))
        {
            code.as_string(prop_subclass);
        }
        else
        {
            code.Str("wxMenuBar");
        }
        code.Str("(style)\n{");
    }
    else
    {
        code.Add("class ").NodeName().Add("(wx.MenuBar):\n");
        code.Eol().Tab().Add("def __init__(self, style=").Style();
        code.Str("):");
        code.Indent(3);
        code.Eol() += "wx.MenuBar.__init__(self, style)";
        code.ResetIndent();
    }

    return true;
}

bool MenuBarFormGenerator::HeaderCode(Code& code)
{
    code.NodeName().Str("(long style = ").Style().EndFunction();

    return true;
}

bool MenuBarFormGenerator::BaseClassNameCode(Code& code)
{
    if (code.HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += "wxMenuBar";
    }

    return true;
}

bool MenuBarFormGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/menu.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_menu.cpp
// ../../../wxWidgets/src/xrc/xh_menu.cpp

int MenuBarFormGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = (node->get_Parent() && node->get_Parent()->is_Sizer()) ?
                           BaseGenerator::xrc_sizer_item_created :
                           BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxMenuBar");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void MenuBarFormGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxMenuBarXmlHandler");
}

//////////////////////////////////////////  PopupMenuGenerator
/////////////////////////////////////////////

bool PopupMenuGenerator::ConstructionCode(Code& code)
{
    if (code.is_cpp())
    {
        code.as_string(prop_class_name).Str("::").as_string(prop_class_name);
        code.Str("() : ");
        if (code.HasValue(prop_subclass))
        {
            code.as_string(prop_subclass);
        }
        else
        {
            code.Str("wxMenu");
        }
        code.Str("()\n{");
    }
    else
    {
        code.Add("class ").NodeName().Add("(wx.Menu):\n");
        code.Eol().Tab().Add("def __init__(self");
        code.Str("):");
        code.Indent(3);
        code.Eol() += "wx.Menu.__init__(self)";
        code.ResetIndent();
    }

    return true;
}

bool PopupMenuGenerator::HeaderCode(Code& code)
{
    code.NodeName().Str("(").EndFunction();

    return true;
}

bool PopupMenuGenerator::BaseClassNameCode(Code& code)
{
    if (code.HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += "wxMenu";
    }

    return true;
}

bool PopupMenuGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/menu.h>", set_src, set_hdr);

    return true;
}

//////////////////////////////////////////  SeparatorGenerator
/////////////////////////////////////////////

bool SeparatorGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // call wx_menu_append_separator(menu) -- receiver first, a subroutine (wx_menu.f90:260).
        code.Str("call wx_menu_append_separator(").ParentName().EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // append_separator!(menu) -- receiver first (wxmenu_gen.jl:159). The parent is the wxMenu
        // (or submenu) local; a popup menu parent has no generated local in the kwx languages.
        code.Str("append_separator!(").ParentName().EndFunction();
        return true;
    }

    if (code.node()->get_Parent()->is_Gen(gen_PopupMenu))
    {
        code.FormFunction("AppendSeparator(").EndFunction();
    }
    else
    {
        code.ParentName().Function("AppendSeparator(").EndFunction();
    }

    return true;
}

bool SeparatorGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/menu.h>", set_src, set_hdr);

    return true;
}

int SeparatorGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t /* xrc_flags */)
{
    pugi::xml_node item = InitializeXrcObject(node, object);
    GenXrcObjectAttributes(node, item, "separator");
    return BaseGenerator::xrc_updated;
}
