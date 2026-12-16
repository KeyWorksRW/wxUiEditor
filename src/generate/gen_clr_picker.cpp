/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxColourPickerCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-06-2026]

#include <wx/clrpicker.h>  // wxColourPickerCtrl base header

#include "gen_clr_picker.h"

#include "ffi_names.h"      // GetGoParentRef, GetJuliaParentRef, ...
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

wxObject* ColourPickerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxColourPickerCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                          node->as_wxColour(prop_colour), DlgPoint(node, prop_pos),
                                          DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool ColourPickerGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI colour-picker factory takes the full positional list (parent, id, colour, x, y,
    // width, height, style), but each binding spells its own factory: Go's `wxColorPickerCtrl`
    // factory is validator-free, LuaJIT's is `New`, TypeScript's is `createWxColourPickerCtrlNew`,
    // and kwxFortran's `_create` wants a validator and name while `_new` does not
    // (wx_colour_picker_ctrl.f90:38/119). GenFfiPickerCtor() takes those spelling differences as
    // factory-name overrides.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const std::string style =
            node->HasValue(prop_style) ? node->as_string(prop_style) : "wxCLRP_DEFAULT_STYLE";

        // The initial colour. An unset property is wxBLACK (the C++ emitter's fallback), and each
        // binding already exposes that stock colour under its own spelling.
        wxString html_colour;
        if (node->HasValue(prop_colour))
        {
            html_colour = node->as_wxColour(prop_colour).GetAsString(wxC2S_HTML_SYNTAX);
        }

        const std::string stem = FfiLocalName(node, code.get_language());

        // A custom colour needs a wrapper object the factory can read, so it is materialized as a
        // local and released afterwards. An unset property falls back to wxBLACK, and that too
        // needs a real object in every lane: each binding's native create helper dereferences the
        // handle unconditionally (`*col`, kwx_gen_classes.cpp:876 / kwx_pickerctrl.cpp:40), so a
        // null colour would be a null-pointer dereference rather than "use the default".
        const bool custom_colour = !html_colour.empty();
        const std::string colour_var =
            stem + (code.is_go() || code.is_typescript() ? "Colour" : "_colour");

        const std::string name = custom_colour ? html_colour.ToStdString() : "BLACK";
        if (code.is_fortran())
        {
            code.Str(colour_var)
                .Str(" = wx_colour_create_by_name(")
                .QuotedString(name)
                .Str(")")
                .Eol();
        }
        else if (code.is_rust())
        {
            code.Str("let ")
                .Str(colour_var)
                .Str(" = Colour::create_by_name(")
                .QuotedString(name)
                .Str(")")
                .Str(code.get_traits().stmt_end)
                .Eol();
        }
        else if (code.is_go())
        {
            code.Str(colour_var).Str(" := wx.NewColourByName(").QuotedString(name).Str(")");
            code.Str(code.get_traits().stmt_end).Eol();
            code.Str("defer ")
                .Str(colour_var)
                .Str(".Delete()")
                .Str(code.get_traits().stmt_end)
                .Eol();
        }
        else if (code.is_julia())
        {
            code.Str(colour_var).Str(" = wxColour(").QuotedString(name).Str(")").Eol();
        }
        else if (code.is_luajit())
        {
            code.Str("local ")
                .Str(colour_var)
                .Str(" = wx_classes.wxColour.CreateByName(")
                .QuotedString(name)
                .Str(")")
                .Eol();
        }
        else
        {
            code.Str("const ")
                .Str(colour_var)
                .Str(" = createWxColourUTF8(createWxString(")
                .QuotedString(name)
                .Str(").ptr)!")
                .Str(code.get_traits().stmt_end)
                .Eol();
        }

        // Frees the colour local once the picker has copied it (Fortran, LuaJIT and TypeScript own
        // the wrapper; Go uses defer).
        std::string colour_cleanup;
        if (code.is_fortran())
        {
            colour_cleanup = "call wx_colour_delete(" + colour_var + ")";
        }
        else if (code.is_luajit())
        {
            colour_cleanup = colour_var + ":Delete()";
        }
        else if (code.is_typescript())
        {
            colour_cleanup = colour_var + ".Delete()" + std::string(code.get_traits().stmt_end);
        }

        // The initial colour sits where the picker's value argument belongs: right after the id.
        // Each binding wants it in its own spelling -- Go and TypeScript pass a raw handle, Rust a
        // reference, and the wrapper bindings the wrapper object itself (LuaJIT's `.New` unwraps
        // it).
        auto emit_colour = [&colour_var](Code& emit)
        {
            emit.Comma();
            if (emit.is_go())
            {
                emit.Str(colour_var).Str(".Ptr()");
            }
            else if (emit.is_typescript())
            {
                emit.Str(colour_var + ".ptr");
            }
            else if (emit.is_rust())
            {
                emit.Str("&").Str(colour_var);
            }
            else
            {
                emit.Str(colour_var);
            }
        };

        // Only the factory names differ from the default derivation. Go's is deliberately the
        // validator-free wxColorPickerCtrl, not NewColourPickerCtrl: the latter reaches the
        // generated L1 wxColourPickerCtrl_Create, which dereferences its validator argument
        // unconditionally (`*validator`, kwx_gen_classes.cpp:876), so the `nil` this lane used to
        // pass crashed the program at run time (0xC0000005). wxColorPickerCtrl_Create takes no
        // validator/name and supplies both defaults in C++.
        FfiPickerCtorOptions picker_options;
        picker_options.go_factory = "wx.NewColorPickerCtrl";
        picker_options.fortran_factory = "wx_colour_picker_ctrl_new";
        picker_options.julia_factory = "wxColourPickerCtrl";
        picker_options.luajit_factory = "wx_classes.wxColourPickerCtrl.New";
        picker_options.rust_factory = "ColorPickerCtrl";
        picker_options.typescript_factory = "createWxColourPickerCtrlNew";
        // ColorPickerCtrl::new_full's style dummy is plain i32, not c_long.
        picker_options.rust_style_width = FfiStyleWidth::int_width;
        // Go has already scheduled the colour's release with `defer`, so its trailer stays empty.
        picker_options.emit_trailer = [&](Code& trailer)
        {
            if (!colour_cleanup.empty())
            {
                trailer.Eol().Str(colour_cleanup);
            }
        };
        GenFfiPickerCtor(code, "wxColourPickerCtrl", FfiPickerArgs::before_size, emit_colour, style,
                         picker_options);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma();
    if (!code.node()->as_string(prop_colour).empty())
    {
        code.ColourCode(prop_colour);
    }
    else
    {
        if (code.is_cpp())
        {
            code.Str("*wxBLACK");
        }
        else
        {
            code.Add("wxBLACK");
        }
    }
    code.PosSizeFlags(code::allow_scaling, true, "wxCLRP_DEFAULT_STYLE");

    return true;
}

bool ColourPickerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/clrpicker.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_clrpicker.cpp
// ../../../wxWidgets/src/xrc/xh_clrpicker.cpp

int ColourPickerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxColourPickerCtrl");

    item.append_child("value").text().set(
        node->as_wxColour(prop_colour).GetAsString(wxC2S_HTML_SYNTAX).ToStdString());

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void ColourPickerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxColourPickerCtrlXmlHandler");
}
