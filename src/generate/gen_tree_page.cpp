//////////////////////////////////////////////////////////////////////////
// Purpose:   Tree page generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [11-07-2026]

#include <wx/bookctrl.h>          // wxBookCtrlBase: common base class for wxList/Tree/Notebook
#include <wx/propgrid/manager.h>  // wxPropertyGridManager
#include <wx/treebook.h>          // wxTreebook: wxNotebook-like control presenting pages in a tree

#include "code.h"            // Code -- Helper class for generating code
#include "ffi_names.h"       // FfiLocalName, GetFortran/Julia/LuaJIT/Go/Rust/TypeScriptParentRef
#include "gen_book_utils.h"  // Common Book utilities
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mockup_content.h"  // MockupContent -- Mockup of a form's contents
#include "mockup_parent.h"   // MockupParent -- Top-Level MockUp Parent window
#include "node.h"            // Node class
#include "utils.h"           // Utility functions that work with properties

#include "pugixml.hpp"  // xml read/write/create/process

#include "gen_tree_page.h"

// A TreePage is always created as a child of the wxTreebook window, regardless of how deeply the
// pages are nested in our node tree.
static Node* Get_OwnerTreebook(Node* node)
{
    for (Node* parent = node->get_Parent(); parent; parent = parent->get_Parent())
    {
        if (parent->is_Gen(gen_wxTreebook))
        {
            return parent;
        }
    }
    return nullptr;
}

// Returns the wxTreebook page index for node. Pages are added depth-first, so the index is
// the number of TreePage nodes that precede node in a depth-first walk of the owning treebook.
static int GetTreebookPageIndex(Node* node)
{
    Node* treebook = Get_OwnerTreebook(node);
    if (!treebook)
    {
        return -1;
    }

    int page_index = 0;
    bool found = false;

    auto walk_tree = [&](Node* parent, auto&& self) -> void
    {
        for (const auto& child: parent->get_ChildNodePtrs())
        {
            if (child.get() == node)
            {
                found = true;
                return;
            }
            if (child->is_Type(type_treepage))
            {
                ++page_index;
                self(child.get(), self);
                if (found)
                {
                    return;
                }
            }
        }
    };

    walk_tree(treebook, walk_tree);

    return found ? page_index : -1;
}

// Returns true if node has at least one direct child that is a TreePage.
static bool HasTreebookSubPage(const Node* node)
{
    for (const auto& child: node->get_ChildNodePtrs())
    {
        if (child->is_Type(type_treepage))
        {
            return true;
        }
    }
    return false;
}

// Helper for adding a page as a sub-page of a wxTreebook
// Called by: CreateMockup
bool TreePageGenerator::AddTreebookSubPage(Node* node, wxPanel* widget, Node* /* node_parent */)
{
    Node* treebook = Get_OwnerTreebook(node);
    ASSERT(treebook);
    if (!treebook)
    {
        return false;
    }

    wxObject* parent_obj = getMockup()->GetMockupContent()->Get_wxObject(treebook);
    ASSERT(parent_obj);
    if (!parent_obj)
    {
        return false;
    }

    wxTreebook* tree = wxDynamicCast(parent_obj, wxTreebook);
    if (!tree)
    {
        FAIL_MSG("AddTreebookSubPage: parent_obj is not a wxTreebook");
        return false;
    }

    if (node->HasValue(prop_bitmap) && isBookDisplayImages(node))
    {
        tree->AddSubPage(widget, node->as_wxString(prop_label), false, GetTreebookImageIndex(node));
    }
    else
    {
        tree->AddSubPage(widget, node->as_wxString(prop_label), false, -1);
    }

    return true;
}

wxObject* TreePageGenerator::CreateMockup(Node* node, wxObject* parent)
{
    (std::ignore) = parent;  // the real wx parent is always the owning wxTreebook

    Node* treebook = Get_OwnerTreebook(node);
    ASSERT(treebook);
    if (!treebook)
    {
        return nullptr;
    }

    const wxObject* treebook_window = getMockup()->GetMockupContent()->Get_wxObject(treebook);
    ASSERT(treebook_window);
    if (!treebook_window)
    {
        return nullptr;
    }

    wxPanel* widget =
        new wxPanel(wxStaticCast(treebook_window, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                    DlgSize(node, prop_size), GetStyleInt(node));

    if (node->get_Parent()->is_Type(type_treepage))
    {
        if (!AddTreebookSubPage(node, widget, node->get_Parent()))
        {
            delete widget;
            return nullptr;
        }
    }
    else
    {
        wxBookCtrlBase* book = wxDynamicCast(treebook_window, wxBookCtrlBase);
        ASSERT(book);
        if (!book)
        {
            delete widget;
            return nullptr;
        }

        if (node->HasValue(prop_bitmap) && isBookDisplayImages(node))
        {
            book->AddPage(widget, node->as_wxString(prop_label), false,
                          GetTreebookImageIndex(node));
        }
        else
        {
            book->AddPage(widget, node->as_wxString(prop_label), node->as_bool(prop_select));
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool TreePageGenerator::ConstructionCode(Code& code)
{
    Node* node = code.node();
    const bool is_display_images = isBookDisplayImages(node);
    const bool is_sub_page = node->get_Parent()->is_Type(type_treepage);

    // A TreePage is a wxPanel handed to its owning wxTreebook with AddPage() -- or AddSubPage()
    // when it is nested inside another TreePage. The six kwxFFI lanes construct it through the
    // per-language panel factory and add it through the treebook member the wrapper declares:
    // wx_panel_create + wx_treebook_add_page/_add_sub_page (wx_panel.f90:37,
    // wx_treebook.f90:55/68), wxPanel + add_page/add_sub_page (wxpanel_gen.jl:3,
    // wxtreebook_gen.jl:18/30), wx_classes.wxPanel.Create + AddPage/AddSubPage (wxpanel_gen.lua:22,
    // wxtreebook_gen.lua:32/39), wx.NewPanel + AddPage/AddSubPage (panel_gen.go:29,
    // treebook_gen.go:25/31), Panel::new_full + add_page/add_sub_page (panel.rs:66,
    // treebook.rs:64/69) and createWxPanel + AddPage/AddSubPage (wxPanel_gen.ts:52,
    // wxTreebook_gen.ts:23/33).
    //
    // The parent is always the owning wxTreebook, never the node's direct parent (which is another
    // TreePage when nested) and never ValidParentName(), which has no FFI spelling for a book page
    // and emitted an empty first argument.
    if (code.is_ffi())
    {
        const Node* treebook = Get_OwnerTreebook(node);
        ASSERT(treebook);
        if (!treebook)
        {
            return false;
        }

        const bool has_image = node->HasValue(prop_bitmap) && is_display_images;
        const int image_index = has_image ? GetTreebookImageIndex(node) : -1;
        const std::string treebook_name = FfiLocalName(treebook, code.get_language());

        if (code.is_fortran())
        {
            // page = wx_panel_create(treebook, wxID_ANY(), -1, -1, -1, -1, wxTAB_TRAVERSAL())
            code.NodeName().Str(" = wx_panel_create(").Str(treebook_name);
            code.Comma().Str(GetFortranIdExpression(node));
            GenFortranWindowPosSizeStyleArgs(code, "wxTAB_TRAVERSAL()");
            code.EndFunction();

            // wx_treebook_add_page / _add_sub_page return a logical (wx_treebook.f90:55/68), and
            // Fortran cannot discard a function result. A BLOCK construct scopes the result local
            // without the form-wide declaration collector -- the shape gen_book_page.cpp uses.
            code.Eol().Str("block").Eol().Tab().Str("logical :: page_added").Eol().Tab();
            code.Str(is_sub_page ? "page_added = wx_treebook_add_sub_page(" :
                                   "page_added = wx_treebook_add_page(");
            code.Str(treebook_name).Comma().NodeName().Comma().QuotedString(prop_label);
            code.Comma().TrueFalseIf(prop_select).Comma().itoa(image_index).Str(")");
            code.Eol().Str("end block");
            return true;
        }

        if (code.is_julia())
        {
            // page = wxPanel(treebook, KwxFFI.ID_ANY(), -1, -1, -1, -1, KwxFFI.TAB_TRAVERSAL())
            code.AddAuto().NodeName().Str(" = wxPanel(").Str(treebook_name).Comma();
            code.Str(GetJuliaIdExpression(node));
            GenJuliaWindowPosSizeStyleArgs(code, "KwxFFI.TAB_TRAVERSAL()");
            code.EndFunction();

            // add_page(treebook, page, "text", false, -1) -- receiver first, no bang.
            code.Eol()
                .Str(is_sub_page ? "add_sub_page(" : "add_page(")
                .Str(treebook_name)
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
            // local page = wx_classes.wxPanel.Create(treebook, wx.ID_ANY, -1, -1, -1, -1,
            //     wx.TAB_TRAVERSAL)
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxPanel.Create(")
                .Str(treebook_name)
                .Comma();
            code.Str(GetLuaJITIdExpression(node));
            GenLuaJITWindowPosSizeStyleArgs(code, "wx.TAB_TRAVERSAL");
            code.EndFunction();

            // treebook:AddPage(page, "text", false, -1) / :AddSubPage(...) -- colon call.
            code.Eol()
                .Str(treebook_name)
                .Str(is_sub_page ? ":AddSubPage(" : ":AddPage(")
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
            // page := wx.NewPanel(treebook.Ptr(), wx.ID_ANY, -1, -1, -1, -1, wx.TAB_TRAVERSAL)
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxPanel"))
                .Str("(")
                .Str(treebook_name)
                .Str(".Ptr()");
            GenGoWindowIdArg(code);
            GenGoWindowPosSizeStyleArgs(code, "wxTAB_TRAVERSAL");
            code.EndFunction();

            // treebook.AddPage(page.Ptr(), "text", false, -1) -- four arguments
            // (treebook_gen.go:25).
            code.Eol()
                .Str(treebook_name)
                .Str(is_sub_page ? ".AddSubPage(" : ".AddPage(")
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
            // let page = Panel::new_full(&treebook, constants::ID_ANY(),
            //     wx::support::Rect::default(), constants::TAB_TRAVERSAL());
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
            code.Str(" = ").Str(GetRustFactoryName("wxPanel")).Str("::new_full(&");
            code.Str(treebook_name).Str(", ").Str(GetRustIdExpression(node));
            code.Str(", ").Str(GetRustRectFromNode(node)).Str(", ").Str(style_expression);
            code.Str(")").Str(code.get_traits().stmt_end);

            // treebook.add_page(&page, "text", false, -1) (treebook.rs:64).
            code.Eol()
                .Str(treebook_name)
                .Str(is_sub_page ? ".add_sub_page(&" : ".add_page(&")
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

        // TypeScript: const page = createWxPanel(treebook.ptr, ID_ANY, -1, -1, -1, -1,
        //     TAB_TRAVERSAL)!;  then  treebook.AddPage(page.ptr, "text", false, -1);
        code.Str("const ").NodeName();
        code.Str(" = ").Str(GetTypeScriptFactoryName("wxPanel")).Str("(").Str(treebook_name);
        code.Str(".ptr, ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenTypeScriptWindowPosSizeStyleArgs(code, "TAB_TRAVERSAL");
        code.Str(")!").Str(code.get_traits().stmt_end);

        code.Eol()
            .Str(treebook_name)
            .Str(is_sub_page ? ".AddSubPage(" : ".AddPage(")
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

    code.AddAuto().NodeName().CreateClass();

    if (is_sub_page)
    {
        Node* treebook = Get_OwnerTreebook(node);
        ASSERT(treebook);
        if (!treebook)
        {
            return false;
        }

        code.NodeName(treebook).Comma().as_string(prop_id);
        code.PosSizeFlags();

        // If the last parameter is wxID_ANY, then remove it. This is the default value, so it's
        // not needed.
        std::ignore = code.Replace(", wxID_ANY)", ")");

        code.Eol()
            .NodeName(treebook)
            .Function("AddSubPage(")
            .NodeName()
            .Comma()
            .QuotedString(prop_label);

        // Default is false, so only add parameter if it is true.
        if (code.IsTrue(prop_select))
        {
            code.Comma().True();
        }

        if (node->HasValue(prop_bitmap) && is_display_images)
        {
            const int idx_image = GetTreebookImageIndex(node);
            if (!node->as_bool(prop_select))
            {
                code.Comma().False();
            }
            code.Comma() << idx_image;
        }
        code.EndFunction();
    }
    else
    {
        code.ValidParentName().Comma().as_string(prop_id);
        code.PosSizeFlags();

        code.Eol().ParentName().Function("AddPage(").NodeName().Comma().QuotedString(prop_label);

        // Default is false, so only add parameter if it is true.
        if (code.IsTrue(prop_select))
        {
            code.Comma().True();
        }

        if (node->HasValue(prop_bitmap) && is_display_images)
        {
            const int idx_image = GetTreebookImageIndex(node);
            if (!node->as_bool(prop_select))
            {
                code.Comma().False();
            }
            code.Comma() << idx_image;
        }
        code.EndFunction();
    }

    return true;
}

bool TreePageGenerator::AfterChildrenCode(Code& code)
{
    Node* node = code.node();
    if (!node->as_bool(prop_expanded) || !HasTreebookSubPage(node))
    {
        return false;
    }

    Node* treebook = Get_OwnerTreebook(node);
    if (!treebook)
    {
        return false;
    }

    const int page_index = GetTreebookPageIndex(node);
    if (page_index < 0)
    {
        return false;
    }

    // Every kwxFFI binding declares ExpandNode with an explicit `expand` flag -- the C++ member
    // overload with only the page index does not exist there: wx_treebook_expand_node(treebook,
    // index, .true.) (wx_treebook.f90:113), expand_node!(treebook, index, true)
    // (wxtreebook_gen.jl:58), treebook:ExpandNode(index, true) (wxtreebook_gen.lua:58),
    // treebook.ExpandNode(index, true) (treebook_gen.go:59), treebook.expand_node(index, true)
    // (src/treebook.rs:98), treebook.ExpandNode(index, true) (wxTreebook_gen.ts:55).
    if (code.is_ffi())
    {
        // GenFfiCall()'s receiver defaults to the node's own local; ExpandNode() is a member of
        // the owning wxTreebook, so that name is passed explicitly. The std::string outlives the
        // synchronous call, so its string_view is safe.
        const std::string treebook_name = FfiLocalName(treebook, code.get_language());
        code.Eol();
        GenFfiCall(code,
                   { .wx_class = "wxTreebook",
                     .method = "ExpandNode",
                     .julia_method = "expand_node!",
                     .receiver = treebook_name },
                   [&](Code& call)
                   {
                       call.itoa(page_index);
                       call.Comma().True();
                   });
        return true;
    }

    code.Eol().NodeName(treebook).Function("ExpandNode(").itoa(page_index).EndFunction();
    return true;
}

bool TreePageGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/panel.h>", set_src, set_hdr);
    return true;
}

// ../../build/_deps/wxwidgets-src/src/xrc/xh_bookctrlbase.cpp

int TreePageGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "treebookpage");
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

void TreePageGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxBookCtrlXmlHandlerBase");
}

void TreePageGenerator::AfterCreation(wxObject* wxobject, [[maybe_unused]] wxWindow* wxparent,
                                      Node* node, [[maybe_unused]] bool is_preview)
{
    if (!node->as_bool(prop_expanded) || !HasTreebookSubPage(node))
    {
        return;
    }

    Node* treebook = Get_OwnerTreebook(node);
    if (!treebook)
    {
        return;
    }

    wxObject* treebook_obj = getMockup()->GetMockupContent()->Get_wxObject(treebook);
    wxTreebook* tree = wxDynamicCast(treebook_obj, wxTreebook);
    wxWindow* page = wxDynamicCast(wxobject, wxWindow);
    if (!tree || !page)
    {
        return;
    }

    if (int index = tree->FindPage(page); index >= 0)
    {
        tree->ExpandNode(index);
    }
}

void TreePageGenerator::ChangeEnableState(wxPropertyGridManager* prop_grid,
                                          NodeProperty* changed_prop)
{
    if (auto* pg_prop = prop_grid->GetProperty("expanded"); pg_prop)
    {
        bool has_subpage = false;
        for (const auto& child: changed_prop->getNode()->get_ChildNodePtrs())
        {
            if (child->is_Type(type_treepage))
            {
                has_subpage = true;
                break;
            }
        }
        pg_prop->Enable(has_subpage);
    }

    BaseGenerator::ChangeEnableState(prop_grid, changed_prop);
}
