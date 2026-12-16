//////////////////////////////////////////////////////////////////////////
// Purpose:   wxBannerWindow generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/bannerwindow.h>  // wxBannerWindow class declaration
#include <wx/stattext.h>      // wxStaticText base header

#include "code.h"             // Code -- Helper class for generating code
#include "ffi_names.h"        // GetFortranParentRef / GetTypeScriptParentRef
#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "node.h"             // Node class
#include "node_creator.h"     // Class used to create nodes
#include "project_handler.h"  // ProjectHandler class
#include "pugixml.hpp"        // xml read/write/create/process
#include "utils.h"            // Utility functions that work with properties
#include "write_code.h"       // WriteCode -- Write code to Scintilla or file

#include "gen_banner_window.h"

wxObject* BannerWindowGenerator::CreateMockup(Node* node, wxObject* parent)
{
    if (Project.get_CodePreference() == GenLang::ruby)
    {
        auto* widget = new wxStaticText(
            wxStaticCast(parent, wxWindow), wxID_ANY, "wxBannerWindow not available in wxRuby3",
            wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER_HORIZONTAL | wxBORDER_RAISED);
        widget->Wrap(DlgPoint(150));
        return widget;
    }
    auto* widget = new wxBannerWindow(
        wxStaticCast(parent, wxWindow),
        (wxDirection) NodeCreation.get_ConstantAsInt(node->as_string(prop_direction)));

    if (node->HasValue(prop_bitmap))
    {
        widget->SetBitmap(node->as_wxBitmapBundle(prop_bitmap));
    }

    else if (node->HasValue(prop_start_colour) && node->HasValue(prop_end_colour))
    {
        widget->SetGradient(node->as_wxColour(prop_start_colour),
                            node->as_wxColour(prop_end_colour));
    }

    if (node->HasValue(prop_title) || node->HasValue(prop_message))
    {
        widget->SetText(node->as_wxString(prop_title), node->as_wxString(prop_message));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool BannerWindowGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI factories declare (parent, id, dir, x, y, w, h, style) -- the direction sits
    // directly after the id, not in the C++ position after the parent:
    //   - Fortran: wx_banner_window_create(parent, id, dir, x, y, w, h, style)
    //     (wx_banner_window.f90:21)
    //   - Julia: wxBannerWindow(parent, id, dir, x, y, w, h, style) (wxbannerwindow_gen.jl:3)
    //   - LuaJIT: wx_classes.wxBannerWindow.Create(...) (wxbannerwindow_gen.lua:22)
    //   - Go: wx.NewBannerWindow(...) (bannerwindow_gen.go:21)
    //   - Rust: BannerWindow::new_full(&parent, id, dir, rect, style) (banner_window.rs:59)
    //   - TypeScript: createWxBannerWindow(...) (wxBannerWindow_gen.ts:38)
    //
    // prop_direction is one of wxTOP/wxBOTTOM/wxLEFT/wxRIGHT, and every lane binds those as its own
    // constant spelling (`wxTOP()` Fortran, `KwxFFI.TOP()` Julia, `wx.TOP` LuaJIT/Go, `TOP`
    // TypeScript, `constants::TOP()` Rust). The C++ form casts the numeric value, which no binding
    // accepts, so the constant is emitted instead.
    if (code.is_ffi())
    {
        const Node* node = code.node();
        const wxue::string direction_name = node->HasValue(prop_direction) ?
                                                node->as_string(prop_direction) :
                                                wxue::string("wxTOP");
        const std::string direction = GetFfiWxConstant(code, direction_name);

        if (code.is_fortran())
        {
            code.NodeName()
                .Str(" = wx_banner_window_create(")
                .Str(GetFortranParentRef(code.node()));
            code.Comma().Str(GetFortranIdExpression(code.node())).Comma().Str(direction);
            GenFortranWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxBannerWindow(")
                .Str(GetJuliaParentRef(code.node()))
                .Comma();
            code.Str(GetJuliaIdExpression(code.node())).Comma().Str(direction);
            GenJuliaWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxBannerWindow.Create(")
                .Str(GetLuaJITParentRef(code.node()))
                .Comma();
            code.Str(GetLuaJITIdExpression(code.node())).Comma().Str(direction);
            GenLuaJITWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxBannerWindow"))
                .Str("(")
                .Str(GetGoParentRef(code.node()));
            GenGoWindowIdArg(code);
            code.Comma().Str(direction);
            GenGoWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            code.Str("let ").NodeName().Str(" = BannerWindow::new_full(");
            code.Str(GetRustParentRef(code.node())).Comma().Str(GetRustIdExpression(code.node()));
            code.Comma().Str(direction).Comma().Str(GetRustRectFromNode(code.node()));
            code.Comma()
                .Str(GetFfiFactoryStyle(code, "0"))
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxBannerWindow"))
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
        code.Str(", ").Str(direction);
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    if (code.is_cpp())
    {
        code.ValidParentName().Comma().as_string(prop_direction);
    }
    else if (code.is_python() || code.is_ruby())
    {
        code.ValidParentName().Comma().Add(prop_id).Comma().Add(prop_direction);
    }
    else
    {
        code.Str("# unknown language") << "wxBannerWindow";
    }

    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool BannerWindowGenerator::SettingsCode(Code& code)
{
    if (code.HasValue(prop_bitmap))
    {
        // The kwxFFI SetBitmap takes a wrapper bitmap handle. Only C++ and wxPython have an emitter
        // that materializes one from the property; the FFI lanes would otherwise fall through to
        // PythonBtnBitmapCode and emit Python source.
        if (code.is_cpp())
        {
            wxue::string tmp;
            GenBtnBitmapCode(code.node(), tmp, true);
            code += tmp;
        }
        else if (code.is_python() || code.is_ruby())
        {
            PythonBtnBitmapCode(code, true);
        }
    }
    else if (code.HasValue(prop_start_colour) && code.HasValue(prop_end_colour))
    {
        // The kwxFFI SetGradient takes two wrapper colour handles, which no lane can build from a
        // string colour literal -- only the C++ emitter has that shape. The gradient is therefore
        // skipped for the FFI lanes; the banner still renders with its default background.
        if (!code.is_ffi())
        {
            code.NodeName().Function("SetGradient(");

            wxColour colour = code.node()->as_wxColour(prop_start_colour);
            code.Object("wxColour").QuotedString(colour) += ')';
            code.Comma().CheckLineLength();
            colour = code.node()->as_wxColour(prop_end_colour);
            code.Object("wxColour").QuotedString(colour) += ')';

            code.EndFunction();
        }
    }

    if (code.HasValue(prop_title) || code.HasValue(prop_message))
    {
        if (code.is_ffi())
        {
            // wx_banner_window_set_text(obj, title, message) -- receiver first, both dummies are
            // character(len=*) (wx_banner_window.f90:41); Julia's set_text! takes the two strings
            // (wxbannerwindow_gen.jl:19).
            GenFfiCall(code, { "wxBannerWindow", "SetText", "set_text!", {} },
                       [&](Code& call)
                       {
                           if (code.HasValue(prop_title))
                           {
                               call.QuotedString(prop_title);
                           }
                           else
                           {
                               call.Str("\"\"");
                           }
                           call.Comma();
                           if (code.HasValue(prop_message))
                           {
                               call.QuotedString(prop_message);
                           }
                           else
                           {
                               call.Str("\"\"");
                           }
                       });
        }
        else
        {
            code.Eol(eol_if_empty);
            code.NodeName().Function("SetText(").QuotedString(prop_title);
            code.Comma().QuotedString(prop_message).EndFunction();
        }
    }

    return true;
}

bool BannerWindowGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                        std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/bannerwindow.h>", set_src, set_hdr);
    return true;
}

bool BannerWindowGenerator::GetPythonImports(Node* /* node */, std::set<std::string>& set_imports)
{
    set_imports.insert("import wx.adv");
    return true;
}

int BannerWindowGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxBannerWindow");

    ADD_ITEM_PROP(prop_message, "message")
    ADD_ITEM_PROP(prop_title, "title")
    ADD_ITEM_PROP(prop_direction, "direction")

    if (node->HasValue(prop_start_colour) && !node->HasValue(prop_bitmap))
    {
        item.append_child("gradient-start")
            .text()
            .set(node->as_wxColour(prop_start_colour)
                     .GetAsString(wxC2S_HTML_SYNTAX)
                     .ToUTF8()
                     .data());
    }
    if (node->HasValue(prop_end_colour) && !node->HasValue(prop_bitmap))
    {
        item.append_child("gradient-end")
            .text()
            .set(node->as_wxColour(prop_end_colour).GetAsString(wxC2S_HTML_SYNTAX).ToUTF8().data());
    }

    GenXrcStylePosSize(node, item);

    GenXrcBitmap(node, item, xrc_flags);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void BannerWindowGenerator::RequiredHandlers(Node* node, std::set<std::string>& handlers)
{
    handlers.emplace("wxBannerWindowXmlHandler");
    if (node->HasValue(prop_bitmap))
    {
        handlers.emplace("wxBitmapXmlHandler");
    }
}
