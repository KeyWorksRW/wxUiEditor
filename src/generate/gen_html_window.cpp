/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxHtmlWindow generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [12-11-2026]

#include <wx/html/htmlwin.h>  // wxHtmlWindow class for parsing & displaying HTML

#include "ffi_names.h"      // GetFortranParentRef / GetTypeScriptParentRef and friends
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_html_window.h"

auto HtmlWindowGenerator::CreateMockup(Node* node, wxObject* parent) -> wxObject*
{
    auto* widget =
        new wxHtmlWindow(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                         DlgSize(node, prop_size), GetStyleInt(node));

    if (node->as_int(prop_html_borders) >= 0)
    {
        widget->SetBorders(
            wxStaticCast(parent, wxWindow)->FromDIP(node->as_int(prop_html_borders)));
    }

    if (node->HasValue(prop_html_content))
    {
        widget->SetPage(node->as_wxString(prop_html_content));
    }
    else if (node->HasValue(prop_html_url))
    {
        // Just display a placeholder message instead of loading the actual page since we don't want
        // to spend a long time downloading the URL.
        wxString page_content;
        page_content << "Contents of<br>    " << node->as_string(prop_html_url)
                     << "<br>will be displayed here.";
        widget->SetPage(page_content);
    }
    else
    {
        widget->SetPage("<b>wxHtmlWindow</b><br/><br/>This is a dummy page.</body></html>");
    }

#if defined(_DEBUG)
    auto size = node->as_wxSize(prop_size);
    (void) size;
    auto* node_decl = node->get_NodeDeclaration();
    (void) node_decl;
    auto name = node_decl->get_DeclName();
    (void) name;
#endif  // _DEBUG

    if (node->as_wxSize(prop_size) == wxDefaultSize &&
        node->as_wxSize(GenEnum::prop_minimum_size) == wxDefaultSize)
    {
        widget->SetMinSize(wxSize(160, 60));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

auto HtmlWindowGenerator::ConstructionCode(Code& code) -> bool
{
    // The kwxFFI factories declare (parent, id, x, y, w, h, style, name). The name dummy is a real
    // wxString, so it is emitted as an empty literal:
    //   Fortran  wx_html_window_create(..., style c_long, name)   (wx_html_window.f90:77)
    //   Julia    wxHtmlWindow(parent, id, x, y, w, h, style, name) (wxhtmlwindow_gen.jl:3)
    //   LuaJIT   wx_classes.wxHtmlWindow.Create(...)              (wxhtmlwindow_gen.lua:22)
    //   Go       wx.NewHtmlWindow(...)                            (htmlwindow_gen.go:27)
    //   Rust     HtmlWindow::new_full(&parent, id, x, y, w, h, style: c_long, name)
    //            (html_window.rs:72)
    //   TS       createWxHtmlWindow(...)                          (wxHtmlWindow_gen.ts:246)
    //
    // The C++ emitter drops a trailing `wxID_ANY`; the factories have no default arguments, so the
    // id and the style are always spelled. wxHW_SCROLLBAR_AUTO is the class's declared default
    // style (src/xml/widgets.xml:426) and equals wxHW_DEFAULT_STYLE. It is supplied only when the
    // node carries no style at all: GetFfiFactoryStyle() ANDs its default in unconditionally, so
    // passing it as the default would emit the same bit twice for a node that already has it.
    if (code.is_ffi())
    {
        std::string style = GetFfiFactoryStyle(code, "0");
        if (style == "0")
        {
            style = GetFfiWxConstant(code, "wxHW_SCROLLBAR_AUTO");
        }

        if (code.is_fortran())
        {
            code.NodeName().Str(" = wx_html_window_create(").Str(GetFortranParentRef(code.node()));
            code.Comma().Str(GetFortranIdExpression(code.node()));
            GenFfiWindowPosSize(code);
            code.Comma();
            // The style dummy is integer(c_long) (wx_html_window.f90:77).
            code.Str("int(" + style + ", kind=c_long)");
            code.Comma().Str("\"\"");
            code.Str(")");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxHtmlWindow(")
                .Str(GetJuliaParentRef(code.node()))
                .Comma();
            code.Str(GetJuliaIdExpression(code.node()));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).Comma().Str("\"\"");
            code.EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxHtmlWindow.Create(")
                .Str(GetLuaJITParentRef(code.node()))
                .Comma();
            code.Str(GetLuaJITIdExpression(code.node()));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).Comma().Str("\"\"");
            code.EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxHtmlWindow"))
                .Str("(")
                .Str(GetGoParentRef(code.node()));
            GenGoWindowIdArg(code);
            GenFfiWindowPosSize(code);
            code.Comma().Str(style).Comma().Str("\"\"");
            code.EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            // HtmlWindow::new_full's style is `c_long`; a multi-piece mask must be parenthesized
            // because `as` binds tighter than `|`.
            std::string style_expression = style;
            if (style_expression.find(" | ") != std::string::npos)
            {
                style_expression = "(" + style_expression + ")";
            }
            code.Str("let ").NodeName().Str(" = HtmlWindow::new_full(");
            code.Str(GetRustParentRef(code.node())).Comma().Str(GetRustIdExpression(code.node()));
            GenFfiWindowPosSize(code);
            code.Comma().Str(style_expression).Str(" as std::os::raw::c_long");
            code.Comma().Str("\"\"");
            code.EndFunction();
            return true;
        }

        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxHtmlWindow"))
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
        GenFfiWindowPosSize(code);
        code.Comma().Str("BigInt(" + style + ")");
        code.Str(", \"\"");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags(code::allow_scaling, false, "wxHW_SCROLLBAR_AUTO");

    // If the last parameter is wxID_ANY, then remove it. This is the default value, so it's
    // not needed.
    code.Replace(", wxID_ANY)", ")");

    return true;
}

auto HtmlWindowGenerator::SettingsCode(Code& code) -> bool
{
    if (code.IntValue(prop_html_borders) >= 0)
    {
        code.Eol(eol_if_needed);
        if (code.is_ffi())
        {
            // wx_html_window_set_borders(obj, borders) -- receiver first, a void subroutine
            // (wx_html_window.f90:182); kwxJulia's member is set_borders!
            // (wxhtmlwindow_gen.jl:102).
            GenFfiCall(code, { "wxHtmlWindow", "SetBorders", "set_borders!" },
                       [&](Code& call)
                       {
                           call.BorderSize(prop_html_borders);
                       });
        }
        else
        {
            code.NodeName().Function("SetBorders(").BorderSize(prop_html_borders);
            code.EndFunction();
        }
    }

    auto has_explicit_size = (code.node()->as_wxSize(prop_size) != wxDefaultSize ||
                              code.node()->as_wxSize(GenEnum::prop_minimum_size) != wxDefaultSize);

    if (code.HasValue(prop_html_content))
    {
        code.Eol(eol_if_needed);
        if (code.is_ffi())
        {
            // SetPage returns an int, so Fortran captures it (wx_html_window.f90:202); kwxJulia's
            // member is set_page and returns Int (wxhtmlwindow_gen.jl:121).
            GenFfiCall(code,
                       { "wxHtmlWindow", "SetPage", "set_page", {}, FfiFortranResult::integer },
                       [&](Code& call)
                       {
                           call.QuotedString(prop_html_content);
                       });
        }
        else
        {
            code.NodeName().Function("SetPage(").QuotedString(prop_html_content).EndFunction();
        }
        if (has_explicit_size)
        {
            return true;
        }
    }
    else if (code.HasValue(prop_html_url))
    {
        code.Eol(eol_if_needed);
        if (code.is_ffi())
        {
            // LoadPage returns a logical (wx_html_window.f90:162); kwxJulia's member is load_page
            // and returns Bool (wxhtmlwindow_gen.jl:79).
            GenFfiCall(code,
                       { "wxHtmlWindow", "LoadPage", "load_page", {}, FfiFortranResult::logical },
                       [&](Code& call)
                       {
                           call.QuotedString(prop_html_url);
                       });
        }
        else
        {
            code.NodeName().Function("LoadPage(").QuotedString(prop_html_url).EndFunction();
        }
        if (has_explicit_size)
        {
            return true;
        }
    }

    if (!has_explicit_size)
    {
        code.Eol(eol_if_needed)
            .AddComment(
                "Neither size nor minimum_size properties set; setting a temporary minimum size",
                true);
        code.Eol(eol_if_needed);
        if (code.is_ffi())
        {
            // The wrappers' SetMinSize takes two integers: wx_window_set_min_size(obj, w, h)
            // (wx_window.f90:2338), set_min_size!(obj, w, h) (wxwindow_gen.jl:1625),
            // obj.set_min_size(Size { .. }) (window.rs:1540), obj:SetMinSize(w, h) or
            // obj.SetMinSize(w, h) (gen_common.cpp Code::GenMinMaxSize spells the same members).
            if (code.is_fortran())
            {
                code.Str("call wx_window_set_min_size(").NodeName().Str(", 160, 60)");
            }
            else if (code.is_julia())
            {
                code.Str("set_min_size!(").NodeName().Str(", 160, 60)");
            }
            else if (code.is_rust())
            {
                code.NodeName()
                    .Str(".set_min_size(wx::support::Size { width: 160, height: 60 })")
                    .Str(code.get_traits().stmt_end);
            }
            else
            {
                code.NodeName().Function("SetMinSize(").Str("160, 60").EndFunction();
            }
        }
        else if (code.is_ruby())
        {
            // wxRuby3 has no Wx::Size() factory (only Wx::Size.new(w, h)), so the C++ spelling
            // wxSize(160, 60) -- which Add() would respell as the invalid Wx::Size(160, 60) --
            // cannot go through Add() for Ruby.
            code.NodeName().Function("SetMinSize(").Str("Wx::Size.new(160, 60)").EndFunction();
        }
        else
        {
            code.NodeName().Function("SetMinSize(").Add("wxSize(160, 60)").EndFunction();
        }
    }

    return true;
}

auto HtmlWindowGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags) -> int
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxHtmlWindow");

    if (node->as_int(prop_html_borders) >= 0)
    {
        ADD_ITEM_PROP(prop_html_borders, "borders");
    }
    ADD_ITEM_PROP(prop_html_url, "url");
    ADD_ITEM_PROP(prop_html_content, "htmlcode")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);
    if (node->as_wxSize(prop_size) == wxDefaultSize &&
        node->as_wxSize(GenEnum::prop_minimum_size) == wxDefaultSize)
    {
        item.append_child(pugi::node_comment)
            .set_value(
                " Neither size nor minimum_size properties set; setting a temporary minimum size ");
        item.append_child("minsize").text().set("160,60");
    }

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void HtmlWindowGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxHtmlWindowXmlHandler");
}

auto HtmlWindowGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
    -> bool
{
    InsertGeneratorInclude(node, "#include <wx/html/htmlwin.h>", set_src, set_hdr);
    if (node->HasValue(prop_html_url))
    {
        InsertGeneratorInclude(node, "#include <wx/filesys.h>", set_src, set_hdr);
    }
    return true;
}

auto HtmlWindowGenerator::GetImports(Node* /*unused*/, std::set<std::string>& set_imports,
                                     GenLang language) -> bool
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/html'");
        return true;
    }
    return false;
}
