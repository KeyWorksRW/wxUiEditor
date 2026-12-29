/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRibbonToolBar generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/ribbon/buttonbar.h>  // Ribbon control similar to a tool bar
#include <wx/ribbon/toolbar.h>    // Ribbon-style tool bar

#include "bitmaps.h"                            // Contains various images handling functions
#include "code.h"                               // Code -- Helper class for generating code
#include "ffi_names.h"                          // FfiLocalName, GetXxxParentRef helpers
#include "gen_common.h"                         // GeneratorLibrary -- Generator classes
#include "image_gen.h"                          // Functions for generating embedded images
#include "node.h"                               // Node class
#include "project_handler.h"                    // ProjectHandler class
#include "utils.h"                              // Utility functions that work with properties
#include "version.h"                            // Version numbers and other constants
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

#include "gen_ribbon_tool.h"

wxObject* RibbonToolBarGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxRibbonToolBar(wxStaticCast(parent, wxRibbonPanel), wxID_ANY,
                                       DlgPoint(node, prop_pos), DlgSize(node, prop_size));
    const int min_rows = node->as_int(prop_min_rows);
    const int max_rows = node->as_int(prop_max_rows);
    if (min_rows != 1 || max_rows != -1)
    {
        const int clamped_max = std::max(max_rows, min_rows);
        widget->SetRows(min_rows, clamped_max);
    }

    return widget;
}

// Part of Mockup, called after children have been created.
void RibbonToolBarGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                           bool /* is_preview */)
{
    wxRibbonToolBar* btn_bar = wxStaticCast(wxobject, wxRibbonToolBar);

    for (const auto& child: node->get_ChildNodePtrs())
    {
        if (child->is_Gen(gen_ribbonSeparator))
        {
            std::ignore = btn_bar->AddSeparator();
        }
        else
        {
            wxBitmapBundle bundle = child->as_wxBitmapBundle(prop_bitmap);
            if (!bundle.IsOk())
            {
                bundle = GetSvgImage("unknown");
            }

            btn_bar->AddTool(wxID_ANY, bundle, child->as_wxString(prop_help),
                             static_cast<wxRibbonButtonKind>(child->as_int(prop_kind)));
        }
    }
    btn_bar->Realize();
}

bool RibbonToolBarGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the wrapper factory, which takes the four geometry
    // integers and a style: (parent, id, x, y, width, height, style). The generic path below
    // emitted the C++ constructor into every kwx lane with neither the geometry nor the style,
    // and in TypeScript/LuaJIT the bare class name is not a callable factory at all.
    // Sources: ribbontoolbar_gen.go:53, wxRibbonToolBar_gen.ts:301, wxribbontoolbar_gen.jl:3,
    // wxribbontoolbar_gen.lua:22, src/ribbon_tool_bar.rs:97, wx_ribbon_tool_bar.f90:136.
    //   Go:      wx.NewRibbonToolBar(parent.Ptr(), wx.ID_ANY, -1, -1, -1, -1, 0)
    //   TS:      createWxRibbonToolBar(parent.ptr, ID_ANY, -1, -1, -1, -1, 0)!
    //   Julia:   wxRibbonToolBar(parent, KwxFFI.ID_ANY(), -1, -1, -1, -1, 0)
    //   LuaJIT:  wx_classes.wxRibbonToolBar.Create(parent, wx.ID_ANY, -1, -1, -1, -1, 0)
    //   Rust:    RibbonToolBar::new_full(&parent, constants::ID_ANY(), Rect::default(), 0)
    //   Fortran: wx_ribbon_tool_bar_create(parent, wxID_ANY(), -1, -1, -1, -1, 0)
    if (code.is_ffi())
    {
        Node* node = code.node();
        const std::string style = GetFfiFactoryStyle(code, "0");

        if (code.is_fortran())
        {
            code.NodeName().Str(" = wx_ribbon_tool_bar_create(").Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxRibbonToolBar(")
                .Str(GetJuliaParentRef(node))
                .Comma();
            code.Str(GetJuliaIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxRibbonToolBar.Create(")
                .Str(GetLuaJITParentRef(node))
                .Comma();
            code.Str(GetLuaJITIdExpression(node));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName().Str(" := ").Str(GetGoFactoryName("wxRibbonToolBar")).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            code.Str("let ")
                .NodeName()
                .Str(" = RibbonToolBar::new_full(")
                .Str(GetRustParentRef(node))
                .Comma();
            code.Str(GetRustIdExpression(node)).Comma().Str(GetRustRectFromNode(node)).Comma();
            code.Str(style).Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        // TypeScript: createWxRibbonToolBar returns a nullable wrapper, so the result is asserted.
        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxRibbonToolBar"))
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
        code.Comma().Str(style);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName();
    code.CreateClass().ParentName().Comma().as_string(prop_id).PosSizeFlags();

    return true;
}

bool RibbonToolBarGenerator::SettingsCode(Code& code)
{
    const int min_rows = code.node()->as_int(prop_min_rows);
    int max_rows = code.node()->as_int(prop_max_rows);
    if (min_rows != 1 || max_rows != -1)
    {
        max_rows = std::max(max_rows, min_rows);
        if (code.is_ffi())
        {
            // Receiver-first wrapper member in every binding: wx_ribbon_tool_bar_set_rows(obj,
            // n, m) / set_rows!(obj, n, m) / obj:SetRows(n, m) / obj.SetRows(n, m) /
            // obj.set_rows(n, m) -- the C++ operator form has no binding anywhere.
            // Sources: wx_ribbon_tool_bar.f90:441, wxribbontoolbar_gen.jl:307,
            // wxribbontoolbar_gen.lua:222, ribbontoolbar_gen.go:218,
            // wxRibbonToolBar_gen.ts:281, src/ribbon_tool_bar.rs:321.
            GenFfiCall(code, { "wxRibbonToolBar", "SetRows", "set_rows!" },
                       [&](Code& call)
                       {
                           call.itoa(min_rows, max_rows);
                       });
            return true;
        }
        code.NodeName().Function("SetRows(").itoa(min_rows, max_rows).EndFunction();
    }

    return true;
}

bool RibbonToolBarGenerator::AfterChildrenCode(Code& code)
{
    // GenConstruction() emits the children inside a brace block and then a bare
    // `rbnToolBar.Realize()` for type_ribbontoolbar; that C++-only shape produced
    // `rbnToolBar_realize()` in Fortran and `rbnToolBarrealize()` in Julia, and is not the
    // receiver form any binding declares.
    if (code.is_ffi())
    {
        // Realize() returns bool (logical in Fortran, which cannot discard it --
        // ignored_result); it takes no arguments, so GenFfiCall() cannot express it.
        // Sources: ribbontoolbar_gen.go:222, wxRibbonToolBar_gen.ts:285,
        // wxribbontoolbar_gen.jl:313, wxribbontoolbar_gen.lua:226,
        // src/ribbon_tool_bar.rs:325, wx_ribbon_tool_bar.f90:448.
        const std::string local_name(FfiLocalName(code.node(), code.get_language()));
        GenFfiNoArgCall(code, { "wxRibbonToolBar", "Realize", "realize", local_name,
                                FfiFortranResult::logical });
        return true;
    }

    code.NodeName().Function("Realize(").EndFunction();

    return true;
}

bool RibbonToolBarGenerator::GetIncludes(Node* /* node */, std::set<std::string>& /* set_src */,
                                         std::set<std::string>& set_hdr, GenLang /* language */)
{
    // Normally we'd use the access property to determine if the header should be in the source or
    // header file. However, the two events used by this component are also in this header file and
    // the tools themselves are fairly useless without processing the events, so we just add the
    // header file to the header generated file.

    set_hdr.insert("#include <wx/ribbon/toolbar.h>");

    return true;
}

int RibbonToolBarGenerator::GenXrcObject(Node* /* node */, pugi::xml_node& /* object */,
                                         size_t /* xrc_flags */)
{
    return BaseGenerator::xrc_not_supported;
}

std::optional<wxue::string> RibbonToolBarGenerator::GetWarning(Node* node, GenLang language)
{
    switch (language)
    {
        case GenLang::xrc:
            {
                wxue::string message;
                if (const Node* form = node->get_Form(); form && form->HasValue(prop_class_name))
                {
                    message << form->as_string(prop_class_name) << ": ";
                }
                message << "XRC currently does not support wxRibbonToolBar";
                return message;
            }
        default:
            return {};
    }
}

//////////////////////////////////////////  RibbonToolGenerator //////////////////////////////////

bool RibbonToolGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes add a ribbon tool through the parent wxRibbonToolBar's AddTool(),
    // which every binding declares with SIX arguments -- the node's own id, bitmap, help string
    // and kind, plus the two the wxUiEditor ribbonTool node does not carry: a disabled bitmap and
    // a client-data pointer. The generic path below emits the C++ four-argument overload in every
    // lane, which neither compiles (too few arguments) nor names an id any binding declares.
    //   Go         rbnToolBar.AddTool(wx.ID_HIGHEST + 1,
    //   wx.ArtProvider_GetBitmap(wx.ART_FOLDER_OPEN,
    //                  wx.ART_TOOLBAR, 30, 30).Ptr(), "", wx.RIBBON_BUTTON_NORMAL, nil, nil)
    //   TypeScript rbnToolBar.AddTool(ID_HIGHEST + 1, wxArtProvider_GetBitmap(ART_FOLDER_OPEN,
    //                  ART_TOOLBAR, 30, 30)!.ptr, "", RIBBON_BUTTON_NORMAL, null, null);
    //   Julia      add_tool(rbnToolBar, KwxFFI.ID_HIGHEST() + 1, wxArtProvider_GetBitmap(
    //                  KwxFFI.ART_FOLDER_OPEN(), KwxFFI.ART_TOOLBAR(), 30, 30), "",
    //                  KwxFFI.RIBBON_BUTTON_NORMAL(), nothing, C_NULL)
    //   LuaJIT     rbnToolBar:AddTool(wx.ID_HIGHEST + 1, wx_classes.wxArtProvider.GetBitmap(
    //                  wx.ART_FOLDER_OPEN, wx.ART_TOOLBAR, 30, 30), "", wx.RIBBON_BUTTON_NORMAL,
    //                  nil, nil)
    //   Rust       rbn_tool_bar.add_tool(constants::ID_HIGHEST() + 1,
    //                  ArtProvider::get_bitmap(constants::ART_FOLDER_OPEN(),
    //                  constants::ART_TOOLBAR(), wx::support::Size { width: 30, height: 30
    //                  }).unwrap(),
    //                  "", constants::RIBBON_BUTTON_NORMAL(), &Bitmap::create_default(),
    //                  std::ptr::null_mut());
    //   Fortran    ribbon_item = wx_ribbon_tool_bar_add_tool(rbnToolBar, wxID_HIGHEST() + 1,
    //                  ribbon_item_bmp, "", wxRIBBON_BUTTON_NORMAL(), ribbon_item_disabled_bmp,
    //                  c_null_ptr)
    // Sources: ribbontoolbar_gen.go:75, wxRibbonToolBar_gen.ts:71, wxribbontoolbar_gen.jl:78,
    // wxribbontoolbar_gen.lua:72, src/ribbon_tool_bar.rs:113, wx_ribbon_tool_bar.f90:169.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const GenLang language = code.get_language();
        const std::string receiver(FfiLocalName(node->get_Parent(), language));

        // The bitmap argument: the art-provider factory returns a wxBitmap wrapper in every
        // bound lane, and AddTool() takes a bitmap (Go/LuaJIT/TypeScript its native pointer,
        // Julia a wxBitmapBase, Rust `&impl WxBitmap`, Fortran a wxbitmap_t).
        const bool has_bitmap = node->HasValue(prop_bitmap);
        std::string bitmap;
        if (has_bitmap)
        {
            const wxue::StringVector parts(node->as_string(prop_bitmap), BMP_PROP_SEPARATOR,
                                           wxue::TRIM::both);
            Code bundle_code(node, language);
            bundle_code.GenerateBundleParameter(parts, true);
            bitmap = bundle_code.GetCode();
        }

        const std::string kind = GetFfiWxConstant(code, node->as_string(prop_kind));

        code.Eol(eol_if_needed);
        if (language == GenLang::fortran)
        {
            // The wrapper's bitmap dummies are class(wxbitmap_t), which a function result cannot
            // satisfy, so both handles are materialized in declared locals (gen_fortran.cpp) and
            // released after the wrapper copies them. AddTool() returns a
            // wxribbontoolbartoolbase_t Fortran cannot discard, so it is the ribbon_item local.
            const std::string item_local(FFI_FORTRAN_RIBBON_ITEM_LOCAL);
            const std::string bitmap_local(item_local + "_bmp");
            const std::string disabled_local(item_local + "_disabled_bmp");
            if (!has_bitmap)
            {
                code.Str(bitmap_local).Str(" = wx_bitmap_create_default()").Eol();
            }
            else if (node->as_string(prop_bitmap).contains("Art"))
            {
                code.Str(bitmap_local).Str(" = ").Str(bitmap).Eol();
            }
            else
            {
                // The SVG/base64 emitter returns the raw c_ptr, which only fills the handle's
                // ptr member.
                code.Str(bitmap_local).Str("%ptr = ").Str(bitmap).Eol();
            }
            code.Str(disabled_local).Str(" = wx_bitmap_create_default()").Eol();
            code.Str(item_local)
                .Str(" = wx_ribbon_tool_bar_add_tool(")
                .Str(receiver)
                .Comma()
                .Str(GetFortranIdExpression(node))
                .Comma()
                .Str(bitmap_local)
                .Comma()
                .QuotedString(prop_help)
                .Comma()
                .Str(kind)
                .Comma()
                .Str(disabled_local)
                .Comma()
                .Str("c_null_ptr")
                .Str(")");
            code.Eol().Str("call wx_bitmap_delete(").Str(bitmap_local).Str(")");
            code.Eol().Str("call wx_bitmap_delete(").Str(disabled_local).Str(")");
            return true;
        }

        if (language == GenLang::julia)
        {
            // add_tool(obj, tool_id, bitmap, help_string, kind, bitmap_disabled, client_data) --
            // receiver first; both bitmap dummies are Union{wxBitmapBase, Nothing}.
            code.Str("add_tool(").Str(receiver).Comma();
            code.Str(GetJuliaIdExpression(node)).Comma();
            code.Str(has_bitmap ? bitmap : std::string("nothing"));
            code.Comma()
                .QuotedString(prop_help)
                .Comma()
                .Str(kind)
                .Comma()
                .Str("nothing")
                .Comma()
                .Str("C_NULL")
                .Str(")");
            return true;
        }

        if (language == GenLang::luajit)
        {
            // rbnToolBar:AddTool(id, bitmap, help, kind, bitmap_disabled, client_data) -- the
            // module unwraps the bitmap with _H.ptr(), so the wrapper object is passed as-is.
            code.Str(receiver).Str(":AddTool(").Str(GetLuaJITIdExpression(node)).Comma();
            if (has_bitmap)
            {
                code.Str(bitmap);
            }
            else
            {
                code.Str("wx_classes.wxBitmap.CreateDefault()");
            }
            code.Comma()
                .QuotedString(prop_help)
                .Comma()
                .Str(kind)
                .Comma()
                .Str("nil")
                .Comma()
                .Str("nil")
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        if (language == GenLang::rust)
        {
            // add_tool(tool_id, bitmap: &impl WxBitmap, help_string, kind,
            //          bitmap_disabled: &impl WxBitmap, client_data: *mut c_void) -- the bitmaps
            // are reborrowed with `&`; the returned Option is dropped (the C++ path discards
            // the result as well).
            code.Str(receiver).Str(".add_tool(").Str(GetRustIdExpression(node)).Comma();
            if (has_bitmap)
            {
                code.Str("&").Str(bitmap);
            }
            else
            {
                code.Str("&Bitmap::create_default()");
            }
            code.Comma()
                .QuotedString(prop_help)
                .Comma()
                .Str(kind)
                .Comma()
                .Str("&Bitmap::create_default()")
                .Comma()
                .Str("std::ptr::null_mut()")
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        // Go and TypeScript take the raw native handle for the bitmap, and their own null literal
        // for the trailing disabled-bitmap and client-data arguments.
        const bool ts_lane = (language == GenLang::typescript);
        code.Str(receiver).Str(".AddTool(");
        GenFfiIdArg(code);
        code.Comma();
        if (has_bitmap)
        {
            // TypeScript's art-provider and base64 bitmap emitters already spell the native handle
            // (`...!.ptr`), so appending another `.ptr` produced
            // `wxArtProvider_GetBitmap(...)!.ptr.ptr` (TS2531 + TS2339). GetFfiBitmapHandleArg
            // appends only when it is missing.
            code.Str(GetFfiBitmapHandleArg(bitmap, language));
        }
        else
        {
            code.Str(ts_lane ? "createWxBitmapDefault()!.ptr" : "wx.Null_Bitmap()");
        }
        code.Comma()
            .QuotedString(prop_help)
            .Comma()
            .Str(kind)
            .Comma()
            .Str(ts_lane ? "null" : "nil")
            .Comma()
            .Str(ts_lane ? "null" : "nil")
            .Str(")")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    code.ParentName().Function("AddTool(").as_string(prop_id);
    code.Comma();

    const wxue::StringVector parts(code.node()->as_string(prop_bitmap), BMP_PROP_SEPARATOR,
                                   wxue::TRIM::both);
    if (code.is_cpp() && Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
    {
        code.GenerateBundleParameter(parts, false);
    }
    else
    {
        code.GenerateBundleParameter(parts, true);
    }

    code.Comma()
        .CheckLineLength(sizeof("wxEmptyString"))
        .QuotedString(prop_help)
        .Comma()
        .Add(prop_kind)
        .EndFunction();

    return true;
}

int RibbonToolGenerator::GenXrcObject(Node* /* node */, pugi::xml_node& /* object */,
                                      size_t /* xrc_flags */)
{
    return BaseGenerator::xrc_not_supported;
}
