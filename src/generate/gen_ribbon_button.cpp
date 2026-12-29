/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRibbonBar -- form and regular
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/ribbon/buttonbar.h>  // Ribbon control similar to a tool bar

#include "bitmaps.h"                            // Contains various images handling functions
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

#include "gen_ribbon_button.h"

wxObject* RibbonButtonBarGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxRibbonButtonBar(wxStaticCast(parent, wxRibbonPanel), wxID_ANY,
                                         DlgPoint(node, prop_pos), DlgSize(node, prop_size), 0);

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

void RibbonButtonBarGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                             bool /* is_preview */)
{
    wxRibbonButtonBar* btn_bar = wxStaticCast(wxobject, wxRibbonButtonBar);

    for (const auto& child: node->get_ChildNodePtrs())
    {
        wxBitmapBundle bundle = child->as_wxBitmapBundle(prop_bitmap);
        if (!bundle.IsOk())
        {
            bundle = GetSvgImage("unknown");
        }

        btn_bar->AddButton(wxID_ANY, child->as_wxString(prop_label), bundle,
                           child->as_wxString(prop_help),
                           static_cast<wxRibbonButtonKind>(child->as_int(prop_kind)));
    }
}

bool RibbonButtonBarGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the wrapper factory, which takes the parent's native
    // handle where the binding wants one and the geometry and style the generic path omits.
    // Emitted forms (ribbonbuttonbar_gen.go:69, wxRibbonButtonBar_gen.ts:330,
    // wxribbonbuttonbar_gen.jl:3, wxribbonbuttonbar_gen.lua:22, src/ribbon_button_bar.rs:110,
    // wx_ribbon_button_bar.f90:157):
    //   Go         wx.NewRibbonButtonBar(rbnPanel2.Ptr(), wx.ID_ANY, -1, -1, -1, -1, 0)
    //   TypeScript createWxRibbonButtonBar(rbnPanel2.ptr, ID_ANY, -1, -1, -1, -1, 0)!
    //   Julia      wxRibbonButtonBar(rbnPanel2, KwxFFI.ID_ANY(), -1, -1, -1, -1, 0)
    //   LuaJIT     wx_classes.wxRibbonButtonBar.Create(rbnPanel2, wx.ID_ANY, ...)
    //   Rust       RibbonButtonBar::new_full(&rbn_panel2, constants::ID_ANY(),
    //                  wx::support::Rect::default(), 0)
    //   Fortran    wx_ribbon_button_bar_create(rbnPanel2, wxID_ANY(), -1, -1, -1, -1, 0)
    // The C++ path emitted a bare class call -- neither TS's `typeof wxRibbonButtonBar` is
    // callable nor the Go factory takes a *wx.RibbonPanel.
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxRibbonButtonBar", FfiCtorKind::plain_window, "0");
        return true;
    }

    code.AddAuto().NodeName();
    code.CreateClass().ParentName().Comma().as_string(prop_id).PosSizeFlags();

    return true;
}

bool RibbonButtonBarGenerator::AfterChildrenCode(Code& code)
{
    // GenConstruction() emits the children inside a brace block and then a bare
    // `rbnBtnBar.Realize()` for type_ribbonbuttonbar; that C++-only shape produced
    // `rbnBtnBar_realize()` (a non-existent module procedure) in Fortran and
    // `rbnBtnBarrealize()` in Julia, and is not the receiver form any binding declares.
    if (code.is_ffi())
    {
        // Realize() returns bool (logical in Fortran, which cannot discard it -- ignored_result);
        // it takes no arguments, so GenFfiCall() cannot express it.
        // Sources: ribbonbuttonbar_gen.go:247, wxRibbonButtonBar_gen.ts:314,
        // wxribbonbuttonbar_gen.jl:351, wxribbonbuttonbar_gen.lua:246,
        // src/ribbon_button_bar.rs:324, wx_ribbon_button_bar.f90:495.
        const std::string local_name(FfiLocalName(code.node(), code.get_language()));
        GenFfiNoArgCall(code, { "wxRibbonButtonBar", "Realize", "realize", local_name,
                                FfiFortranResult::logical });
        return true;
    }

    code.NodeName().Function("Realize(").EndFunction();

    return true;
}

bool RibbonButtonBarGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                           std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/ribbon/buttonbar.h>", set_src, set_hdr);

    return true;
}

int RibbonButtonBarGenerator::GenXrcObject(Node* node, pugi::xml_node& object,
                                           size_t /* xrc_flags */)
{
    pugi::xml_node item = InitializeXrcObject(node, object);
    GenXrcObjectAttributes(node, item, "wxRibbonButtonBar");

    return BaseGenerator::xrc_updated;
}

//////////////////////////////////////////  RibbonButtonGenerator ////////////////////////////////

bool RibbonButtonGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes call the parent wxRibbonButtonBar's AddButton(), which every binding
    // declares with EIGHT arguments (button_id, label, bitmap, help_string, kind, bitmap_small,
    // bitmap_disabled, bitmap_small_disabled) -- the C++ five-argument overload the generic path
    // below emits does not exist in any binding, and the parent child-name prefix produced
    // `rbnBtnBar_add_button(` in Fortran and `rbnBtnBaradd_button(` in Julia:
    //   Go         rbnBtnBar.AddButton(wx.ID_ANY, "MyRibbonButton",
    //                  wx.ArtProvider_GetBitmap(wx.ART_GO_BACK, wx.ART_OTHER, 24, 24).Ptr(), "",
    //                  wx.RIBBON_BUTTON_NORMAL, nil, nil, nil)
    //   TypeScript rbnBtnBar.AddButton(ID_ANY, "MyRibbonButton",
    //                  wxArtProvider_GetBitmap(ART_GO_BACK, ART_OTHER, 24, 24)!.ptr, "",
    //                  RIBBON_BUTTON_NORMAL, null, null, null);
    //   Julia      add_button(rbnBtnBar, KwxFFI.ID_ANY(), "MyRibbonButton",
    //                  wxArtProvider_GetBitmap(KwxFFI.ART_GO_BACK(), KwxFFI.ART_OTHER(), 24, 24),
    //                  "", KwxFFI.RIBBON_BUTTON_NORMAL(), nothing, nothing, nothing)
    //   LuaJIT     rbnBtnBar:AddButton(wx.ID_ANY, "MyRibbonButton",
    //                  wx_classes.wxArtProvider.GetBitmap(wx.ART_GO_BACK, wx.ART_OTHER, 24, 24),
    //                  "", wx.RIBBON_BUTTON_NORMAL, nil, nil, nil)
    //   Rust       rbn_btn_bar.add_button(constants::ID_ANY(), "MyRibbonButton",
    //                  &ArtProvider::get_bitmap(...).unwrap(), "",
    //                  constants::RIBBON_BUTTON_NORMAL(), &Bitmap::create_default(),
    //                  &Bitmap::create_default(), &Bitmap::create_default());
    //   Fortran    ribbon_button_item = wx_ribbon_button_bar_add_button(rbnBtnBar, wxID_ANY(),
    //                  "MyRibbonButton", ribbon_button_item_bmp, "", wxRIBBON_BUTTON_NORMAL(),
    //                  ribbon_button_item_null_bmp, ribbon_button_item_null_bmp,
    //                  ribbon_button_item_null_bmp)
    // Sources: ribbonbuttonbar_gen.go:99, wxRibbonButtonBar_gen.ts:94,
    // wxribbonbuttonbar_gen.jl:105, wxribbonbuttonbar_gen.lua:90,
    // src/ribbon_button_bar.rs:134, wx_ribbon_button_bar.f90:205.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const GenLang language = code.get_language();
        const std::string receiver(FfiLocalName(node->get_Parent(), language));
        const std::string kind(GetFfiWxConstant(code, node->as_string(prop_kind)));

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

        if (language == GenLang::fortran)
        {
            // The wrapper's four bitmap dummies are class(wxbitmap_t), which neither a function
            // result nor c_null_ptr can satisfy, so the handles are materialized in declared
            // locals (CollectFortranTree adds them) and released after the call copied them.
            const std::string item_local(FFI_FORTRAN_RIBBON_BUTTON_ITEM_LOCAL);
            const std::string bitmap_local(item_local + "_bmp");
            const std::string null_local(item_local + "_null_bmp");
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
            code.Str(null_local).Str(" = wx_bitmap_create_default()").Eol();
            code.Str(item_local)
                .Str(" = wx_ribbon_button_bar_add_button(")
                .Str(receiver)
                .Comma()
                .Str(GetFortranIdExpression(node))
                .Comma()
                .QuotedString(prop_label)
                .Comma()
                .Str(bitmap_local)
                .Comma()
                .QuotedString(prop_help)
                .Comma()
                .Str(kind)
                .Comma()
                .Str(null_local)
                .Comma()
                .Str(null_local)
                .Comma()
                .Str(null_local)
                .Str(")");
            code.Eol().Str("call wx_bitmap_delete(").Str(bitmap_local).Str(")");
            code.Eol().Str("call wx_bitmap_delete(").Str(null_local).Str(")");
            return true;
        }

        if (language == GenLang::julia)
        {
            // add_button(obj, button_id, label, bitmap, help_string, kind, bitmap_small,
            // bitmap_disabled, bitmap_small_disabled) -- receiver first; the three additional
            // bitmap dummies are Union{wxBitmapBase, Nothing}.
            code.Str("add_button(").Str(receiver).Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().QuotedString(prop_label).Comma();
            code.Str(has_bitmap ? bitmap : std::string("nothing"));
            code.Comma()
                .QuotedString(prop_help)
                .Comma()
                .Str(kind)
                .Comma()
                .Str("nothing")
                .Comma()
                .Str("nothing")
                .Comma()
                .Str("nothing")
                .Str(")");
            return true;
        }

        if (language == GenLang::luajit)
        {
            // rbnBtnBar:AddButton(id, label, bitmap, help, kind, bitmap_small, bitmap_disabled,
            // bitmap_small_disabled) -- the module unwraps each bitmap with _H.ptr(), so the
            // wrapper object (or nil) is passed as-is.
            code.Str(receiver).Str(":AddButton(").Str(GetLuaJITIdExpression(node)).Comma();
            code.QuotedString(prop_label).Comma();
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
                .Comma()
                .Str("nil")
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        if (language == GenLang::rust)
        {
            // add_button(button_id, label, bitmap: &impl WxBitmap, help_string, kind,
            // bitmap_small: &impl WxBitmap, bitmap_disabled: &impl WxBitmap,
            // bitmap_small_disabled: &impl WxBitmap) -- the bitmaps are reborrowed with `&` and the
            // returned Option is dropped (the C++ path discards the result as well).
            code.Str(receiver).Str(".add_button(").Str(GetRustIdExpression(node)).Comma();
            code.QuotedString(prop_label).Comma();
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
                .Str("&Bitmap::create_default()")
                .Comma()
                .Str("&Bitmap::create_default()")
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        // Go and TypeScript take the raw native handle for the bitmap, and their own null literal
        // for the three trailing bitmap arguments.
        const bool ts_lane = (language == GenLang::typescript);
        code.Str(receiver).Str(".AddButton(");
        GenFfiIdArg(code);
        code.Comma().QuotedString(prop_label).Comma();
        if (has_bitmap)
        {
            // The bitmap factory returns an owned wrapper; the handle suffix is appended only
            // when the expression does not already spell one (the TypeScript art/base64 emitters
            // end in `.ptr`).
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
            .Comma()
            .Str(ts_lane ? "null" : "nil")
            .Str(")")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    code.ParentName().Function("AddButton(").as_string(prop_id).Comma().QuotedString(prop_label);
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

    code.Comma().QuotedString(prop_help).Comma().Add(prop_kind).EndFunction();

    return true;
}

int RibbonButtonGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    pugi::xml_node item = InitializeXrcObject(node, object);
    GenXrcObjectAttributes(node, item, "button");
    ADD_ITEM_PROP(prop_label, "label")

    if (!node->HasValue(prop_bitmap))
    {
        pugi::xml_node bitmap_node = item.append_child("bitmap");
        bitmap_node.append_attribute("stock_id").set_value("wxART_QUESTION");
        bitmap_node.append_attribute("stock_client").set_value("wxART_TOOLBAR");
    }

    GenXrcBitmap(node, item, xrc_flags);

    return BaseGenerator::xrc_updated;
}
