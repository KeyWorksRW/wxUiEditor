/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxFontPickerCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-06-2026]

#include <wx/fontpicker.h>

#include "gen_font_picker.h"

#include "ffi_names.h"      // GetGoParentRef, GetJuliaParentRef, ...
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

wxObject* FontPickerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxFontPickerCtrl(
        wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxFont(prop_initial_font),
        DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    if (node->as_int(prop_max_point_size) != 100)
    {
        widget->SetMaxPointSize(node->as_int(prop_max_point_size));
    }

    if (node->as_string(prop_min_point_size) != "0")
    {
        widget->SetMinPointSize(node->as_int(prop_min_point_size));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool FontPickerGenerator::ConstructionCode(Code& code)
{
    // Every kwxFFI font-picker factory takes the full positional list (parent, id, initial, x, y,
    // width, height, style); the C++ shape `wxFontPickerCtrl(parent, id, font, ...)` names nothing
    // callable there (fontpickerctrl_gen.go:55, wx_font_picker_ctrl.f90:63). The initial font is a
    // required argument in all six bindings, so each lane materializes one and (where the language
    // requires it) frees it once the picker has copied it.
    if (code.is_ffi())
    {
        Node* node = code.node();
        const std::string style =
            node->HasValue(prop_style) ? node->as_string(prop_style) : "wxFNTP_DEFAULT_STYLE";
        const std::string stem = FfiLocalName(node, code.get_language());

        // The initial font: the model's font property when set, otherwise the language's default
        // font. wx_font_create/_new and the other positional factories all take
        // (pointSize, family, style, weight, underlined, face, encoding) -- the same order
        // FontProperty exposes.
        auto emit_font_value = [&](Code& out)
        {
            if (!node->HasValue(prop_initial_font))
            {
                out.Str(code.is_go()      ? "wx.NewFontDefault()" :
                        code.is_fortran() ? "wx_font_create_default()" :
                        code.is_julia()   ? "wxFont()" :
                        code.is_luajit()  ? "wx_classes.wxFont.CreateDefault()" :
                        code.is_rust()    ? "Font::create_default()" :
                                            "createWxFontDefault()!");
                return;
            }

            const FontProperty fontprop = node->as_font_prop(prop_initial_font);
            const wxFont font = fontprop.GetFont();
            const int point_size = fontprop.GetPointSize() <= 0 ? 10 : fontprop.GetPointSize();
            const std::string family = std::string(ConvertFontFamilyToString(fontprop.GetFamily()));
            const std::string style_name = font.GetStyleString().ToStdString();
            const std::string weight = font.GetWeightString().ToStdString();
            const std::string face = fontprop.GetFaceName().ToStdString();

            auto emit_const = [&](const std::string& wx_name)
            {
                if (wx_name.size() > 2 && wx_name.starts_with("wx"))
                {
                    out.Str(code.FfiConstant(wx_name.substr(2)));
                }
                else
                {
                    out.Str("0");
                }
            };

            if (code.is_go())
            {
                out.Str("wx.NewFont(");
            }
            else if (code.is_fortran())
            {
                out.Str("wx_font_create(");
            }
            else if (code.is_julia())
            {
                out.Str("wxFont(");
            }
            else if (code.is_luajit())
            {
                out.Str("wx_classes.wxFont.Create(");
            }
            else if (code.is_rust())
            {
                out.Str("Font::new_full(");
            }
            else
            {
                out.Str("createWxFont(");
            }
            out.Str(std::to_string(point_size)).Comma();
            emit_const(family);
            out.Comma();
            emit_const(style_name);
            out.Comma();
            emit_const(weight);
            out.Comma();
            if (fontprop.IsUnderlined())
            {
                out.True();
            }
            else
            {
                out.False();
            }
            out.Comma();
            if (!face.empty())
            {
                out.QuotedString(face);
            }
            else
            {
                out.Str("\"\"");
            }
            out.Comma();
            emit_const("wxFONTENCODING_DEFAULT");
            out.Str(")");
            if (code.is_typescript())
            {
                // createWxFont() returns `wxFont | null`, so the initial font is asserted.
                out.Str("!");
            }
        };

        const std::string font_var =
            stem + (code.is_go() || code.is_typescript() ? "Font" : "_font");

        if (code.is_go())
        {
            // fontPickerFont := wx.NewFontDefault()
            // defer fontPickerFont.Delete()
            // fontPicker := wx.NewFontPickerCtrl(page.Ptr(), wx.ID_ANY, fontPickerFont.Ptr(), ...)
            code.Str(font_var).Str(" := ");
            emit_font_value(code);
            code.Str(code.get_traits().stmt_end).Eol();
            code.Str("defer ").Str(font_var).Str(".Delete()").Str(code.get_traits().stmt_end).Eol();
        }
        else if (code.is_fortran())
        {
            // fontPickerFont = wx_font_create_default()
            code.Str(font_var).Str(" = ");
            emit_font_value(code);
            code.Eol();
        }
        else if (code.is_julia())
        {
            // fontPickerFont = wxFont() -- the wrapper attaches a finalizer, so no delete is
            // needed.
            code.Str(font_var).Str(" = ");
            emit_font_value(code);
            code.Eol();
        }
        else if (code.is_luajit())
        {
            // local fontPickerFont = wx_classes.wxFont.CreateDefault()
            code.Str("local ").Str(font_var).Str(" = ");
            emit_font_value(code);
            code.Eol();
        }
        else if (code.is_rust())
        {
            // let font_picker_font = Font::create_default();
            code.Str("let ").Str(font_var).Str(" = ");
            emit_font_value(code);
            code.Str(code.get_traits().stmt_end).Eol();
        }
        else
        {
            // const fontPickerFont = createWxFontDefault()!;
            code.Str("const ").Str(font_var).Str(" = ");
            emit_font_value(code);
            code.Str(code.get_traits().stmt_end).Eol();
        }

        auto emit_initial = [&](Code& emit)
        {
            emit.Comma();
            if (code.is_go())
            {
                emit.Str(font_var).Str(".Ptr()");
            }
            else if (code.is_typescript())
            {
                // TypeScript wrappers expose the raw handle as `.ptr`, not `.Ptr()`.
                emit.Str(font_var).Str(".ptr");
            }
            else if (code.is_rust())
            {
                // The constructor takes `initial: &impl WxFont`, i.e. a reference to the object.
                emit.Str("&").Str(font_var);
            }
            else
            {
                // Julia and Fortran pass the wrapper object; LuaJIT's Create unwraps it with
                // _H.ptr().
                emit.Str(font_var);
            }
        };

        GenFfiPickerCtor(code, "wxFontPickerCtrl", FfiPickerArgs::before_size, emit_initial, style);

        // The picker copies the font during construction, so the local can be freed right after.
        if (code.is_fortran())
        {
            code.Eol().Str("call wx_font_delete(").Str(font_var).Str(")");
        }
        else if (code.is_luajit())
        {
            code.Eol().Str(font_var).Str(":Delete()");
        }
        else if (code.is_typescript())
        {
            code.Eol().Str(font_var).Str(".Delete()").Str(code.get_traits().stmt_end);
        }

        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma();
    if (code.HasValue(prop_initial_font))
    {
        const FontProperty fontprop = code.node()->as_font_prop(prop_initial_font);
        const wxFont font = fontprop.GetFont();

        // Only C++/Python/Ruby reach this point; the kwxFFI lanes build their own initial font
        // above and return before the generic constructor expression.
        code.Object("wxFont");

        if (fontprop.GetPointSize() <= 0)
        {
            code.Add("wxNORMAL_FONT").Function("GetPointSize()");
        }
        else
        {
            code.itoa(fontprop.GetPointSize());
        }

        code.Comma()
            .Add(ConvertFontFamilyToString(fontprop.GetFamily()))
            .Comma()
            .Add(font.GetStyleString().ToStdString());
        code.Comma().Add(font.GetWeightString().ToStdString()).Comma();

        if (fontprop.IsUnderlined())
        {
            code.True();
        }
        else
        {
            code.False();
        }
        code.Comma();
        if (!fontprop.GetFaceName().empty())
        {
            code.QuotedString(fontprop.GetFaceName().ToStdString());
        }
        else
        {
            code.Add("wxEmptyString");
        }

        code += ")";
    }
    else
    {
        if (code.is_ruby())
        {
            code.Str("Wx::NULL_FONT");
        }
        else
        {
            code.Add("wxNullFont");
        }
    }

    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool FontPickerGenerator::SettingsCode(Code& code)
{
    const Node* node = code.node();
    if (node->as_string(prop_min_point_size) != "0")
    {
        if (code.is_fortran())
        {
            // call wx_font_picker_ctrl_set_min_point_size(obj, n) -- receiver first, a subroutine
            // (wx_font_picker_ctrl.f90:47).
            code.Str("call wx_font_picker_ctrl_set_min_point_size(")
                .NodeName()
                .Comma()
                .as_string(prop_min_point_size)
                .EndFunction();
        }
        else if (code.is_julia())
        {
            // set_min_point_size!(obj, n) -- the void call carries `!`
            // (wxfontpickerctrl_gen.jl:29).
            code.Str("set_min_point_size!(")
                .NodeName()
                .Comma()
                .as_string(prop_min_point_size)
                .EndFunction();
        }
        else
        {
            code.NodeName()
                .Function("SetMinPointSize(")
                .as_string(prop_min_point_size)
                .EndFunction();
        }
    }

    if (node->as_string(prop_max_point_size) != "100")
    {
        code.Eol(eol_if_empty);
        if (code.is_fortran())
        {
            // call wx_font_picker_ctrl_set_max_point_size(obj, n) (wx_font_picker_ctrl.f90:95).
            code.Str("call wx_font_picker_ctrl_set_max_point_size(")
                .NodeName()
                .Comma()
                .as_string(prop_max_point_size)
                .EndFunction();
        }
        else if (code.is_julia())
        {
            // set_max_point_size!(obj, n) (wxfontpickerctrl_gen.jl:63).
            code.Str("set_max_point_size!(")
                .NodeName()
                .Comma()
                .as_string(prop_max_point_size)
                .EndFunction();
        }
        else
        {
            code.NodeName()
                .Function("SetMaxPointSize(")
                .as_string(prop_max_point_size)
                .EndFunction();
        }
    }

    return true;
}

bool FontPickerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/fontpicker.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/font.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_fontpicker.cpp
// ../../../wxWidgets/src/xrc/xh_fontpicker.cpp

int FontPickerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxFontPickerCtrl");

    GenXrcFont(item, "value", node, prop_initial_font);

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->as_int(prop_min_point_size) != 0)
        {
            ADD_ITEM_COMMENT("XRC does not support calling SetMinPointSize().")
        }
        if (node->as_int(prop_max_point_size) != 100)
        {
            ADD_ITEM_COMMENT("XRC does not support calling SetMaxPointSize().")
        }

        GenXrcComments(node, item);
    }

    return result;
}

void FontPickerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxFontPickerCtrlXmlHandler");
}
