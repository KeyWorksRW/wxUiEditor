//////////////////////////////////////////////////////////////////////////
// Purpose:   wxNotebook generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/bookctrl.h>  // wxBookCtrlBase: common base class for wxList/Tree/Notebook

#include "code.h"            // Code -- Helper class for generating code
#include "ffi_names.h"       // GetFortran/Go/Julia/LuaJIT/Rust/TypeScriptParentRef
#include "gen_book_utils.h"  // Common Book utilities
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mockup_parent.h"   // Top-level MockUp Parent window
#include "node.h"            // Node class
#include "utils.h"           // Utility functions that work with properties

#include "pugixml.hpp"  // xml read/write/create/process

#include "gen_notebook.h"

wxObject* NotebookGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxNotebook(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                       DlgSize(node, prop_size), GetStyleInt(node));

    AddBookImageList(node, widget);

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    widget->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, &NotebookGenerator::OnPageChanged, this);

    return widget;
}

void NotebookGenerator::OnPageChanged(wxNotebookEvent& event)
{
    const wxNotebook* book = wxDynamicCast(event.GetEventObject(), wxNotebook);
    if (book && event.GetSelection() != wxNOT_FOUND)
    {
        getMockup()->SelectNode(book->GetPage(event.GetSelection()));
    }
    event.Skip();
}

bool NotebookGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through per-language factories, never the C++ `new` form.
    // Each call below is the declared signature of that binding: wx_notebook_create
    // (wx_notebook.f90:210), wxNotebook (wxnotebook_gen.jl:3), wxClasses.wxNotebook.Create
    // (wxnotebook_gen.lua:22), wx.NewNotebook (notebook_gen.go:116), Notebook::new
    // (notebook.rs:171), createWxNotebook (wxNotebook_gen.ts:213).
    if (code.is_fortran())
    {
        // notebook = wx_notebook_create(form_window, wxID_ANY(), -1, -1, -1, -1, 0)
        code.NodeName().Str(" = wx_notebook_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // notebook = wxNotebook(frame, KwxFFI.ID_ANY(), -1, -1, -1, -1, 0) -- the factory takes
        // the parent wrapper, not its pointer (wxnotebook_gen.jl:3).
        code.AddAuto().NodeName().Str(" = wxNotebook(").Str(GetJuliaParentRef(code.node())).Comma();
        code.Str(GetJuliaIdExpression(code.node()));
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local notebook = wx_classes.wxNotebook.Create(frame, wx.ID_ANY, -1, -1, -1, -1, 0)
        // The kwxLuaJIT factory is a member of the wx_classes table (wxnotebook_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxNotebook.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node()));
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // notebook := wx.NewNotebook(state.frame.Ptr(), wx.ID_ANY, -1, -1, -1, -1, 0)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxNotebook"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let notebook = Notebook::new(&frame); -- the short builder takes the parent only
        // (notebook.rs:171). The full builder needs a Rect, which this node leaves at the default.
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxNotebook")).Str("::new(");
        code.Str(GetRustParentRef(code.node()));
        code.EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const notebook = createWxNotebook(frame.ptr, ID_ANY, -1, -1, -1, -1, 0)!
        // The factory returns `wxNotebook | null` (wxNotebook_gen.ts:213), so the plain literal is
        // passed and the result asserted non-null.
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxNotebook"))
            .Str("(")
            .Str(GetTypeScriptParentRef(code.node()))
            .Str(", ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).PosSizeFlags();
    BookCtorAddImagelist(code);

    return true;
}

bool NotebookGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/notebook.h>", set_src, set_hdr);
    if (node->HasValue(prop_persist_name))
    {
        set_src.insert("#include <wx/persist/bookctrl.h>");
    }

    return true;
}

// ../../wxSnapShot/src/xrc/xh_notbk.cpp
// ../../../wxWidgets/src/xrc/xh_notbk.cpp

int NotebookGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxNotebook");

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
        GenXrcComments(node, item);
    }

    return result;
}

void NotebookGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxNotebookXmlHandler");
}
