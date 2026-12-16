//////////////////////////////////////////////////////////////////////////
// Purpose:   wxStaticBitmap generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [08-09-2026]

#include <wx/generic/statbmpg.h>  // wxGenericStaticBitmap header
#include <wx/statbmp.h>           // wxStaticBitmap class interface

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // FfiLocalName, Get*ParentRef, Get*IdExpression
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "gen_static_bmp.h"

wxObject* StaticBitmapGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxGenericStaticBitmap(
        wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxBitmapBundle(prop_bitmap),
        DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    if (auto value = node->as_string(prop_scale_mode); value != "None")
    {
        if (value == "Fill")
        {
            widget->SetScaleMode(wxStaticBitmap::Scale_Fill);
        }
        else if (value == "AspectFit")
        {
            widget->SetScaleMode(wxStaticBitmap::Scale_AspectFit);
        }
        else if (value == "AspectFill")
        {
            widget->SetScaleMode(wxStaticBitmap::Scale_AspectFill);
        }
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

// wxBitmapBundle rasterizes an SVG at the bundle's default size and wxGenericStaticBitmap then
// stretches that raster to the control's size. With Scale_Fill, rasterizing at the control's size
// keeps the image sharp instead of upscaling a small bitmap.
//
// AspectFit/AspectFill must not be included here: they use the bundle's default size as the base
// for their aspect-ratio math, so overriding it would change their layout.
static wxSize get_SvgBundleSize(Node* node)
{
    if (node->as_string(prop_scale_mode) != "Fill" || !node->HasValue(prop_bitmap) ||
        !node->as_string(prop_bitmap).starts_with("SVG"))
    {
        return wxDefaultSize;
    }

    const wxSize size = node->as_wxSize(prop_size);
    if (size.x > 0 && size.y > 0)
    {
        return size;
    }

    return wxDefaultSize;
}

// The FFI lanes construct through the bundle overload of the class factory -- the only form that
// accepts a wxBitmapBundle. Per lane:
//   Go         wx.NewStaticBitmapWithBundle(parent.Ptr(), wx.ID_ANY, bundle.Ptr(), ...)
//   TypeScript createWxStaticBitmapWithBundle(page.ptr, ID_ANY, bundle.ptr, ...)!
//   Rust       StaticBitmap::create_with_bundle(&page, constants::ID_ANY(), &bundle, rect, 0)
//   Julia      wxStaticBitmap(page, KwxFFI.ID_ANY(), bundle.ptr, -1, -1, -1, -1, 0)
//   LuaJIT     wx_classes.wxStaticBitmap.CreateWithBundle(page, wx.ID_ANY, bundle, ...)
//   Fortran    bmp_bundle = <bundle> then
//              wx_static_bitmap_create_with_bundle(page, wxID_ANY(), bmp_bundle, ...)
//
// Fortran needs two statements because its bitmap dummy is `class(wxbitmapbundle_t)`, which a
// function result cannot satisfy; the handle is therefore materialized into `bmp_bundle`, declared
// by CollectFortranTree(). The other five pass the expression directly.
static void GenFfiStaticBitmap(Code& code, const wxue::string& description,
                               const wxSize& svg_size_def)
{
    Node* node = code.node();
    const GenLang language = code.get_language();

    // Build the bundle in its own Code so the constructor head can be written first; Bundle() may
    // insert line breaks, which is fine inside an argument list.
    Code bundle_code(node, language);
    bundle_code.Bundle(description, svg_size_def);
    const std::string bundle = bundle_code.GetCode();

    const std::string local(FfiLocalName(node, GenLang::fortran));

    if (language == GenLang::fortran)
    {
        // The art-provider accessor returns the wrapper handle itself (wx_bitmapbundle_t,
        // wx_art_provider.f90:63), so it is assigned whole. The SVG/base64 emitters return a raw
        // c_ptr from the C interface (wxBitmapBundle_CreateFromSVGBase64,
        // kwxffi_gdi.f90:7725), which only fills the handle's `ptr` member.
        if (description.contains("Art"))
        {
            code.Str(local).Str("_bundle = ").Str(bundle);
        }
        else
        {
            code.Str(local).Str("_bundle%ptr = ").Str(bundle);
        }
        code.Eol();
        code.NodeName()
            .Str(" = wx_static_bitmap_create_with_bundle(")
            .Str(GetFortranParentRef(node));
        code.Comma().Str(GetFortranIdExpression(node)).Comma().Str(local).Str("_bundle");
        GenFfiWindowPosSize(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "0")).Str(")");
        // The art-provider bundle is owned (its `owned` member is true), and the constructor copies
        // it -- the compiled port releases it right after the call
        // (kwxFortran/samples/animate/animate.f90:920-923).
        if (description.contains("Art"))
        {
            code.Eol().Str("call wx_bitmap_bundle_delete(").Str(local).Str("_bundle)");
        }
        return;
    }

    if (language == GenLang::go)
    {
        // The bundle factory returns an owned *BitmapBundle, so the handle is passed with .Ptr().
        code.NodeName().Str(" := ").Str(GetGoFactoryName("wxStaticBitmapWithBundle")).Str("(");
        code.Str(GetGoParentRef(node));
        GenGoWindowIdArg(code);
        code.Comma().Str(bundle).Str(".Ptr()");
        GenFfiWindowPosSize(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "0")).Str(")");
        return;
    }

    if (language == GenLang::typescript)
    {
        // createWxStaticBitmapWithBundle takes `Pointer` for the bitmap; the factory returns
        // `wxStaticBitmap | null` and is asserted. An art-provider bundle is a wrapper, so its .ptr
        // is passed; the SVG/base64 emitters already yield a raw Pointer (kwx.wxBitmapBundle_*).
        code.Str("const ").NodeName().Str(" = ").Str(
            GetTypeScriptFactoryName("wxStaticBitmapWithBundle"));
        code.Str("(").Str(GetTypeScriptParentRef(node)).Str(", ");
        if (node->HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Comma().Str(bundle);
        if (description.contains("Art"))
        {
            code.Str(".ptr");
        }
        GenFfiWindowPosSize(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "0"));
        code.Str(")!").Str(code.get_traits().stmt_end);
        return;
    }

    if (language == GenLang::rust)
    {
        // StaticBitmap::create_with_bundle(parent, id, bitmap, rect, style) --
        // src/static_bitmap.rs:65. The bundle expression already ends with `.unwrap()`, so `&`
        // reborrows the temporary for the duration of the enclosing statement.
        code.Str("let ").NodeName().Str(" = ").Str(GetRustFactoryName("wxStaticBitmap"));
        code.Str("::create_with_bundle(").Str(GetRustParentRef(node)).Comma();
        std::string id_name = node->HasValue(prop_id) ? node->as_string(prop_id) : "wxID_ANY";
        if (id_name.starts_with("wx"))
        {
            id_name.erase(0, 2);
        }
        code.Str(code.FfiConstant(id_name)).Comma().Str("&").Str(bundle);
        const wxSize size = node->as_wxSize(prop_size);
        code.Comma();
        if (size == wxDefaultSize)
        {
            code.Str("wx::support::Rect::default()");
        }
        else
        {
            code.Str("wx::support::Rect { x: -1, y: -1, width: ")
                .itoa(size.x)
                .Str(", height: ")
                .itoa(size.y)
                .Str(" }");
        }
        code.Comma().Str(GetFfiFactoryStyle(code, "0"));
        code.Str(")").Str(code.get_traits().stmt_end);
        return;
    }

    if (language == GenLang::julia)
    {
        // The bundle overload dispatches on the second constructor: it takes `Ptr{Cvoid}`, so the
        // bundle's .ptr is passed (kwxJulia samples/animate/animate.jl:562).
        code.AddAuto().NodeName().Str(" = wxStaticBitmap(").Str(GetJuliaParentRef(node)).Comma();
        code.Str(GetJuliaIdExpression(node)).Comma().Str(bundle).Str(".ptr");
        GenFfiWindowPosSize(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "0"));
        code.Str(")");
        return;
    }

    // LuaJIT: CreateWithBundle unwraps the bitmap with _H.ptr(bitmap) itself.
    code.AddAuto().NodeName().Str(" = wx_classes.wxStaticBitmap.CreateWithBundle(");
    code.Str(GetLuaJITParentRef(node)).Comma().Str(GetLuaJITIdExpression(node)).Comma().Str(bundle);
    GenFfiWindowPosSize(code);
    code.Comma().Str(GetFfiFactoryStyle(code, "0"));
    code.Str(")");
}

bool StaticBitmapGenerator::ConstructionCode(Code& code)
{
    if (code.is_cpp())
    {
        GenCppConstruction(code);
    }
    else
    {
        if (code.HasValue(prop_bitmap))
        {
            const bool use_generic_version = (code.node()->as_string(prop_scale_mode) != "None");
            const wxSize svg_size_def = get_SvgBundleSize(code.node());

            if (code.is_python())
            {
                const bool is_list_created = PythonBitmapList(code, prop_bitmap);
                if (!use_generic_version)
                {
                    code.NodeName()
                        .CreateClass()
                        .ValidParentName()
                        .Comma()
                        .as_string(prop_id)
                        .Comma();
                }
                else
                {
                    code.NodeName()
                        .CreateClass("GenericStaticBitmap")
                        .ValidParentName()
                        .Comma()
                        .as_string(prop_id)
                        .Comma();
                }

                if (is_list_created)
                {
                    code += "wx.BitmapBundle.FromBitmaps(bitmaps)";
                }
                else
                {
                    code.Bundle(prop_bitmap, svg_size_def);
                }
            }
            else if (code.is_ruby())
            {
                if (!use_generic_version)
                {
                    code.NodeName()
                        .CreateClass()
                        .ValidParentName()
                        .Comma()
                        .as_string(prop_id)
                        .Comma();
                }
                else
                {
                    code.NodeName()
                        .CreateClass("GenericStaticBitmap")
                        .ValidParentName()
                        .Comma()
                        .as_string(prop_id)
                        .Comma();
                }

                code.Bundle(prop_bitmap, svg_size_def);
            }
            else if (code.is_ffi())
            {
                // The bundle overload of the class factory, in the shape each binding declares --
                // GenFfiStaticBitmap() spells all six. The generic CreateClass()/Bundle() pair this
                // replaced emitted the native shape, which passed a wxSize object the kwxFFI
                // art-provider free function does not take (Go: `too many arguments in conversion
                // to wx.Size`; TypeScript: `typeof wxSize is not callable`).
                GenFfiStaticBitmap(code, code.node()->as_string(prop_bitmap), svg_size_def);
                return true;
            }
            code.PosSizeFlags();
        }
        else
        {
            code.NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id).Comma();
            code.Add("wxNullBitmap");
            code.PosSizeFlags();
        }
    }

    return true;
}

void StaticBitmapGenerator::GenCppConstruction(Code& code)
{
    Node* node = code.node();  // for convenience
    ClassOverrideType class_override_type = GetClassOverrideType(node);
    if (class_override_type == ClassOverrideType::None &&
        node->as_string(prop_scale_mode) != "None")
    {
        // If we are using a scale mode, we must use the wxGenericStaticBitmap.
        class_override_type = ClassOverrideType::Generic;
    }

    if (node->HasValue(prop_bitmap))
    {
        const wxue::string& description = node->as_string(prop_bitmap);
        wxue::string bundle_code;
        const bool is_vector_code =
            GenerateBundleCode(description, bundle_code, get_SvgBundleSize(node));
        code.UpdateBreakAt();

        if (is_vector_code)
        {
            if (bundle_code.starts_with("{\n\t"))
            {
                bundle_code.erase(0, 3);
                code.OpenBrace();
                // Do NOT call CloseBrace() here. The closing brace emitted via
                // need_closing_brace by BaseCodeGenerator after SettingsCode and
                // the sizer Add() call -- closing it here would strand
                // SetScaleMode(...) and Add(...) outside the vector scope.
                code += bundle_code;
            }
            code.Tab();
        }

        if (node->is_Local())
        {
            code << "auto* ";
        }

        switch (class_override_type)
        {
            case ClassOverrideType::Generic:
                code.NodeName() << " = new wxGenericStaticBitmap(";
                break;
            case ClassOverrideType::Subclass:
                code.NodeName() << " = new " << node->as_string(prop_subclass) << "(";
                if (node->HasValue(prop_subclass_params))
                {
                    code += node->as_string(prop_subclass_params);
                    code.RightTrim();
                    if (code.back() != ',')
                    {
                        code.Comma();
                    }
                    else
                    {
                        code += ' ';
                    }
                }
                break;
            case ClassOverrideType::None:
                code.NodeName() << " = new wxStaticBitmap(";
                break;
        }

        code.ValidParentName().Comma().as_string(prop_id).Comma();

        if (!is_vector_code)
        {
            code += bundle_code;
        }
        else  // bundle_code contains a vector
        {
            code += "wxBitmapBundle::FromBitmaps(bitmaps)";
        }
    }
    else  // no bitmap
    {
        if (node->is_Local())
        {
            code << "auto* ";
        }

        switch (class_override_type)
        {
            case ClassOverrideType::Generic:
                code.NodeName() << " = new wxGenericStaticBitmap(";
                break;
            case ClassOverrideType::Subclass:
                code.NodeName() << " = new " << node->as_string(prop_subclass) << "(";
                if (node->HasValue(prop_subclass_params))
                {
                    code += node->as_string(prop_subclass_params);
                    code.RightTrim();
                    if (code.back() != ',')
                    {
                        code.Comma();
                    }
                    else
                    {
                        code += ' ';
                    }
                }
                break;
            case ClassOverrideType::None:
                code.NodeName() << " = new wxStaticBitmap(";
                break;
        }

        code.ValidParentName().Comma().as_string(prop_id).Comma();
        code += "wxNullBitmap";
    }

    code.PosSizeFlags();
}

bool StaticBitmapGenerator::SettingsCode(Code& code)
{
    if (code.node()->as_string(prop_scale_mode) != "None")
    {
        // C++ and wxRuby3 use wxStaticBitmap::ScaleMode, wxPython uses
        // wxGenericStaticBitmap::ScaleMode
        if (!code.is_python())
        {
            code.NodeName().Function("SetScaleMode(").Add("wxStaticBitmap");
        }
        else
        {
            code.NodeName().Function("SetScaleMode(").Add("wxGenericStaticBitmap");
        }
        if (code.is_cpp())
        {
            code += "::Scale_";
            code.as_string(prop_scale_mode);
        }
        else if (code.is_ruby())
        {
            wxue::string mode = code.node()->as_string(prop_scale_mode);
            if (mode == "Fill")
            {
                mode = "::ScaleMode::Scale_Fill";
            }
            else if (mode == "AspectFit")
            {
                mode = "::ScaleMode::Scale_AspectFit";
            }
            else if (mode == "AspectFill")
            {
                mode = "::ScaleMode::Scale_AspectFill";
            }
            code.Str(mode).EndFunction();
            return true;
        }
        else
        {
            code += ".Scale_";
            code.as_string(prop_scale_mode);
        }
        code.EndFunction();
    }
    return true;
}

bool StaticBitmapGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    if (node->as_string(prop_scale_mode) != "None" ||
        node->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        InsertGeneratorInclude(node, "#include <wx/generic/statbmpg.h>", set_src, set_hdr);
    }
    else
    {
        InsertGeneratorInclude(node, "#include <wx/statbmp.h>", set_src, set_hdr);
    }

    // Add wxBitmapBundle header -- the BaseCodeGenerator class will see it and replace it with a
    // conditional include if needed.
    set_src.insert("#include <wx/bmpbndl.h>");
    return true;
}

int StaticBitmapGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxStaticBitmap");
    GenXrcBitmap(node, item, xrc_flags);

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->HasValue(prop_scale_mode) && node->as_string(prop_scale_mode) != "None")
        {
            item.append_child(pugi::node_comment)
                .set_value(" scale mode cannot be set in the XRC file. ");
        }

        GenXrcComments(node, item);
    }

    return result;
}

void StaticBitmapGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxStaticBitmapXmlHandler");
    handlers.emplace("wxBitmapXmlHandler");
}
