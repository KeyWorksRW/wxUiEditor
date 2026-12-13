//////////////////////////////////////////////////////////////////////////
// Purpose:   wxToggleButton generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <array>
#include <string>

#include <wx/tglbtn.h>  // This dummy header includes the proper header file for the

#include "ffi_names.h"      // GetFortranParentRef
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties
#include "write_code.h"     // WriteCode -- Write code to Scintilla or file

#include "gen_toggle_btn.h"

wxObject* ToggleButtonGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxToggleButton(wxStaticCast(parent, wxWindow), wxID_ANY, wxEmptyString,
                           DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    if (node->as_bool(prop_markup))
    {
        widget->SetLabelMarkup(node->as_wxString(prop_label));
    }
    else
    {
        widget->SetLabel(node->as_wxString(prop_label));
    }

    widget->SetValue((node->as_bool(prop_pressed)));

    if (node->HasValue(prop_bitmap))
    {
        widget->SetBitmap(node->as_wxBitmapBundle(prop_bitmap));
    }

    if (node->HasValue(prop_disabled_bmp))
    {
        widget->SetBitmapDisabled(node->as_wxBitmapBundle(prop_disabled_bmp));
    }

    if (node->HasValue(prop_pressed_bmp))
    {
        widget->SetBitmapPressed(node->as_wxBitmapBundle(prop_pressed_bmp));
    }

    if (node->HasValue(prop_focus_bmp))
    {
        widget->SetBitmapFocus(node->as_wxBitmapBundle(prop_focus_bmp));
    }

    if (node->HasValue(prop_current))
    {
        widget->SetBitmapCurrent(node->as_wxBitmapBundle(prop_current));
    }

    if (node->HasValue(prop_position))
    {
        widget->SetBitmapPosition(static_cast<wxDirection>(node->as_int(prop_position)));
    }

    if (node->HasValue(prop_margins))
    {
        widget->SetBitmapMargins(node->as_wxSize(prop_margins));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool ToggleButtonGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    // We do not support changing the "markup" property because while the control displays correctly
    // when markup is set, it does not revert when markup is cleared (at least on Windows where
    // markup controls whether a generic or native version of the button is displayed).

    if (prop->isProp(prop_label))
    {
        auto* ctrl = wxStaticCast(widget, wxToggleButton);
        if (node->as_bool(prop_markup))
        {
            ctrl->SetLabelMarkup(node->as_wxString(prop_label));
        }
        else
        {
            ctrl->SetLabel(node->as_wxString(prop_label));
        }

        return true;
    }
    if (prop->isProp(prop_markup))
    {
        // Turning markup on switches to generic rending of the button. However, you have to
        // recreate it to switch it off and go back to native rendering.

        if (node->as_bool(prop_markup))
        {
            wxStaticCast(widget, wxToggleButton)->SetLabelMarkup(node->as_wxString(prop_label));
            return true;
        }
    }
    else if (prop->isProp(prop_pressed))
    {
        wxStaticCast(widget, wxToggleButton)->SetValue(prop->as_bool());
        return true;
    }

    return false;
}

bool ToggleButtonGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI wrappers construct a toggle button through a factory that takes
    // (parent, id, label, x, y, width, height, style); the generic tail emits the C++ constructor
    // shape, which none of them provide. Go stays on the generic tail: its
    // `wx.NewToggleButton(...)` path already matches the wrapper (togglebutton_gen.go:21).

    if (code.is_fortran())
    {
        // toggleBtn = wx_toggle_button_create(form_window, wxID_ANY(), "MyToggleButton",
        //     -1, -1, -1, -1, 0)  (wx_toggle_button.f90:21).
        code.NodeName().Str(" = wx_toggle_button_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // toggleBtn = wxToggleButton(page, KwxFFI.ID_ANY(), "MyToggleButton", -1, -1, -1, -1, 0)
        // (wxtogglebutton_gen.jl:3).
        code.AddAuto()
            .NodeName()
            .Str(" = wxToggleButton(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local toggleBtn = wx_classes.wxToggleButton.Create(page, wx.ID_ANY, "MyToggleButton",
        //     -1, -1, -1, -1, 0)  (wxtogglebutton_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxToggleButton.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let toggle_btn = ToggleButton::new(&page, "MyToggleButton");
        // The kwxRust builder derives id/rect/style itself (toggle_button.rs:56); the snake_case
        // local is the binding the sizer lines already reference.
        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxToggleButton")).Str("::new(");
        code.Str(GetRustParentRef(code.node())).Comma();
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_typescript())
    {
        // const toggleBtn = createWxToggleButton(page.ptr, ID_ANY,
        //     createWxString("MyToggleButton").ptr, -1, -1, -1, -1, 0)!;
        // (wxToggleButton_gen.ts:39).
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxToggleButton"))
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
        code.Str(", createWxString(");
        if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Str(").ptr");
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma();

    // If prop_markup is set, then the label will be set in SettingsCode()
    if (code.HasValue(prop_label) && !code.IsTrue(prop_markup))
    {
        code.QuotedString(prop_label);
    }
    else
    {
        code.Add("wxEmptyString");
    }

    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool ToggleButtonGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_pressed))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetValue(").True().EndFunction();
    }

    if (code.IsTrue(prop_markup) && code.HasValue(prop_label))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetLabelMarkup(")
            .QuotedString(prop_label)
            .EndFunction();
    }

    if (code.HasValue(prop_bitmap))
    {
        if (code.HasValue(prop_position))
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetBitmapPosition(")
                .as_string(prop_position)
                .EndFunction();
        }

        if (code.HasValue(prop_margins))
        {
            auto size = code.node()->as_wxSize(prop_margins);
            code.Eol(eol_if_needed).NodeName().Function("SetBitmapMargins(");
            code.itoa(size.GetWidth()).Comma().itoa(size.GetHeight()).EndFunction();
        }

        if (code.is_cpp())
        {
            GenBtnBitmapCode(code.node(), code.GetCode());
        }
        else
        {
            PythonBtnBitmapCode(code);
        }
    }

    return true;
}

bool ToggleButtonGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/tglbtn.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

int ToggleButtonGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item,
                           node->HasValue(prop_label) ? "wxToggleButton" : "wxBitmapToggleButton");

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_pressed, "checked")

    GenXrcBitmap(node, item, xrc_flags);
    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void ToggleButtonGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxToggleButtonXmlHandler");
}

//////////////////////////////////////////  BitmapToggleButtonGenerator
/////////////////////////////////////////////

wxObject* BitmapToggleButtonGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxBitmapToggleButton(wxStaticCast(parent, wxWindow), wxID_ANY, wxNullBitmap,
                                            DlgPoint(node, prop_pos), DlgSize(node, prop_size),
                                            GetStyleInt(node));

    widget->SetValue((node->as_bool(prop_pressed)));

    if (node->HasValue(prop_bitmap))
    {
        widget->SetBitmap(node->as_wxBitmapBundle(prop_bitmap));
    }

    if (node->HasValue(prop_disabled_bmp))
    {
        widget->SetBitmapDisabled(node->as_wxBitmapBundle(prop_disabled_bmp));
    }

    if (node->HasValue(prop_pressed_bmp))
    {
        widget->SetBitmapPressed(node->as_wxBitmapBundle(prop_pressed_bmp));
    }

    if (node->HasValue(prop_focus_bmp))
    {
        widget->SetBitmapFocus(node->as_wxBitmapBundle(prop_focus_bmp));
    }

    if (node->HasValue(prop_current))
    {
        widget->SetBitmapCurrent(node->as_wxBitmapBundle(prop_current));
    }

    if (node->HasValue(prop_position))
    {
        widget->SetBitmapPosition(static_cast<wxDirection>(node->as_int(prop_position)));
    }

    if (node->HasValue(prop_margins))
    {
        widget->SetBitmapMargins(node->as_wxSize(prop_margins));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool BitmapToggleButtonGenerator::OnPropertyChange(wxObject* widget, Node* /* node */,
                                                   NodeProperty* prop)
{
    if (prop->isProp(prop_pressed))
    {
        wxStaticCast(widget, wxToggleButton)->SetValue(prop->as_bool());
        return true;
    }

    return false;
}

// The default bitmap the wrapper factories take. Every binding needs a real wxBitmap object: the
// C constructor dereferences the handle (kwxFFI/src/wx_tglbtn.cpp:45 `new wxBitmapToggleButton(...,
// *bitmap, ...)`), so a null handle crashes. `wxNullBitmap` itself is bound under a per-language
// spelling -- Null_Bitmap() (go/functions_gen.go:11, kwxJulia wx_freefuncs_gen.jl:7,
// kwxLuaJIT kwxffi_freefuncs_idiomatic_gen.lua:12), wx_bitmap_create_default
// (wx_bitmap.f90:258), Bitmap::create_default (src/bitmap.rs:202) and createWxBitmapDefault
// (wxBitmap_gen.ts:214). The old hardcoded `wxNullBitmap` literal exists in no binding.
static std::string FfiNullBitmapArgument(GenLang language)
{
    switch (language)
    {
        case GenLang::fortran:
            return "wx_bitmap_create_default()";
        case GenLang::go:
            return "wx.Null_Bitmap()";
        case GenLang::julia:
            return "Null_Bitmap()";
        case GenLang::luajit:
            return "wx_classes.wxBitmap.CreateDefault()";
        case GenLang::rust:
            // new_full takes `&impl WxBitmap`; the temporary lives until the statement ends.
            return "&Bitmap::create_default()";
        default:  // GenLang::typescript
            return "createWxBitmapDefault()!.ptr";
    }
}

bool BitmapToggleButtonGenerator::ConstructionCode(Code& code)
{
    // wxBitmapToggleButton is a plain window whose bitmap is set AFTER construction, so the six
    // kwxFFI lanes construct it through the factory:
    //   Fortran    wx_bitmap_toggle_button_create(parent, id, bitmap, x, y, w, h, style)
    //              (wx_bitmap_toggle_button.f90:21)
    //   Julia      wxBitmapToggleButton(parent, id, bitmap, x, y, w, h, style)
    //              (wxbitmaptogglebutton_gen.jl:3)
    //   LuaJIT     wx_classes.wxBitmapToggleButton.Create(...) (wxbitmaptogglebutton_gen.lua:22)
    //   Go         wx.NewBitmapToggleButton(...) (bitmaptogglebutton_gen.go:21)
    //   Rust       BitmapToggleButton::new_full(&parent, id, &bitmap, rect, style)
    //              (src/bitmap_toggle_button.rs:62)
    //   TypeScript createWxBitmapToggleButton(...) (wxBitmapToggleButton_gen.ts:32, asserted)
    // The old path emitted the C++ constructor with a `wxNullBitmap` argument -- a literal no
    // binding exports, and the parent came from ValidParentName(), which has no FFI spelling.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const std::string bitmap_argument = FfiNullBitmapArgument(code.get_language());

        if (code.is_fortran())
        {
            // The wrapper's bitmap dummy is `class(wxbitmap_t), intent(in)`
            // (wx_bitmap_toggle_button.f90:23) and a function result cannot satisfy a polymorphic
            // dummy, so the default bitmap is materialized in the declared local
            // `<local>_null_bitmap` (CollectFortranTree) and released after the constructor copied
            // it.
            const std::string null_bitmap = FfiLocalName(node, GenLang::fortran) + "_null_bitmap";
            code.Str(null_bitmap).Str(" = ").Str(bitmap_argument).Eol();
            code.NodeName()
                .Str(" = wx_bitmap_toggle_button_create(")
                .Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node)).Comma().Str(null_bitmap);
            GenFortranWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            code.Eol().Str("call wx_bitmap_delete(").Str(null_bitmap).Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxBitmapToggleButton(")
                .Str(GetJuliaParentRef(node))
                .Comma();
            code.Str(GetJuliaIdExpression(node)).Comma().Str(bitmap_argument);
            GenJuliaWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxBitmapToggleButton.Create(")
                .Str(GetLuaJITParentRef(node))
                .Comma();
            code.Str(GetLuaJITIdExpression(node)).Comma().Str(bitmap_argument);
            GenLuaJITWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxBitmapToggleButton"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            code.Comma().Str(bitmap_argument);
            GenGoWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            code.Str("let ").NodeName().Str(" = ").Str(GetRustFactoryName("wxBitmapToggleButton"));
            code.Str("::new_full(").Str(GetRustParentRef(node)).Comma();
            code.Str(GetRustIdExpression(node)).Comma().Str(bitmap_argument);
            code.Comma().Str(GetRustRectFromNode(node));
            code.Comma().Str(GetFfiFactoryStyle(code, "0"));
            code.Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxBitmapToggleButton"))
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
        code.Str(", ").Str(bitmap_argument);
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma();

    code.Add("wxNullBitmap");

    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

// The five bitmap properties a wxBitmapToggleButton can carry, in the order the native path sets
// them (gen_common.cpp btn_bmp_types), with the wrapper member that sets each one. `SetBitmap`
// is the only one that takes a direction; every other setter takes the bitmap alone.
struct FfiToggleBitmap
{
    GenEnum::PropName prop_name;
    const char* member;        // SetBitmap / SetBitmapPressed / ...
    const char* julia_member;  // set_bitmap! / set_bitmap_pressed! / ...
    const char* local_suffix;  // appended to the node's FFI local for the Fortran bundle handle
};

inline constexpr auto ffi_toggle_bitmaps = std::to_array<FfiToggleBitmap>({
    { .prop_name = prop_bitmap,
      .member = "SetBitmap",
      .julia_member = "set_bitmap!",
      .local_suffix = "bitmap" },
    { .prop_name = prop_disabled_bmp,
      .member = "SetBitmapDisabled",
      .julia_member = "set_bitmap_disabled!",
      .local_suffix = "disabled" },
    { .prop_name = prop_pressed_bmp,
      .member = "SetBitmapPressed",
      .julia_member = "set_bitmap_pressed!",
      .local_suffix = "pressed" },
    { .prop_name = prop_focus_bmp,
      .member = "SetBitmapFocus",
      .julia_member = "set_bitmap_focus!",
      .local_suffix = "focus" },
    { .prop_name = prop_current,
      .member = "SetBitmapCurrent",
      .julia_member = "set_bitmap_current!",
      .local_suffix = "current" },
});

// Emits the bitmap setters for the six kwxFFI lanes. The bundle expression comes from
// Code::Bundle(), whose FFI path yields a wrapper for an Art bundle and a raw Pointer for the
// SVG/base64 forms; each lane takes its own accessor, so the shape is spelled here rather than
// derived:
//   Fortran    cb_bundle = <bundle> / cb_bundle%ptr = <raw> then
//              call wx_any_button_set_bitmap(obj, cb_bundle, wxLEFT()) and
//              call wx_bitmap_bundle_delete(cb_bundle) -- the dummy is
//              class(wxbitmapbundle_t), which a function result cannot satisfy
//              (wx_any_button.f90:91)
//   Julia      set_bitmap!(obj, <bundle>, KwxFFI.LEFT()) (wxanybutton_gen.jl:43)
//   LuaJIT     obj:SetBitmap(<bundle>, wx.LEFT) (wxanybutton_gen.lua:53)
//   Go         obj.SetBitmap(<bundle>.Ptr(), wx.LEFT) (anybutton_gen.go:101)
//   Rust       obj.set_bitmap(&<bundle>, constants::LEFT()) (src/any_button.rs:126)
//   TypeScript obj.SetBitmap(<bundle>.ptr, LEFT) (wxAnyButton_gen.ts:64)
static void GenFfiToggleBitmapSettings(Code& code)
{
    Node* node = code.node();
    const GenLang language = code.get_language();
    const std::string node_name(FfiLocalName(node, language));

    // SetBitmap's direction argument. The native path leaves it at wxLEFT when no position is set,
    // so the same default is spelled in each binding's constant form.
    std::string direction_name("wxLEFT");
    if (node->HasValue(prop_position))
    {
        direction_name = node->as_string(prop_position);
    }
    const std::string direction = GetFfiWxConstant(code, direction_name);

    for (const auto& bitmap: ffi_toggle_bitmaps)
    {
        if (!node->HasValue(bitmap.prop_name))
        {
            continue;
        }

        Code bundle_code(node, language);
        bundle_code.Bundle(bitmap.prop_name);
        const std::string bundle = bundle_code.GetCode();
        if (bundle.empty())
        {
            // A bundle form no emitter can express in this language (Rust has no SVG/base64
            // ffibundle path) would otherwise emit `set_bitmap(&, ...)`. Skipping the setter keeps
            // the generated file compiling; the class is already reported through the property
            // gate when the bitmap cannot be expressed.
            continue;
        }
        const std::string description = node->as_string(bitmap.prop_name);
        const bool is_art = description.contains("Art");

        if (language == GenLang::fortran)
        {
            const std::string bundle_local = node_name + "_" + bitmap.local_suffix;
            if (is_art)
            {
                code.Str(bundle_local).Str(" = ").Str(bundle);
            }
            else
            {
                code.Str(bundle_local).Str("%ptr = ").Str(bundle);
            }
            code.Eol();
        }

        auto fix_argument = [&](Code& call)
        {
            if (language == GenLang::fortran)
            {
                call.Str(node_name).Str("_").Str(bitmap.local_suffix);
                if (bitmap.prop_name == prop_bitmap)
                {
                    call.Comma().Str(direction);
                }
                return;
            }
            if (language == GenLang::go)
            {
                call.Str(bundle).Str(".Ptr()");
                if (bitmap.prop_name == prop_bitmap)
                {
                    call.Comma().Str(direction);
                }
                return;
            }
            if (language == GenLang::typescript)
            {
                // The TS Art-provider expression already ends with the non-null assertion
                // (`wxArtProvider_GetBitmapBundle(...)!`, image_gen.cpp GenerateARTBundle), so only
                // the .ptr accessor is appended; the SVG/base64 emitters already yield a raw
                // Pointer.
                call.Str(bundle);
                if (is_art)
                {
                    call.Str(".ptr");
                }
                if (bitmap.prop_name == prop_bitmap)
                {
                    call.Comma().Str(direction);
                }
                return;
            }
            if (language == GenLang::rust)
            {
                call.Str("&").Str(bundle);
                if (bitmap.prop_name == prop_bitmap)
                {
                    call.Comma().Str(direction);
                }
                return;
            }
            // Julia and LuaJIT pass the wrapper itself.
            call.Str(bundle);
            if (bitmap.prop_name == prop_bitmap)
            {
                call.Comma().Str(direction);
            }
        };

        GenFfiCall(code, { "wxAnyButton", bitmap.member, bitmap.julia_member, "" }, fix_argument);

        if (language == GenLang::fortran)
        {
            // The art-provider bundle is owned; the setter copies it, so it is released right
            // after the call (the shape kwxFortran/samples/animate/animate.f90:920-923 uses).
            if (is_art)
            {
                code.Eol()
                    .Str("call wx_bitmap_bundle_delete(")
                    .Str(node_name)
                    .Str("_")
                    .Str(bitmap.local_suffix)
                    .Str(")");
            }
        }

        code.Eol();
    }
}

bool BitmapToggleButtonGenerator::SettingsCode(Code& code)
{
    if (code.is_ffi())
    {
        const Node* node = code.node();

        // SetValue, SetBitmapPosition and SetBitmapMargins are members of wxBitmapToggleButton /
        // wxAnyButton. The Fortran wrapper of each is a subroutine returning nothing but taking the
        // receiver first, and wx_any_button_* lives in a module no node class names, so those three
        // statements are spelled out (CollectFortranTree imports wx_any_button for this class).
        // The other five lanes call the member through GenFfiCall():
        // set_value!(obj, true) (wxbitmaptogglebutton_gen.jl:23), obj:SetValue(true)
        // (wxbitmaptogglebutton_gen.lua:36), obj.SetValue(true) (bitmaptogglebutton_gen.go:39),
        // obj.set_value(true) (src/bitmap_toggle_button.rs:76), obj.SetValue(true)
        // (wxBitmapToggleButton_gen.ts:22).
        if (code.IsTrue(prop_pressed))
        {
            if (code.is_fortran())
            {
                code.Str("call wx_bitmap_toggle_button_set_value(")
                    .Str(FfiLocalName(node, GenLang::fortran))
                    .Str(", .true.)");
            }
            else
            {
                GenFfiCall(code, { "wxBitmapToggleButton", "SetValue", "set_value!", "" },
                           [&](Code& call)
                           {
                               call.True();
                           });
            }
            code.Eol();
        }

        // The native path applies the bitmap position and margins before the bitmaps themselves.
        if (node->HasValue(prop_bitmap) && node->HasValue(prop_position))
        {
            const std::string direction = GetFfiWxConstant(code, node->as_string(prop_position));
            if (code.is_fortran())
            {
                code.Str("call wx_any_button_set_bitmap_position(")
                    .Str(FfiLocalName(node, GenLang::fortran))
                    .Comma()
                    .Str(direction)
                    .Str(")");
            }
            else
            {
                GenFfiCall(code, { "wxAnyButton", "SetBitmapPosition", "set_bitmap_position!", "" },
                           [&](Code& call)
                           {
                               call.Str(direction);
                           });
            }
            code.Eol();
        }
        if (node->HasValue(prop_bitmap) && node->HasValue(prop_margins))
        {
            const wxSize size = node->as_wxSize(prop_margins);
            if (code.is_fortran())
            {
                code.Str("call wx_any_button_set_bitmap_margins(")
                    .Str(FfiLocalName(node, GenLang::fortran))
                    .Comma()
                    .itoa(size.GetWidth())
                    .Comma()
                    .itoa(size.GetHeight())
                    .Str(")");
            }
            else
            {
                GenFfiCall(code, { "wxAnyButton", "SetBitmapMargins", "set_bitmap_margins!", "" },
                           [&](Code& call)
                           {
                               call.itoa(size.GetWidth()).Comma().itoa(size.GetHeight());
                           });
            }
            code.Eol();
        }

        GenFfiToggleBitmapSettings(code);

        // Trim the trailing line feed the helper leaves so GenSettings() does not write a blank
        // line between this block and the next emitted statement.
        while (!code.empty() && code.back() == '\n')
        {
            code.pop_back();
        }
        return true;
    }

    if (code.IsTrue(prop_pressed))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetValue(").True().EndFunction();
    }

    if (code.HasValue(prop_bitmap))
    {
        if (code.HasValue(prop_position))
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetBitmapPosition(")
                .as_string(prop_position)
                .EndFunction();
        }

        if (code.HasValue(prop_margins))
        {
            const wxSize size = code.node()->as_wxSize(prop_margins);
            code.Eol(eol_if_needed).NodeName().Function("SetBitmapMargins(");
            code.itoa(size.GetWidth()).Comma().itoa(size.GetHeight()).EndFunction();
        }

        if (code.is_cpp())
        {
            GenBtnBitmapCode(code.node(), code.GetCode());
        }
        else
        {
            PythonBtnBitmapCode(code);
        }
    }

    return true;
}

bool BitmapToggleButtonGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                              std::set<std::string>& set_hdr,
                                              GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/tglbtn.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    return true;
}

int BitmapToggleButtonGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxBitmapToggleButton");

    ADD_ITEM_BOOL(prop_pressed, "checked")

    GenXrcBitmap(node, item, xrc_flags);
    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void BitmapToggleButtonGenerator::RequiredHandlers(Node* /* node */,
                                                   std::set<std::string>& handlers)
{
    // This handler also handles wxBitmapToggleButton
    handlers.emplace("wxToggleButtonXmlHandler");
}
