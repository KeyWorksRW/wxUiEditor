//////////////////////////////////////////////////////////////////////////
// Purpose:   wxBitmapButton::CreateCloseButton generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/bmpbuttn.h>  // wxBitmapButton class interface

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // FfiLocalName, Get*ParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_close_btn.h"

wxObject* CloseButtonGenerator::CreateMockup(Node* /* node */, wxObject* parent)
{
    auto* widget = new wxBitmapButton;
    widget->CreateCloseButton(wxStaticCast(parent, wxWindow), wxID_ANY);

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool CloseButtonGenerator::ConstructionCode(Code& code)
{
    // wxBitmapButton::NewCloseButton / CreateCloseButton is bound in C++, wxPython and wxRuby3
    // only; none of the six kwx bindings declares either (surface: X NewCloseButton and X
    // CreateCloseButton for fortran, go, julia, lua, rust and typescript). Construct the same
    // button wxWidgets does -- the art-provider close bitmap (src/common/bmpbtncmn.cpp:172,
    // wxArtProvider::GetBitmapBundle(wxART_CLOSE, wxART_BUTTON)) with wxBORDER_NONE (:177) --
    // through the binding's bitmap-bundle constructor:
    //   Go         close_btn := wx.NewBitmapButtonWithBundle(page.Ptr(), wx.ID_ANY,
    //                  wx.ArtProvider_GetBitmapBundle(wx.ART_CLOSE, wx.ART_BUTTON, -1, -1).Ptr(),
    //                  -1, -1, -1, -1, wx.BORDER_NONE)
    //   TypeScript const close_btn = createWxBitmapButtonWithBundle(dialog.ptr, ID_ANY,
    //                  wxArtProvider_GetBitmapBundle(ART_CLOSE, ART_BUTTON, -1, -1)!.ptr,
    //                  -1, -1, -1, -1, BORDER_NONE)!;
    //   Julia      local close_btn = wxBitmapButton(dialog, KwxFFI.ID_ANY(),
    //                  wxArtProvider_GetBitmapBundle(KwxFFI.ART_CLOSE(), KwxFFI.ART_BUTTON(), -1,
    //                  -1).ptr, -1, -1, -1, -1, KwxFFI.BORDER_NONE())
    //   LuaJIT     local close_btn = wx_classes.wxBitmapButton.CreateWithBundle(dialog, wx.ID_ANY,
    //                  wx_classes.wxArtProvider.GetBitmapBundle(wx.ART_CLOSE, wx.ART_BUTTON, -1,
    //                  -1), -1, -1, -1, -1, wx.BORDER_NONE)
    //   Rust       let close_btn = BitmapButton::create_with_bundle(&dialog, constants::ID_ANY(),
    //                  &ArtProvider::get_bitmap_bundle(constants::ART_CLOSE(),
    //                  constants::ART_BUTTON(), wx::support::Size { width: -1, height: -1 })
    //                  .unwrap(), wx::support::Rect::default(), constants::BORDER_NONE());
    //   Fortran    close_btn_bundle = wx_art_provider_get_bitmap_bundle(wxART_CLOSE(),
    //                  wxART_BUTTON(), -1, -1) then
    //              close_btn = wx_bitmap_button_create_with_bundle(form_window, wxID_ANY(),
    //                  close_btn_bundle, -1, -1, -1, -1, wxBORDER_NONE()) then
    //              call wx_bitmap_bundle_delete(close_btn_bundle)
    // Sources: bitmapbutton_gen.go:31, wxBitmapButton_gen.ts:123, wxbitmapbutton_gen.jl:13,
    // wxbitmapbutton_gen.lua:29, src/bitmap_button.rs:69, wx_bitmap_button.f90:53; the art
    // provider: artprovider_gen.go:43, kwx_free_functions_gen.ts:4806, src/art_provider.rs:75,
    // wxartprovider_gen.jl:24, wxartprovider_gen.lua:38, wx_art_provider.f90:63.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const GenLang language = code.get_language();

        // Code::Bundle() spells the art-provider free function per language and takes the
        // wrapper's default size (-1, -1); only the per-lane handle accessor is left to add.
        Code bundle_code(node, language);
        bundle_code.Bundle(wxue::string("Art;wxART_CLOSE|wxART_BUTTON"));
        const std::string bundle(bundle_code.GetCode());

        if (language == GenLang::fortran)
        {
            // The wrapper's bitmap dummy is `class(wxbitmapbundle_t)` (wx_bitmap_button.f90:53),
            // which a function result cannot satisfy, so the bundle lands in a declared local
            // first (CollectFortranTree adds close_btn_bundle and the two modules).
            const std::string bundle_local(FfiLocalName(node, GenLang::fortran) + "_bundle");
            code.Str(bundle_local).Str(" = ").Str(bundle).Eol();
            code.NodeName()
                .Str(" = wx_bitmap_button_create_with_bundle(")
                .Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Comma().Str(bundle_local);
            GenFfiWindowPosSize(code);
            code.Comma().Str(GetFfiFactoryStyle(code, "wxBORDER_NONE")).EndFunction();
            // The art-provider bundle is owned and the constructor copies it, so it is released
            // right after the call.
            code.Eol().Str("call wx_bitmap_bundle_delete(").Str(bundle_local).Str(")");
            return true;
        }

        if (language == GenLang::julia)
        {
            // The bundle overload is the wxBitmapButton() constructor whose bitmap dummy is
            // Ptr{Cvoid} (wxbitmapbutton_gen.jl:13), so the wrapper's .ptr is passed.
            code.AddAuto()
                .NodeName()
                .Str(" = wxBitmapButton(")
                .Str(GetJuliaParentRef(node))
                .Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().Str(bundle).Str(".ptr");
            GenFfiWindowPosSize(code);
            code.Comma().Str(GetFfiFactoryStyle(code, "wxBORDER_NONE")).EndFunction();
            return true;
        }

        if (language == GenLang::luajit)
        {
            // CreateWithBundle unwraps the bitmap wrapper with _H.ptr(bitmap) itself.
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxBitmapButton.CreateWithBundle(")
                .Str(GetLuaJITParentRef(node))
                .Comma();
            code.Str(GetLuaJITIdExpression(node)).Comma().Str(bundle);
            GenFfiWindowPosSize(code);
            code.Comma().Str(GetFfiFactoryStyle(code, "wxBORDER_NONE")).EndFunction();
            return true;
        }

        if (language == GenLang::go)
        {
            // ArtProvider_GetBitmapBundle returns an owned *BitmapBundle (artprovider_gen.go:43),
            // so its native handle is passed.
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxBitmapButtonWithBundle"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Comma().Str(bundle).Str(".Ptr()");
            GenFfiWindowPosSize(code);
            code.Comma().Str(GetFfiFactoryStyle(code, "wxBORDER_NONE")).EndFunction();
            return true;
        }

        if (language == GenLang::rust)
        {
            // BitmapButton::create_with_bundle takes `&impl WxBitmapBundle`
            // (src/bitmap_button.rs:69) and the bundle expression already ends with .unwrap(), so
            // `&` reborrows the temporary for the duration of the statement.
            code.Str("let ").NodeName().Str(" = ").Str(GetRustFactoryName("wxBitmapButton"));
            code.Str("::create_with_bundle(").Str(GetRustParentRef(node)).Comma();
            code.Str(GetRustIdExpression(node)).Comma().Str("&").Str(bundle);
            code.Comma()
                .Str(GetRustRectFromNode(node))
                .Comma()
                .Str(GetFfiFactoryStyle(code, "wxBORDER_NONE"));
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        // TypeScript: createWxBitmapButtonWithBundle takes a Pointer for the bitmap, and the
        // art-provider result is a wrapper whose .ptr is passed; the factory returns
        // `wxBitmapButton | null` and is asserted.
        code.Str("const ").NodeName();
        code.Str(" = ").Str(GetTypeScriptFactoryName("wxBitmapButtonWithBundle")).Str("(");
        code.Str(GetTypeScriptParentRef(node)).Str(", ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Comma().Str(bundle).Str(".ptr");
        GenFfiWindowPosSize(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "wxBORDER_NONE"));
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().Add(" = ").Class("wxBitmapButton").ClassMethod("NewCloseButton(");
    code.ValidParentName().Comma().as_string(prop_id);
    if (code.HasValue(prop_window_name))
    {
        code.Comma().QuotedString(prop_window_name);
    }
    code.EndFunction();

    return true;
}

bool CloseButtonGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/bmpbuttn.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/button.h>", set_src, set_hdr);
    return true;
}

int CloseButtonGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    pugi::xml_node item;
    auto result = BaseGenerator::xrc_sizer_item_created;

    if (node->get_Parent()->is_Sizer())
    {
        GenXrcSizerItem(node, object);
        item = object.append_child("object");
    }
    else
    {
        item = object;
        result = BaseGenerator::xrc_updated;
    }

    item.append_attribute("class").set_value("wxBitmapButton");
    item.append_attribute("name").set_value(node->as_string(prop_var_name));

    item.append_child("close").text().set("1");

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void CloseButtonGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxBitmapButtonXmlHandler");
}
