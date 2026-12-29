/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRibbonBar -- form and regular
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/ribbon/buttonbar.h>  // Ribbon control similar to a tool bar

#include "assertion_dlg.h"
#include "code.h"                        // Code -- Helper class for generating code
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "mockup_parent.h"               // Top-level MockUp Parent window
#include "node.h"                        // Node class
#include "utils.h"                       // Utility functions that work with properties
#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "gen_ribbon_bar.h"

// Ribbon theme property values (match prop_theme strings from .wxui project files)
static constexpr std::string_view THEME_RIBBON_DEFAULT { "Default" };
static constexpr std::string_view THEME_RIBBON_GENERIC { "Generic" };  // AUI art provider
static constexpr std::string_view THEME_RIBBON_MSW { "MSW" };          // MSW art provider

// Emits an art-provider class name inside SetArtProvider(...). The class name goes through the
// same language mapping the construction lines use (Code::AddClassNameForLanguage): wxPython
// exposes the ribbon classes only in wx.ribbon, so `wx.RibbonDefaultArtProvider` raises
// AttributeError, while C++ keeps `new wxRibbonDefaultArtProvider` and wxRuby3 gets
// `Wx::RibbonDefaultArtProvider.new` from the Ruby construction suffix.
static void AddArtProviderClass(Code& code, const std::string& class_name)
{
    if (code.is_cpp())
    {
        code.Str("new ");
    }
    code.AddClassNameForLanguage(class_name);
    code.AddIfPython("()");
}

wxObject* RibbonBarFormGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxRibbonBar(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                        DlgSize(node, prop_size), GetStyleInt(node));

    const wxue::string& theme = node->as_string(prop_theme);
    if (theme.is_sameas(THEME_RIBBON_DEFAULT))
    {
        widget->SetArtProvider(new wxRibbonDefaultArtProvider);
    }
    else if (theme.is_sameas(THEME_RIBBON_GENERIC))
    {
        widget->SetArtProvider(new wxRibbonAUIArtProvider);
    }
    else if (theme.is_sameas(THEME_RIBBON_MSW))
    {
        widget->SetArtProvider(new wxRibbonMSWArtProvider);
    }
    else
    {
        FAIL_MSG("Unknown ribbon theme: " + theme);
        widget->SetArtProvider(new wxRibbonDefaultArtProvider);
    }
    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

void RibbonBarFormGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/,
                                           Node* /* node */, bool /* is_preview */)
{
    wxRibbonBar* btn_bar = wxStaticCast(wxobject, wxRibbonBar);
    btn_bar->Realize();
}

void RibbonBarFormGenerator::OnPageChanged(wxRibbonBarEvent& event)
{
    const wxRibbonBar* ribbon_bar = wxDynamicCast(event.GetEventObject(), wxRibbonBar);
    if (ribbon_bar)
    {
        MockupParent* mockup_parent = getMockup();
        ASSERT_MSG(mockup_parent,
                   "RibbonBarGenerator::OnPageChanged() -- getMockup() returned nullptr");
        if (mockup_parent)
        {
            mockup_parent->SelectNode(event.GetPage());
        }
    }
    event.Skip();
}

bool RibbonBarFormGenerator::ConstructionCode(Code& code)
{
    // Note: Form construction is called before any indentation is set
    if (code.is_cpp())
    {
        code.as_string(prop_class_name).Str("::").as_string(prop_class_name);
        code += "(wxWindow* parent, wxWindowID id";
        code.Comma().Str("const wxPoint& pos").Comma().Str("const wxSize& size");
        code.Comma().Str("long style)");
        code.Str(" : wxRibbonBar(parent, id, pos, size, style)").Eol() += "{";
    }
    else if (code.is_ruby())
    {
        // Mirror FrameCommon's Ruby form shape: the class derives from Wx::RibbonBar
        // (wx/rbn) and forwards its constructor arguments through super().
        code.Add("class ").NodeName().Add(" < ");
        code.Class("wxRibbonBar");
        code.Eol().Tab().Str("def initialize(parent, id = ").as_string(prop_id);
        code.Indent(3);
        code.Comma().Str("pos = ").Pos(prop_pos);
        code.Comma().Str("size = ").WxSize(prop_size);
        code.Comma().Str("style = ").Style();
        code.EndFunction();
        code.Unindent();
    }
    else
    {
        // wxPython exposes wxRibbonBar only in wx.ribbon, so mapping the class name through
        // AddClassNameForLanguage() is required here as well as in the construction lines.
        code.Add("class ").NodeName().Add("(");
        code.AddClassNameForLanguage("wxRibbonBar");
        code.Add("):\n");
        code.Eol().Tab().Add("def __init__(self, parent, id=").as_string(prop_id);
        // TODO: [Randalphwa - 04-04-2026] Figure out why we are indenting 3 in all languages except
        // C++. If this is valid, change 3 to a named constant so anyone reading the code will
        // understand why we are indenting 3.
        code.Indent(3);
        code.Comma().Add("pos=").Pos(prop_pos);
        code.Comma().Add("size=").WxSize(prop_size);
        code.Comma().CheckLineLength(sizeof("style=") + code.node()->as_string(prop_style).size() +
                                     4);
        code.Add("style=").Style();
        code.Str("):");
        code.Unindent();
        code.Eol();
        code.AddClassNameForLanguage("wxRibbonBar");
        code += ".__init__(self, parent, id, pos, size, style)";
    }

    code.ResetIndent();

    return true;
}

bool RibbonBarFormGenerator::AfterChildrenCode(Code& code)
{
    code.FormFunction("Realize(").EndFunction();

    return true;
}

bool RibbonBarFormGenerator::HeaderCode(Code& code)
{
    const Node* node = code.node();

    code.NodeName().Str("(wxWindow* parent, wxWindowID id = ").as_string(prop_id);
    code.Comma().Str("const wxPoint& pos = ");

    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("wxDefaultPosition");
    }
    else
    {
        code.Pos(prop_pos, no_dpi_scaling);
    }

    code.Comma().Str("const wxSize& size = ");

    const wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize)
    {
        code.Str("wxDefaultSize");
    }
    else
    {
        code.WxSize(prop_size, no_dpi_scaling);
    }

    const wxue::string& style = node->as_string(prop_style);
    const wxue::string& win_style = node->as_string(prop_window_style);
    if (style.empty() && win_style.empty())
    {
        code.Comma().Str("long style = 0");
    }
    else
    {
        code.Comma();
        code.CheckLineLength(style.size() + win_style.size() + sizeof("long style = "));
        code.Str("long style = ");
        if (!style.empty())
        {
            code.CheckLineLength(style.size() + win_style.size());
            code += style;
            if (!win_style.empty())
            {
                code << '|' << win_style;
            }
        }
        else if (!win_style.empty())
        {
            code.Str(win_style);
        }
    }

    // Extra eols at end to force space before "Protected:" section
    code.EndFunction().Eol().Eol();

    return true;
}

bool RibbonBarFormGenerator::BaseClassNameCode(Code& code)
{
    if (code.HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += "wxRibbonBar";
    }

    return true;
}

bool RibbonBarFormGenerator::SettingsCode(Code& code)
{
    if (code.is_ruby())
    {
        // A Ruby subclass must forward its constructor arguments to the wx base class; for the
        // native lanes the base ctor call sits in the C++ initializer list / Python __init__.
        code.Eol(eol_if_needed).Str("super(parent, id, pos, size, style)\n");
    }

    const wxue::string& theme = code.node()->as_string(prop_theme);
    if (theme.is_sameas(THEME_RIBBON_DEFAULT))
    {
        code.FormFunction("SetArtProvider(");
        AddArtProviderClass(code, "wxRibbonDefaultArtProvider");
    }
    else if (theme.is_sameas(THEME_RIBBON_GENERIC))
    {
        code.FormFunction("SetArtProvider(");
        AddArtProviderClass(code, "wxRibbonAUIArtProvider");
    }
    else if (theme.is_sameas(THEME_RIBBON_MSW))
    {
        code.FormFunction("SetArtProvider(");
        AddArtProviderClass(code, "wxRibbonMSWArtProvider");
    }
    else
    {
        FAIL_MSG("Unknown ribbon theme: " + theme);
        return false;
    }
    code.EndFunction();

    return true;
}

void RibbonBarFormGenerator::GenEvent(Code& code, NodeEvent* event, const std::string& class_name)
{
    BaseGenerator::GenEvent(code, event, class_name);

    // Since this is the base class, we don't want to use the pointer that GenEventCode() would
    // normally create
    code.Replace(wxue::string() << event->getNode()->as_string(prop_var_name) << "->", "");
}

bool RibbonBarFormGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                         std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/ribbon/art.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/ribbon/bar.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/ribbon/control.h>", set_src, set_hdr);

    return true;
}

bool RibbonBarFormGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                        GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/rbn'");
        return true;
    }
    return false;
}

bool RibbonBarFormGenerator::GetPythonImports(Node* /* node */,
                                              std::set<std::string>& set_imports)
{
    // The form node's decl name is "RibbonBar" (no wx prefix), so the base implementation's
    // g_map_python_prefix lookup skips it -- but the Python class derives from
    // wx.ribbon.RibbonBar and constructs wx.ribbon art providers, so the submodule import is
    // required.
    set_imports.insert("import wx.ribbon");
    return true;
}

//////////////////////////////////////////  RibbonBarGenerator
/////////////////////////////////////////////

wxObject* RibbonBarGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxRibbonBar(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                        DlgSize(node, prop_size), GetStyleInt(node));

    const wxue::string& theme = node->as_string(prop_theme);
    if (theme.is_sameas(THEME_RIBBON_DEFAULT))
    {
        widget->SetArtProvider(new wxRibbonDefaultArtProvider);
    }
    else if (theme.is_sameas(THEME_RIBBON_GENERIC))
    {
        widget->SetArtProvider(new wxRibbonAUIArtProvider);
    }
    else if (theme.is_sameas(THEME_RIBBON_MSW))
    {
        widget->SetArtProvider(new wxRibbonMSWArtProvider);
    }
    else
    {
        FAIL_MSG(wxue::string("Unknown ribbon theme: ") << theme);
        widget->SetArtProvider(new wxRibbonDefaultArtProvider);
    }

    widget->Bind(wxEVT_RIBBONBAR_PAGE_CHANGED, &RibbonBarGenerator::OnPageChanged, this);

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

void RibbonBarGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* /* node */,
                                       bool /* is_preview */)
{
    wxRibbonBar* btn_bar = wxStaticCast(wxobject, wxRibbonBar);
    btn_bar->Realize();
}

void RibbonBarGenerator::OnPageChanged(wxRibbonBarEvent& event)
{
    const wxRibbonBar* ribbon_bar = wxDynamicCast(event.GetEventObject(), wxRibbonBar);
    if (ribbon_bar)
    {
        MockupParent* mockup_parent = getMockup();
        ASSERT_MSG(mockup_parent,
                   "RibbonBarGenerator::OnPageChanged() -- getMockup() returned nullptr");
        if (mockup_parent)
        {
            mockup_parent->SelectNode(event.GetPage());
        }
    }

    event.Skip();
}

bool RibbonBarGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the wrapper factory. The generic path below emitted
    // `wxRibbonBar(...)` / `wx.RibbonBar(...)` / `wx_RibbonBar(...)`, with an empty parent in
    // Julia/Fortran and `this` where the parent must be the enclosing form local, and the style
    // dummy is i32/integer(c_int)/number in every binding -- not the wider c_long/bigint form
    // GenFfiWindowCtorLongStyle() casts for. Sources: ribbonbar_gen.go:143, wx_ribbon_bar.f90:259,
    // src/ribbon_bar.rs:190, wxRibbonBar_gen.ts:242:
    //   Go         rbnBar := wx.NewRibbonBar(state.frame.Ptr(), wx.ID_ANY, -1, -1, -1, -1,
    //                  wx.RIBBON_BAR_DEFAULT_STYLE)
    //   TypeScript const rbnBar = createWxRibbonBar(frame.ptr, ID_ANY, -1, -1, -1, -1,
    //                  RIBBON_BAR_DEFAULT_STYLE)!;
    //   Julia      rbnBar = wxRibbonBar(frame, KwxFFI.ID_ANY(), -1, -1, -1, -1,
    //                  KwxFFI.RIBBON_BAR_DEFAULT_STYLE())
    //   LuaJIT     local rbnBar = wx_classes.wxRibbonBar.Create(frame, wx.ID_ANY, -1, -1, -1, -1,
    //                  wx.RIBBON_BAR_DEFAULT_STYLE)
    //   Rust       let rbn_bar = RibbonBar::new_full(&frame, constants::ID_ANY(),
    //                  wx::support::Rect::default(), constants::RIBBON_BAR_DEFAULT_STYLE());
    //   Fortran    rbnBar = wx_ribbon_bar_create(form_window, wxID_ANY(), -1, -1, -1, -1,
    //                  wxRIBBON_BAR_DEFAULT_STYLE())
    // The node's own wxRIBBON_BAR_DEFAULT_STYLE default is carried by prop_style, so the helper's
    // own default stays "0" (GetFfiFactoryStyle does not de-duplicate).
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxRibbonBar", FfiCtorKind::plain_window, "0");
        return true;
    }

    code.AddAuto().NodeName();
    code.CreateClass().ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags(code::allow_scaling, false, "wxRIBBON_BAR_DEFAULT_STYLE");

    return true;
}

bool RibbonBarGenerator::SettingsCode(Code& code)
{
    const wxue::string& theme = code.node()->as_string(prop_theme);

    if (code.is_ffi())
    {
        const std::string provider_class(GetFfiRibbonArtProviderClass(theme));
        if (provider_class.empty())
        {
            FAIL_MSG(wxue::string("Unknown ribbon theme: ") << theme);
            return false;
        }
        GenFfiRibbonArtProvider(code, provider_class);
        return true;
    }
    if (theme.is_sameas(THEME_RIBBON_DEFAULT))
    {
        code.Eol().NodeName().Function("SetArtProvider(");
        AddArtProviderClass(code, "wxRibbonDefaultArtProvider");
    }
    else if (theme.is_sameas(THEME_RIBBON_GENERIC))
    {
        code.Eol().NodeName().Function("SetArtProvider(");
        AddArtProviderClass(code, "wxRibbonAUIArtProvider");
    }
    else if (theme.is_sameas(THEME_RIBBON_MSW))
    {
        code.Eol().NodeName().Function("SetArtProvider(");
        AddArtProviderClass(code, "wxRibbonMSWArtProvider");
    }
    else
    {
        FAIL_MSG(wxue::string("Unknown ribbon theme: ") << theme);
        return false;
    }
    code.EndFunction();

    return true;
}

bool RibbonBarGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/ribbon/art.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/ribbon/bar.h>", set_src, set_hdr);
    InsertGeneratorInclude(node, "#include <wx/ribbon/control.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_ribbon.cpp
// ../../../wxWidgets/src/xrc/xh_ribbon.cpp
// See Handle_bar()

int RibbonBarGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxRibbonBar");

    wxue::string art_provider(node->as_string(prop_theme));
    if (art_provider == THEME_RIBBON_GENERIC)
    {
        art_provider = "aui";
    }
    else if (art_provider == THEME_RIBBON_MSW)
    {
        art_provider = "msw";
    }
    else
    {
        art_provider = "default";
    }

    item.append_child("art-provider").text().set(art_provider);

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void RibbonBarGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxRibbonXmlHandler");
}

bool RibbonBarGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                    GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/rbn'");
        return true;
    }
    return false;
}
