//////////////////////////////////////////////////////////////////////////
// Purpose:   Book page generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [11-07-2026]

#include <wx/aui/auibook.h>  // wxaui: wx advanced user interface - notebook
#include <wx/bookctrl.h>     // wxBookCtrlBase: common base class for wxList/Tree/Notebook

#include "code.h"            // Code -- Helper class for generating code
#include "ffi_names.h"       // GetFortran/Go/Julia/LuaJIT/Rust/TypeScriptParentRef
#include "gen_book_utils.h"  // Common Book utilities
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mockup_content.h"  // MockupContent -- Mockup of a form's contents
#include "mockup_parent.h"   // MockupParent -- Top-level MockUp Parent window
#include "node.h"            // Node class
#include "utils.h"           // Utility functions that work with properties

#include "pugixml.hpp"  // xml read/write/create/process

#include "gen_book_page.h"

// Helper for computing the page image index by iterating sibling nodes
// Called by: ConstructionCode, AddAuiNotebookPage
static int GetPageImageIndex(Node* node, Node* node_parent)
{
    int idx_image = -1;
    for (const auto& child: node_parent->get_ChildNodePtrs())
    {
        if (child.get() == node)
        {
            if (idx_image < 0)
            {
                idx_image = 0;
            }
            break;
        }
        if (child->HasValue(prop_bitmap))
        {
            if (idx_image < 0)
            {
                idx_image = 0;
            }
            ++idx_image;
        }
    }
    return idx_image;
}

// Helper for adding a page to a wxBookCtrlBase (notebook, listbook, choicebook, etc.)
// Called by: CreateMockup
static void AddBookCtrlPage(Node* node, wxPanel* widget, Node* node_parent, wxBookCtrlBase* book)
{
    if (node->HasValue(prop_bitmap) &&
        (node_parent->as_bool(prop_display_images) || node_parent->is_Gen(gen_wxToolbook)))
    {
        int idx_image = -1;
        for (const auto& child: node_parent->get_ChildNodePtrs())
        {
            if (child.get() == node)
            {
                if (idx_image < 0)
                {
                    idx_image = 0;
                }
                break;
            }
            if (child->HasValue(prop_bitmap))
            {
                if (idx_image < 0)
                {
                    idx_image = 0;
                }
                ++idx_image;
            }
        }

        book->AddPage(widget, node->as_wxString(prop_label), false, idx_image);
    }
    else
    {
        book->AddPage(widget, node->as_wxString(prop_label), node->as_bool(prop_select));
    }
}

// Helper for adding a page to a wxAuiNotebook
// Called by: CreateMockup
static void AddAuiNotebookPage(Node* node, wxPanel* widget, Node* node_parent, wxObject* parent)
{
    wxAuiNotebook* aui_book = wxDynamicCast(parent, wxAuiNotebook);
    if (aui_book)
    {
        if (node->HasValue(prop_bitmap) && node_parent->as_bool(prop_display_images))
        {
            const int idx_image = GetPageImageIndex(node, node_parent);

            aui_book->AddPage(widget, node->as_wxString(prop_label), false, idx_image);
        }
        else
        {
            aui_book->AddPage(widget, node->as_wxString(prop_label), node->as_bool(prop_select));
        }
    }
}

wxObject* BookPageGenerator::CreateMockup(Node* node, wxObject* parent)
{
    Node* node_parent = node->get_Parent();

    wxPanel* widget =
        new wxPanel(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                    DlgSize(node, prop_size), GetStyleInt(node));

    if (auto* book = wxDynamicCast(parent, wxBookCtrlBase); book)
    {
        AddBookCtrlPage(node, widget, node_parent, book);
    }
    else
    {
        AddAuiNotebookPage(node, widget, node_parent, parent);
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool BookPageGenerator::ConstructionCode(Code& code)
{
    Node* node = code.node();

    // A book page is a wxPanel handed to its book with AddPage(). The six kwxFFI lanes construct
    // it through the per-language factory and add it through the book's four-argument member:
    // wx_book_ctrl_base_add_page (wx_book_ctrl_base.f90:254), wxPanel plus add_page
    // (wxpanel_gen.jl:3, wxnotebook_gen.jl:115), wx_classes.wxPanel.Create plus AddPage
    // (wxpanel_gen.lua:22, wxnotebook_gen.lua:104), wx.NewPanel plus AddPage (panel_gen.go:29,
    // notebook_gen.go:106), Panel::new_full plus add_page (panel.rs:66, notebook.rs:162),
    // createWxPanel plus AddPage (wxPanel_gen.ts:52, wxNotebook_gen.ts:107).
    //
    // A page of a wxPropertySheetDialog is parented to the dialog's book control, not to the dialog
    // itself, and the FFI wrappers reach it through a GetBookCtrl() member the emitters do not
    // express yet. That shape is left on the generic path rather than emitting a wrong parent.
    if (code.is_ffi() && !node->get_Parent()->is_Gen(gen_wxPropertySheetDialog))
    {
        // The fourth argument is the page image index (-1 means no image); the third is `select`,
        // which every FFI member takes as an explicit argument even when it is the default false.
        const bool has_image =
            node->HasValue(prop_bitmap) && (node->get_Parent()->as_bool(prop_display_images) ||
                                            node->get_Parent()->is_Gen(gen_wxToolbook));
        const int image_index = has_image ? GetPageImageIndex(node, node->get_Parent()) : -1;

        if (code.is_fortran())
        {
            // page = wx_panel_create(notebook, wxID_ANY(), -1, -1, -1, -1, wxTAB_TRAVERSAL())
            code.NodeName().Str(" = wx_panel_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            GenFortranWindowPosSizeStyleArgs(code, "wxTAB_TRAVERSAL()");
            code.EndFunction();

            // wx_book_ctrl_base_add_page is a function returning a logical
            // (wx_book_ctrl_base.f90:254), and Fortran cannot discard a function result. A BLOCK
            // construct scopes the result local without touching the form-wide declaration
            // collector -- the same shape gen_text_ctrl.cpp uses for wx_text_ctrl_set_hint.
            code.Eol()
                .Str("block")
                .Eol()
                .Tab()
                .Str("logical :: page_added")
                .Eol()
                .Tab()
                .Str("page_added = wx_book_ctrl_base_add_page(")
                .NodeName(node->get_Parent())
                .Comma()
                .NodeName()
                .Comma()
                .QuotedString(prop_label)
                .Comma()
                .TrueFalseIf(prop_select)
                .Comma()
                .itoa(image_index)
                .Str(")")
                .Eol()
                .Str("end block");
            return true;
        }

        if (code.is_julia())
        {
            // page = wxPanel(notebook, KwxFFI.ID_ANY(), -1, -1, -1, -1, KwxFFI.TAB_TRAVERSAL())
            code.AddAuto().NodeName().Str(" = wxPanel(").Str(GetJuliaParentRef(node)).Comma();
            code.Str(GetJuliaIdExpression(node));
            GenJuliaWindowPosSizeStyleArgs(code, "KwxFFI.TAB_TRAVERSAL()");
            code.EndFunction();

            // add_page(notebook, page, "text", false, -1) -- receiver first, no bang (it returns
            // Bool: wxnotebook_gen.jl:115).
            code.Eol()
                .Str("add_page(")
                .NodeName(node->get_Parent())
                .Comma()
                .NodeName()
                .Comma()
                .QuotedString(prop_label)
                .Comma()
                .TrueFalseIf(prop_select)
                .Comma()
                .itoa(image_index)
                .EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            // local page = wx_classes.wxPanel.Create(notebook, wx.ID_ANY, -1, -1, -1, -1,
            //     wx.TAB_TRAVERSAL)
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxPanel.Create(")
                .Str(GetLuaJITParentRef(node))
                .Comma();
            code.Str(GetLuaJITIdExpression(node));
            GenLuaJITWindowPosSizeStyleArgs(code, "wx.TAB_TRAVERSAL");
            code.EndFunction();

            // notebook:AddPage(page, "text", false, -1) -- colon call (wxnotebook_gen.lua:104).
            code.Eol()
                .NodeName(node->get_Parent())
                .Str(":AddPage(")
                .NodeName()
                .Comma()
                .QuotedString(prop_label)
                .Comma()
                .TrueFalseIf(prop_select)
                .Comma()
                .itoa(image_index)
                .EndFunction();
            return true;
        }

        if (code.is_go())
        {
            // page := wx.NewPanel(notebook.Ptr(), wx.ID_ANY, -1, -1, -1, -1, wx.TAB_TRAVERSAL)
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxPanel"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            GenGoWindowPosSizeStyleArgs(code, "wxTAB_TRAVERSAL");
            code.EndFunction();

            // notebook.AddPage(page.Ptr(), "text", false, -1) -- four arguments; the emitted
            // two-argument call did not match Notebook.AddPage (notebook_gen.go:106).
            code.Eol()
                .NodeName(node->get_Parent())
                .Str(".AddPage(")
                .NodeName()
                .Str(".Ptr(), ")
                .QuotedString(prop_label)
                .Comma()
                .TrueFalseIf(prop_select)
                .Comma()
                .itoa(image_index)
                .EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            // let page = Panel::new_full(&notebook, constants::ID_ANY(),
            //     wx::support::Rect::default(), constants::TAB_TRAVERSAL());
            // The full builder is used so the page carries its declared style (panel.rs:66); the
            // short `new` builder hard-codes style 0. The Rect path is spelled in full because the
            // generated module does not import it.
            std::string style_expression;
            if (node->HasValue(prop_style))
            {
                style_expression = GetRustFlagExpression(node, node->as_string(prop_style));
            }
            if (node->HasValue(prop_window_style))
            {
                const std::string window_style =
                    GetRustFlagExpression(node, node->as_string(prop_window_style));
                if (window_style != "0")
                {
                    if (style_expression.empty() || style_expression == "0")
                    {
                        style_expression = window_style;
                    }
                    else
                    {
                        style_expression += " | " + window_style;
                    }
                }
            }
            if (style_expression.empty())
            {
                style_expression = "0";
            }

            code.Str("let ").NodeName();
            code.Str(" = ").Str(GetRustFactoryName("wxPanel")).Str("::new_full(");
            code.Str(GetRustParentRef(node)).Str(", ");
            if (node->HasValue(prop_id))
            {
                std::string id_name(node->as_string(prop_id));
                if (id_name.starts_with("wx"))
                {
                    id_name.erase(0, 2);
                }
                code.Str(code.FfiConstant(id_name));
            }
            else
            {
                code.Str("constants::ID_ANY()");
            }
            code.Str(", wx::support::Rect::default(), ").Str(style_expression);
            code.EndFunction();

            // notebook.add_page(&page, "text", false, -1) (notebook.rs:162).
            code.Eol()
                .NodeName(node->get_Parent())
                .Str(".add_page(&")
                .NodeName()
                .Str(", ")
                .QuotedString(prop_label)
                .Comma()
                .TrueFalseIf(prop_select)
                .Comma()
                .itoa(image_index)
                .EndFunction();
            return true;
        }

        if (code.is_typescript())
        {
            // const page = createWxPanel(notebook.ptr, ID_ANY, -1, -1, -1, -1, TAB_TRAVERSAL)!
            code.Str("const ").NodeName();
            code.Str(" = ")
                .Str(GetTypeScriptFactoryName("wxPanel"))
                .Str("(")
                .Str(GetTypeScriptParentRef(node))
                .Str(", ");
            if (code.HasValue(prop_id))
            {
                code.Add(prop_id);
            }
            else
            {
                code.Add("wxID_ANY");
            }
            GenTypeScriptWindowPosSizeStyleArgs(code, "TAB_TRAVERSAL");
            code.Str(")!").Str(code.get_traits().stmt_end);

            // notebook.AddPage(page.ptr, "text", false, -1) (wxNotebook_gen.ts:107).
            code.Eol()
                .NodeName(node->get_Parent())
                .Str(".AddPage(")
                .NodeName()
                .Str(".ptr, ")
                .QuotedString(prop_label)
                .Comma()
                .TrueFalseIf(prop_select)
                .Comma()
                .itoa(image_index)
                .EndFunction();
            return true;
        }
    }

    code.AddAuto().NodeName().CreateClass();

    if (node->get_Parent()->is_Gen(gen_wxPropertySheetDialog))
    {
        if (code.is_ruby())
        {
            // wxRuby will fail if the empty () is included.
            code.Str("get_book_ctrl");
        }
        else
        {
            code.FormFunction("GetBookCtrl()");
        }
    }
    else
    {
        code.ValidParentName();
    }
    code.Comma().as_string(prop_id);
    code.PosSizeFlags();
    if (node->get_Parent()->is_Gen(gen_wxPropertySheetDialog))
    {
        // Break out the close parenthesis so that the Ruby code can remove the () entirely.
        if (code.is_ruby())
        {
            code.Eol().Str("get_book_ctrl");
        }
        else
        {
            code.Eol().FormFunction("GetBookCtrl()");
        }
        code.Function("AddPage(").NodeName().Comma().QuotedString(prop_label);
    }
    else
    {
        code.Eol().ParentName().Function("AddPage(").NodeName().Comma().QuotedString(prop_label);
    }

    // Default is false, so only add parameter if it is true.
    if (code.IsTrue(prop_select))
    {
        code.Comma().True();
    }

    if (node->HasValue(prop_bitmap) && (node->get_Parent()->as_bool(prop_display_images) ||
                                        node->get_Parent()->is_Gen(gen_wxToolbook)))
    {
        const int idx_image = GetPageImageIndex(node, node->get_Parent());
        if (!node->as_bool(prop_select))
        {
            code.Comma().False();
        }
        code.Comma() << idx_image;
    }
    code.EndFunction();

    return true;
}

bool BookPageGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/panel.h>", set_src, set_hdr);
    return true;
}

// ../../build/_deps/wxwidgets-src/src/xrc/xh_bookctrlbase.cpp

int BookPageGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    pugi::xml_node item = InitializeXrcObject(node, object);

    wxue::string page_type;
    if (node->get_Parent()->is_Gen(gen_wxNotebook) || node->get_Parent()->is_Gen(gen_wxAuiNotebook))
    {
        page_type = "notebookpage";
    }
    else if (node->get_Parent()->is_Gen(gen_wxChoicebook))
    {
        page_type = "choicebookpage";
    }
    else if (node->get_Parent()->is_Gen(gen_wxListbook))
    {
        page_type = "listbookpage";
    }
    else if (node->get_Parent()->is_Gen(gen_wxSimplebook))
    {
        page_type = "simplebookpage";
    }
    else if (node->get_Parent()->is_Gen(gen_wxToolbook))
    {
        page_type = "toolbookpage";
    }
    else if (node->get_Parent()->is_Gen(gen_wxPropertySheetDialog))
    {
        page_type = "propertysheetpage";
    }
    else
    {
        FAIL_MSG(
            "BookPageGenerator needs to know what to call the pages to pass to the XRC handler.");
    }

    GenXrcObjectAttributes(node, item, page_type);
    // if (depth > 0)
    // item.append_child("depth").text().set(depth);
    GenXrcBitmap(node, item, xrc_flags);

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_select, "selected")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    pugi::xml_node panel = item.append_child("object");
    panel.append_attribute("class").set_value("wxPanel");
    panel.append_attribute("name").set_value(node->as_string(prop_var_name));
    panel.append_child("style").text().set("wxTAB_TRAVERSAL");

    return BaseGenerator::xrc_sizer_item_created;
}

void BookPageGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxBookCtrlXmlHandlerBase");
}
