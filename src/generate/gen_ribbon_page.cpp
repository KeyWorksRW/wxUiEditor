/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRibbonPage and wxRibbonPanel generators
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/bmpbndl.h>           // wxBitmapBundle
#include <wx/ribbon/buttonbar.h>  // Ribbon control similar to a tool bar

#include "code.h"                               // Code -- Helper class for generating code
#include "ffi_names.h"                          // FfiLocalName, GetXxxParentRef helpers
#include "gen_common.h"                         // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"                      // Common XRC generating functions
#include "image_gen.h"                          // Functions for generating embedded images
#include "node.h"                               // Node class
#include "project_handler.h"                    // ProjectHandler class
#include "utils.h"                              // Utility functions that work with properties
#include "version.h"                            // Version numbers and other constants
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

#include "gen_ribbon_page.h"

////////////////////////////////////  RibbonPageGenerator ///////////////////////////////////////

wxObject* RibbonPageGenerator::CreateMockup(Node* node, wxObject* parent)
{
    const wxBitmapBundle bundle =
        node->HasValue(prop_bitmap) ? node->as_wxBitmapBundle(prop_bitmap) : wxBitmapBundle();
    wxRibbonPage* widget = new wxRibbonPage(wxStaticCast(parent, wxRibbonBar), wxID_ANY,
                                            node->as_wxString(prop_label), bundle, 0);

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool RibbonPageGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the wrapper factory, which takes an icon and a
    // style: (parent, id, label, icon, style). The generic path below emitted the C++-style
    // `wxRibbonPage(parent, id, label)` (no icon, no style) with the parent's C++ expression:
    //   Go         rbnPage := wx.NewRibbonPage(rbnBar.Ptr(), wx.ID_ANY, "Page 1", nil, 0)
    //   TypeScript const rbnPage = createWxRibbonPage(rbnBar.ptr, ID_ANY, "Page 1", null, 0)!;
    //   Julia      local rbnPage = wxRibbonPage(rbnBar, KwxFFI.ID_ANY(), "Page 1", nothing, 0)
    //   LuaJIT     local rbnPage = wx_classes.wxRibbonPage.Create(rbnBar, wx.ID_ANY, "Page 1",
    //                  nil, 0)
    //   Rust       let rbn_page = RibbonPage::new_full(&rbn_bar, constants::ID_ANY(), "Page 1",
    //                  &Bitmap::create_default(), 0);
    //   Fortran    rbnPage_icon = wx_bitmap_create_default() then
    //              rbnPage = wx_ribbon_page_create(rbnBar, wxID_ANY(), "Page 1", rbnPage_icon, 0)
    //              then call wx_bitmap_delete(rbnPage_icon)
    // Sources: ribbonpage_gen.go:69, wxRibbonPage_gen.ts:112, wxribbonpage_gen.jl:3,
    // wxribbonpage_gen.lua:22, src/ribbon_page.rs:111, wx_ribbon_page.f90:99.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const GenLang language = code.get_language();
        const std::string style = GetFfiFactoryStyle(code, "0");

        // The icon argument: a bitmap argument is generated only when the node has a bitmap;
        // otherwise the lane's null/empty-bitmap spelling is used (the compiled ports pass
        // nil/null/nothing or a default bitmap).
        std::string icon;
        const bool has_bitmap = node->HasValue(prop_bitmap);
        if (has_bitmap)
        {
            const wxue::StringVector parts(node->as_string(prop_bitmap), BMP_PROP_SEPARATOR,
                                           wxue::TRIM::both);
            Code bundle_code(node, language);
            bundle_code.GenerateBundleParameter(parts, true);
            icon = bundle_code.GetCode();
        }

        if (code.is_fortran())
        {
            // The wrapper's icon dummy is class(wxbitmap_t), which a function result cannot
            // satisfy, so the bitmap is materialized in a declared local (CollectFortranTree
            // adds it) and released after the constructor has copied it.
            const std::string icon_local(FfiLocalName(node, GenLang::fortran) + "_icon");
            if (!has_bitmap)
            {
                code.Str(icon_local).Str(" = wx_bitmap_create_default()").Eol();
            }
            else if (node->as_string(prop_bitmap).contains("Art"))
            {
                code.Str(icon_local).Str(" = ").Str(icon).Eol();
            }
            else
            {
                // The SVG/base64 emitter returns the raw c_ptr, which only fills the handle's
                // ptr member.
                code.Str(icon_local).Str("%ptr = ").Str(icon).Eol();
            }
            code.NodeName().Str(" = wx_ribbon_page_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Comma().QuotedString(prop_label);
            code.Comma().Str(icon_local).Comma().Str(style).EndFunction();
            code.Eol().Str("call wx_bitmap_delete(").Str(icon_local).Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto().NodeName().Str(" = wxRibbonPage(").Str(GetJuliaParentRef(node)).Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().QuotedString(prop_label).Comma();
            if (has_bitmap)
            {
                code.Str(icon);
            }
            else
            {
                // The icon dummy is Union{wxBitmapBase, Nothing}. The compiled port passes
                // `nothing` for a page without an icon (samples/ribbon/frame.jl:100).
                code.Str("nothing");
            }
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxRibbonPage.Create(")
                .Str(GetLuaJITParentRef(node))
                .Comma();
            code.Str(GetLuaJITIdExpression(node)).Comma().QuotedString(prop_label).Comma();
            if (has_bitmap)
            {
                code.Str(icon);
            }
            else
            {
                // Create() unwraps the icon with _H.ptr(icon), which accepts nil.
                code.Str("nil");
            }
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName().Str(" := ").Str(GetGoFactoryName("wxRibbonPage")).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Comma().QuotedString(prop_label).Comma();
            if (has_bitmap)
            {
                // The factory takes unsafe.Pointer; the bitmap factory returns an owned *Bitmap.
                code.Str(icon).Str(".Ptr()");
            }
            else
            {
                // An absent icon is a nil handle in the compiled port
                // (samples/ribbon/pages.go:25).
                code.Str("nil");
            }
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            code.Str("let ")
                .NodeName()
                .Str(" = RibbonPage::new_full(")
                .Str(GetRustParentRef(node))
                .Comma();
            code.Str(GetRustIdExpression(node)).Comma().QuotedString(prop_label).Comma();
            if (has_bitmap && !icon.empty())
            {
                code.Str("&").Str(icon);
            }
            else
            {
                // new_full takes `&impl WxBitmap`; a default bitmap is the port's null icon
                // (samples/ribbon/src/build_pages.rs:728).
                code.Str("&Bitmap::create_default()");
            }
            code.Comma().Str(style).Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        // TypeScript: createWxRibbonPage returns a nullable wrapper, so the result is asserted.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxRibbonPage"))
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
        code.Comma().QuotedString(prop_label).Comma();
        if (has_bitmap)
        {
            code.Str(icon);
        }
        else
        {
            // The compiled port passes null for a page without an icon
            // (samples/ribbon/ribbon.kwxts:1447).
            code.Str("null");
        }
        code.Comma().Str(style);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName();
    code.CreateClass().ValidParentName().Comma().as_string(prop_id);
    code.Comma().QuotedString(prop_label);
    if (code.HasValue(prop_bitmap))
    {
        code.Comma();

        const wxue::StringVector parts(code.node()->as_string(prop_bitmap), BMP_PROP_SEPARATOR,
                                       wxue::TRIM::both);
        if (code.is_cpp() &&
            Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
        {
            code.GenerateBundleParameter(parts, false);
        }
        else
        {
            code.GenerateBundleParameter(parts, true);
        }
    }
    code.EndFunction();

    return true;
}

bool RibbonPageGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_select))
    {
        if (code.is_ffi())
        {
            // The directive is a member of the owning wxRibbonBar, not of the page. Every binding
            // declares the ByPtr overload (RibbonBar.SetActivePage_ByPtr in Go/TypeScript,
            // SetActivePage_ByPtr in LuaJIT, set_active_page_by_ptr! in Julia,
            // set_active_page_by_ptr in Rust, wx_ribbon_bar_set_active_page_by_ptr in Fortran).
            // The Rust and Fortran emitters derive snake_case through ConvertToSnakeCase(), which
            // would double the underscore on the "_ByPtr" suffix, so the method is handed to
            // them without the separator. The parent's local is resolved now because FfiCallArgs
            // holds a string_view.
            const std::string parent_name(
                FfiLocalName(code.node()->get_Parent(), code.get_language()));
            FfiCallArgs call;
            call.wx_class = "wxRibbonBar";
            call.julia_method = "set_active_page_by_ptr!";
            call.receiver = parent_name;
            call.method = (code.is_go() || code.is_typescript() || code.is_luajit()) ?
                              "SetActivePage_ByPtr" :
                              "SetActivePageByPtr";
            GenFfiCall(code, call,
                       [&](Code& args)
                       {
                           // Go and TypeScript pass the raw handle; Rust borrows the wrapper;
                           // Julia, LuaJIT and Fortran pass the wrapper object itself.
                           if (args.is_go())
                           {
                               args.NodeName().Str(".Ptr()");
                           }
                           else if (args.is_typescript())
                           {
                               args.NodeName().Str(".ptr");
                           }
                           else if (args.is_rust())
                           {
                               args.Str("&").NodeName();
                           }
                           else
                           {
                               args.NodeName();
                           }
                       });
            return true;
        }

        code.ParentName().Function("SetActivePage(").NodeName().EndFunction();
    }

    return true;
}

bool RibbonPageGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/ribbon/page.h>", set_src, set_hdr);

    return true;
}

// TODO: [Randalphwa - 04-04-2026] wrong path to xrc file
// ../../../wxWidgets/src/xrc/xh_wizrd.cpp
// See Handle_page()

int RibbonPageGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxRibbonPage");

    ADD_ITEM_PROP(prop_label, "label")
    GenXrcBitmap(node, item, xrc_flags, "icon");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

////////////////////////////////////  RibbonPanelGenerator ///////////////////////////////////////

wxObject* RibbonPanelGenerator::CreateMockup(Node* node, wxObject* parent)
{
    wxRibbonPanel* widget =
        new wxRibbonPanel(wxStaticCast(parent, wxRibbonPage), wxID_ANY,
                          node->as_wxString(prop_label), node->as_wxBitmap(prop_bitmap),
                          DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool RibbonPanelGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the wrapper factory, which takes an icon, a
    // position/size and a style: (parent, id, label, icon, x, y, width, height, style). The generic
    // path below emitted the C++-style `wxRibbonPanel(parent, id, label)` -- a class call in
    // TypeScript and a bare `wx_RibbonPanel(...)` in Fortran -- and omitted the icon, the four
    // geometry integers and the style:
    //   Go         rbnPanel := wx.NewRibbonPanel(rbnPage.Ptr(), wx.ID_ANY, "Page 1, panel 1", nil,
    //                  -1, -1, -1, -1, 0)
    //   TypeScript const rbnPanel = createWxRibbonPanel(rbnPage.ptr, ID_ANY, "Page 1, panel 1",
    //                  null, -1, -1, -1, -1, 0)!;
    //   Julia      local rbnPanel = wxRibbonPanel(rbnPage, KwxFFI.ID_ANY(), "Page 1, panel 1",
    //                  nothing, -1, -1, -1, -1, 0)
    //   LuaJIT     local rbnPanel = wx_classes.wxRibbonPanel.Create(rbnPage, wx.ID_ANY,
    //                  "Page 1, panel 1", nil, -1, -1, -1, -1, 0)
    //   Rust       let rbn_panel = RibbonPanel::new_full(&rbn_page, constants::ID_ANY(),
    //                  "Page 1, panel 1", &Bitmap::create_default(),
    //                  wx::support::Rect::default(), 0);
    //   Fortran    rbnPanel_icon = wx_bitmap_create_default() then
    //              rbnPanel = wx_ribbon_panel_create(rbnPage, wxID_ANY(), "Page 1, panel 1",
    //              rbnPanel_icon, -1, -1, -1, -1, 0) then call wx_bitmap_delete(rbnPanel_icon)
    // Sources: ribbonpanel_gen.go:101, wxRibbonPanel_gen.ts:164, wxribbonpanel_gen.jl:3,
    // wxribbonpanel_gen.lua:22, src/ribbon_panel.rs:152, wx_ribbon_panel.f90:164.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const GenLang language = code.get_language();
        const std::string style = GetFfiFactoryStyle(code, "0");
        const bool has_bitmap = node->HasValue(prop_bitmap);

        // The icon argument: a bitmap argument is generated only when the node has a bitmap;
        // otherwise the lane's null/empty-bitmap spelling is used, exactly as the wxRibbonPage
        // branch above does (the compiled ports pass nil/null/nothing or a default bitmap).
        std::string icon;
        if (has_bitmap)
        {
            const wxue::StringVector parts(node->as_string(prop_bitmap), BMP_PROP_SEPARATOR,
                                           wxue::TRIM::both);
            Code bundle_code(node, language);
            bundle_code.GenerateBundleParameter(parts, true);
            icon = bundle_code.GetCode();
        }

        if (code.is_fortran())
        {
            // The wrapper's icon dummy is class(wxbitmap_t), which a function result cannot
            // satisfy, so the bitmap is materialized in a declared local (CollectFortranTree
            // adds it) and released after the constructor has copied it.
            const std::string icon_local(FfiLocalName(node, GenLang::fortran) + "_icon");
            if (!has_bitmap)
            {
                code.Str(icon_local).Str(" = wx_bitmap_create_default()").Eol();
            }
            else if (node->as_string(prop_bitmap).contains("Art"))
            {
                code.Str(icon_local).Str(" = ").Str(icon).Eol();
            }
            else
            {
                // The SVG/base64 emitter returns the raw c_ptr, which only fills the handle's
                // ptr member.
                code.Str(icon_local).Str("%ptr = ").Str(icon).Eol();
            }
            code.NodeName().Str(" = wx_ribbon_panel_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Comma().QuotedString(prop_label);
            code.Comma().Str(icon_local);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            code.Eol().Str("call wx_bitmap_delete(").Str(icon_local).Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto().NodeName().Str(" = wxRibbonPanel(").Str(GetJuliaParentRef(node)).Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().QuotedString(prop_label).Comma();
            if (has_bitmap)
            {
                code.Str(icon);
            }
            else
            {
                // The icon dummy is Union{wxBitmapBase, Nothing}. The compiled port passes
                // `nothing` for a panel without an icon (samples/ribbon/pages.jl:22).
                code.Str("nothing");
            }
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxRibbonPanel.Create(")
                .Str(GetLuaJITParentRef(node))
                .Comma();
            code.Str(GetLuaJITIdExpression(node)).Comma().QuotedString(prop_label).Comma();
            if (has_bitmap)
            {
                code.Str(icon);
            }
            else
            {
                // Create() unwraps the icon with _H.ptr(icon), which accepts nil.
                code.Str("nil");
            }
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName().Str(" := ").Str(GetGoFactoryName("wxRibbonPanel")).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Comma().QuotedString(prop_label).Comma();
            if (has_bitmap)
            {
                // The factory takes unsafe.Pointer; the bitmap factory returns an owned *Bitmap.
                code.Str(icon).Str(".Ptr()");
            }
            else
            {
                // An absent icon is a nil handle in the compiled port
                // (samples/ribbon/pages.go:115).
                code.Str("nil");
            }
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            code.Str("let ")
                .NodeName()
                .Str(" = RibbonPanel::new_full(")
                .Str(GetRustParentRef(node))
                .Comma();
            code.Str(GetRustIdExpression(node)).Comma().QuotedString(prop_label).Comma();
            if (has_bitmap && !icon.empty())
            {
                code.Str("&").Str(icon);
            }
            else
            {
                // new_full takes `&impl WxBitmap`; a default bitmap is the port's null icon
                // (samples/ribbon/src/build_pages.rs:33).
                code.Str("&Bitmap::create_default()");
            }
            code.Comma().Str(GetRustRectFromNode(node));
            code.Comma().Str(style).Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        // TypeScript: createWxRibbonPanel returns a nullable wrapper, so the result is asserted.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxRibbonPanel"))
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
        code.Comma().QuotedString(prop_label).Comma();
        if (has_bitmap)
        {
            code.Str(icon);
        }
        else
        {
            // The compiled port passes null for a panel without an icon
            // (samples/ribbon/ribbon.kwxts:1299).
            code.Str("null");
        }
        GenFfiWindowPosSize(code);
        code.Comma().Str(style);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto()
        .NodeName()
        .CreateClass()
        .ParentName()
        .Comma()
        .as_string(prop_id)
        .Comma()
        .QuotedString(prop_label);
    if (code.HasValue(prop_bitmap))
    {
        code.Comma();

        const wxue::StringVector parts(code.node()->as_string(prop_bitmap), BMP_PROP_SEPARATOR,
                                       wxue::TRIM::both);
        if (code.is_cpp() &&
            Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
        {
            code.GenerateBundleParameter(parts, false);
        }
        else
        {
            code.GenerateBundleParameter(parts, true);
        }
    }
    code.EndFunction();

    return true;
}

bool RibbonPanelGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/ribbon/panel.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_wizrd.cpp
// ../../../wxWidgets/src/xrc/xh_wizrd.cpp
// See Handle_panel()

int RibbonPanelGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxRibbonPanel");

    ADD_ITEM_PROP(prop_label, "label")
    GenXrcBitmap(node, item, xrc_flags, "icon");

    GenXrcPreStylePosSize(node, item, {});

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}
