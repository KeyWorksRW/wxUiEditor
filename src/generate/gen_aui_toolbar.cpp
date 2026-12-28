/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxAuiToolBar generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/aui/auibar.h>        // wxaui: wx advanced user interface - docking window manager
#include <wx/aui/framemanager.h>  // wxaui: wx advanced user interface - docking window manager
#include <wx/toolbar.h>           // wxToolBar interface declaration

#include "bitmaps.h"        // Map of bitmaps accessed by name
#include "ffi_names.h"      // FfiLocalName (the toolbar's own local)
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "mockup_parent.h"  // Top-level MockUp Parent window
#include "node.h"           // Node class
#include "utils.h"          // Utility functions that work with properties

#include "gen_aui_toolbar.h"

wxObject* AuiToolBarFormGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxAuiToolBar(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                         DlgSize(node, prop_size), GetStyleInt(node) | wxTB_NODIVIDER);

    if (node->HasValue(prop_margins))
    {
        wxSize margins(node->as_wxSize(prop_margins));
        widget->SetMargins(margins.GetWidth(), margins.GetHeight());
    }
    if (node->HasValue(prop_packing))
        widget->SetToolPacking(node->as_int(prop_packing));
    if (node->HasValue(prop_separation))
        widget->SetToolSeparation(node->as_int(prop_separation));

    widget->Bind(wxEVT_TOOL, &AuiToolBarFormGenerator::OnTool, this);
    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

void AuiToolBarFormGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                            bool is_preview)
{
    auto* toolbar = wxStaticCast(wxobject, wxAuiToolBar);
    ASSERT(toolbar);
    if (!toolbar)
    {
        return;
    }

    size_t idx_child = 0;
    for (auto& childObj: node->get_ChildNodePtrs())
    {
        wxAuiToolBarItem* added_tool = nullptr;
        if (childObj->is_Gen(gen_auitool))
        {
            auto bmp = childObj->as_wxBitmapBundle(prop_bitmap);
            if (!bmp.IsOk())
                bmp = GetInternalImage("default");

            added_tool = toolbar->AddTool(wxID_ANY, childObj->as_wxString(prop_label), bmp,
                                          wxNullBitmap, (wxItemKind) childObj->as_int(prop_kind),
                                          childObj->as_wxString(prop_help), wxEmptyString, nullptr);
            if (childObj->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL")
            {
                auto cur_state = GetBitlistInt(childObj.get(), prop_initial_state);
                added_tool->SetState(cur_state);
            }
        }
        else if (childObj->is_Gen(gen_auitool_label))
        {
            toolbar->AddLabel(wxID_ANY, childObj->as_wxString(prop_label),
                              childObj->as_int(prop_width));
        }
        else if (childObj->is_Gen(gen_toolSeparator))
        {
            toolbar->AddSeparator();
        }
        else if (childObj->is_Gen(gen_auitool_spacer))
        {
            toolbar->AddSpacer(childObj->as_int(prop_width));
        }
        else if (childObj->is_Gen(gen_auitool_stretchable))
        {
            toolbar->AddStretchSpacer(childObj->as_int(prop_proportion));
        }
        else
        {
            const wxObject* child = nullptr;
            if (!is_preview)
            {
                child = getMockup()->get_Child(wxobject, idx_child);
            }
            else
            {
                child = node->get_Child(idx_child)->get_MockupObject();
            }

            if (auto* control = wxDynamicCast(child, wxControl); control)
            {
                added_tool = toolbar->AddControl(control);
            }
        }

        if (added_tool && childObj->as_bool(prop_disabled))
        {
            toolbar->EnableTool(added_tool->GetId(), false);
        }

        ++idx_child;
    }
    toolbar->Realize();
}

bool AuiToolBarFormGenerator::ConstructionCode(Code& code)
{
    // Note: Form construction is called before any indentation is set
    if (code.is_cpp())
    {
        code.as_string(prop_class_name).Str("::").as_string(prop_class_name);
        code += "(wxWindow* parent, wxWindowID id";
        code.Comma().Str("const wxPoint& pos").Comma().Str("const wxSize& size");
        code.Comma().Str("long style)");
        code.Str(" : wxAuiToolBar(parent, id, pos, size, style)").Eol() += "{";
    }
    else if (code.is_python())
    {
        code.Add("class ").NodeName().Add("(wx.ToolBar):\n");
        code.Eol().Tab().Add("def __init__(self, parent, id=").as_string(prop_id);
        code.Indent(3);
        code.Comma().Add("pos=").Pos(prop_pos);
        code.Comma().Add("size=").WxSize(prop_size);
        code.Comma().CheckLineLength(sizeof("style=") + code.node()->as_string(prop_style).size() +
                                     4);
        code.Add("style=").Style();
        code.Str("):");
        code.Unindent();
        code.Eol() += "wx.AuiToolBar.__init__(self, parent, id, pos, size, style)";
    }
    else
    {
        return false;
    }

    code.ResetIndent();
    code.ResetBraces();  // In C++, caller must close the final brace after all construction

    return true;
}

bool AuiToolBarFormGenerator::AfterChildrenCode(Code& code)
{
    code.Add("Realize(").EndFunction();

    return true;
}

bool AuiToolBarFormGenerator::HeaderCode(Code& code)
{
    auto* node = code.node();

    code.NodeName().Str("(wxWindow* parent, wxWindowID id = ").as_string(prop_id);
    code.Comma().Str("const wxPoint& pos = ");

    auto position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("wxDefaultPosition");
    }
    else
    {
        code.Pos(prop_pos, no_dpi_scaling);
    }

    code.Comma().Str("const wxSize& size = ");

    auto size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize)
    {
        code.Str("wxDefaultSize");
    }
    else
    {
        code.WxSize(prop_size, no_dpi_scaling);
    }

    const auto& style = node->as_string(prop_style);
    const auto& win_style = node->as_string(prop_window_style);
    if (style.empty() && win_style.empty())
    {
        code.Comma().Str("long style = 0");
    }
    else
    {
        code.Comma();
        code.CheckLineLength(style.size() + win_style.size() + sizeof("long style = "));
        code.Str("long style = ");
        if (style.size())
        {
            code.CheckLineLength(style.size() + win_style.size());
            code += style;
            if (win_style.size())
            {
                code << '|' << win_style;
            }
        }
        else if (win_style.size())
        {
            code.Str(win_style);
        }
    }

    // Extra eols at end to force space before "Protected:" section
    code.EndFunction().Eol().Eol();

    return true;
}

bool AuiToolBarFormGenerator::BaseClassNameCode(Code& code)
{
    if (code.HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += "wxAuiToolBar";
    }

    return true;
}

void AuiToolBarFormGenerator::GenEvent(Code& code, NodeEvent* event, const std::string& class_name)
{
    BaseGenerator::GenEvent(code, event, class_name);

    // Since this is the base class, we don't want to use the pointer that GenEventCode() would
    // normally create
    wxString replace_str;
    replace_str << event->getNode()->as_string(prop_var_name) << "->";
    code.Replace(replace_str.ToStdString(), "");
}

bool AuiToolBarFormGenerator::SettingsCode(Code& code)
{
    GenFormSettings(code);

    if (!code.is_PropValue(prop_separation, 5))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetToolSeparation(")
            .as_string(prop_separation)
            .EndFunction();
    }

    if (code.HasValue(prop_margins))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetMargins(")
            .as_string(prop_margins)
            .EndFunction();
    }

    if (!code.is_PropValue(prop_packing, 1))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetToolPacking(")
            .as_string(prop_packing)
            .EndFunction();
    }

    return true;
}

bool AuiToolBarFormGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/aui/auibar.h>", set_src, set_hdr);

    return true;
}

// REVIEW: [KeyWorks - 05-13-2021] Unlike wxToolBar, you can't store a pointer in a wxAuiToolBar
// item -- the closest equivalent is m_userdata, but that's a long so it won't work for storing a
// pointer.
void AuiToolBarFormGenerator::OnTool(wxCommandEvent& /* event unused */)
{
#if 0
    auto toolbar = wxDynamicCast(event.GetEventObject(), wxAuiToolBar);

    auto wxobject = toolbar->GetToolClientData(event.GetToolId());
    if (wxobject)
    {
        wxGetFrame().getMockup()->SelectNode(wxobject);
    }
#endif
}

// ../../wxSnapShot/src/xrc/xh_auitoolb.cpp
// ../../../wxWidgets/src/xrc/xh_auitoolb.cpp

int AuiToolBarFormGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxAuiToolBar");

    if (node->as_int(prop_packing) >= 0)
        ADD_ITEM_PROP(prop_packing, "packing")
    if (node->as_int(prop_separation) >= 0)
        ADD_ITEM_PROP(prop_separation, "separation")
    ADD_ITEM_PROP(prop_margins, "margins")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void AuiToolBarFormGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxAuiToolBarXmlHandler");
}

bool AuiToolBarFormGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                         GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/aui'");
        return true;
    }
    return false;
}

//////////////////////////////////////////  AuiToolBarGenerator
/////////////////////////////////////////////

wxObject* AuiToolBarGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget =
        new wxAuiToolBar(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                         DlgSize(node, prop_size), GetStyleInt(node) | wxTB_NODIVIDER);

    if (node->HasValue(prop_margins))
    {
        wxSize margins(node->as_wxSize(prop_margins));
        widget->SetMargins(margins.GetWidth(), margins.GetHeight());
    }
    if (node->HasValue(prop_packing))
    {
        widget->SetToolPacking(node->as_int(prop_packing));
    }
    if (node->HasValue(prop_separation))
    {
        widget->SetToolSeparation(node->as_int(prop_separation));
    }

    widget->Bind(wxEVT_TOOL, &AuiToolBarGenerator::OnTool, this);
    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

void AuiToolBarGenerator::AfterCreation(wxObject* wxobject, wxWindow* /*wxparent*/, Node* node,
                                        bool is_preview)
{
    auto* toolbar = wxStaticCast(wxobject, wxAuiToolBar);
    ASSERT(toolbar);
    if (!toolbar)
    {
        return;
    }

    size_t idx_child = 0;
    for (auto& childObj: node->get_ChildNodePtrs())
    {
        wxAuiToolBarItem* added_tool = nullptr;
        if (childObj->is_Gen(gen_auitool))
        {
            auto bmp = childObj->as_wxBitmapBundle(prop_bitmap);
            if (!bmp.IsOk())
            {
                bmp = GetInternalImage("default");
            }

            added_tool = toolbar->AddTool(wxID_ANY, childObj->as_wxString(prop_label), bmp,
                                          wxNullBitmap, (wxItemKind) childObj->as_int(prop_kind),
                                          childObj->as_wxString(prop_help), wxEmptyString, nullptr);
            if (childObj->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL")
            {
                auto cur_state = GetBitlistInt(childObj.get(), prop_initial_state);
                added_tool->SetState(cur_state);
            }
        }
        else if (childObj->is_Gen(gen_auitool_label))
        {
            toolbar->AddLabel(wxID_ANY, childObj->as_wxString(prop_label),
                              childObj->as_int(prop_width));
        }
        else if (childObj->is_Gen(gen_toolSeparator))
        {
            toolbar->AddSeparator();
        }
        else if (childObj->is_Gen(gen_auitool_spacer))
        {
            toolbar->AddSpacer(childObj->as_int(prop_width));
        }
        else if (childObj->is_Gen(gen_auitool_stretchable))
        {
            toolbar->AddStretchSpacer(childObj->as_int(prop_proportion));
        }
        else
        {
            const wxObject* child = nullptr;
            if (!is_preview)
            {
                child = getMockup()->get_Child(wxobject, idx_child);
            }
            else
            {
                child = node->get_Child(idx_child)->get_MockupObject();
            }

            if (auto* control = wxDynamicCast(child, wxControl); control)
            {
                added_tool = toolbar->AddControl(control);
            }
        }

        if (added_tool && childObj->as_bool(prop_disabled))
        {
            toolbar->EnableTool(added_tool->GetId(), false);
        }

        ++idx_child;
    }
    toolbar->Realize();
}

bool AuiToolBarGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the wrapper factory. The C++ generic path below
    // emitted `wxAuiToolBar(parent, id, pos, size, style)` into every kwx file (TypeScript reported
    // `Cannot find name 'auiToolBar'`, Go `not enough arguments in call to auiToolBar...`), and the
    // factory's style dummy is wider than the control constants (integer(c_long) in Fortran, c_long
    // in Rust, bigint in TypeScript), so GenFfiWindowCtorLongStyle() spells it per lane:
    //   Go         auiToolBar := wx.NewAuiToolBar(state.frame.Ptr(), wx.ID_ANY, -1, -1, -1, -1,
    //                  wx.AUI_TB_DEFAULT_STYLE|wx.AUI_TB_PLAIN_BACKGROUND)
    //   Fortran    auiToolBar = wx_aui_tool_bar_create(form_window, wxID_ANY(), -1, -1, -1, -1,
    //                  int(ior(wxAUI_TB_DEFAULT_STYLE(), wxAUI_TB_PLAIN_BACKGROUND()),
    //                  kind=c_long))
    //   Julia      auiToolBar = wxAuiToolBar(frame, KwxFFI.ID_ANY(), -1, -1, -1, -1,
    //                  KwxFFI.AUI_TB_DEFAULT_STYLE() | KwxFFI.AUI_TB_PLAIN_BACKGROUND())
    //   LuaJIT     local auiToolBar = wx_classes.wxAuiToolBar.Create(frame, wx.ID_ANY, ...)
    //   Rust       let aui_tool_bar = AuiToolBar::new_full(&frame, constants::ID_ANY(),
    //                  Point { .. }, Size { .. }, constants::AUI_TB_DEFAULT_STYLE() as c_long);
    //   TypeScript const auiToolBar = createWxAuiToolBar(frame.ptr, ID_ANY, -1, -1, -1, -1,
    //                  BigInt(AUI_TB_DEFAULT_STYLE))!;
    // Sources: auitoolbar_gen.go:31, wx_aui_tool_bar.f90:139, wxauitoolbar_gen.jl:10,
    // wxauitoolbar_gen.lua:29, src/aui_tool_bar.rs:71, wxAuiToolBar_gen.ts:491.
    if (code.is_ffi())
    {
        // The default style is 0 (wxAUI_TB_DEFAULT_STYLE), so the mask is the node's own prop_style
        // only -- passing the default here would duplicate it in the emitted mask.
        GenFfiWindowCtorLongStyle(code, "wxAuiToolBar", "0");
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags(code::allow_scaling, false, "wxAUI_TB_DEFAULT_STYLE");

    return true;
}

bool AuiToolBarGenerator::AfterChildrenCode(Code& code)
{
    // Realize() is a no-argument member returning a bool (logical in Fortran, which cannot discard
    // it -- ignored_result); it takes no arguments, so GenFfiCall() cannot express it.
    if (code.is_ffi())
    {
        GenFfiNoArgCall(code, { "wxAuiToolBar", "Realize", "realize",
                                FfiLocalName(code.node(), code.get_language()),
                                FfiFortranResult::logical });
        return true;
    }

    code.NodeName().Function("Realize(").EndFunction();

    return true;
}

bool AuiToolBarGenerator::SettingsCode(Code& code)
{
    GenFormSettings(code);

    if (code.is_ffi())
    {
        // Each setter is a receiver-first wrapper member: wx_aui_tool_bar_set_tool_separation(obj,
        // sep) / set_tool_separation!(obj, sep) / obj:SetToolSeparation(sep) /
        // .SetToolSeparation(sep) / obj.set_tool_separation(sep) -- none is the C++
        // `.SetToolSeparation(...)` operator form, which every binding lacks (code.cpp:629).
        const auto emit_int_setter =
            [&](GenEnum::PropName prop, std::string_view method, std::string_view julia_method)
        {
            code.Eol(eol_if_needed);
            GenFfiCall(code, { "wxAuiToolBar", method, julia_method, "" },
                       [&](Code& call)
                       {
                           call.as_string(prop);
                       });
        };

        if (!code.is_PropValue(prop_separation, 5))
        {
            emit_int_setter(prop_separation, "SetToolSeparation", "set_tool_separation!");
        }

        if (code.HasValue(prop_margins))
        {
            // SetMargins(width, height) in five lanes (wx_aui_tool_bar.f90:441,
            // wxauitoolbar_gen.jl:254, wxauitoolbar_gen.lua:194, auitoolbar_gen.go:204,
            // wxAuiToolBar_gen.ts:239); Rust declares `set_margins(&self, size: Size)`
            // (src/aui_tool_bar.rs:304), so it takes a Size value instead.
            const wxSize margins = code.node()->as_wxSize(prop_margins);
            code.Eol(eol_if_needed);
            GenFfiCall(code, { "wxAuiToolBar", "SetMargins", "set_margins!", "" },
                       [&](Code& call)
                       {
                           if (code.is_rust())
                           {
                               call.Str("wx::support::Size { width: ")
                                   .itoa(margins.GetWidth())
                                   .Str(", height: ")
                                   .itoa(margins.GetHeight())
                                   .Str(" }");
                           }
                           else
                           {
                               call.itoa(margins.GetWidth()).Comma().itoa(margins.GetHeight());
                           }
                       });
        }

        if (!code.is_PropValue(prop_packing, 1))
        {
            emit_int_setter(prop_packing, "SetToolPacking", "set_tool_packing!");
        }

        return true;
    }

    if (!code.is_PropValue(prop_separation, 5))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetToolSeparation(")
            .as_string(prop_separation)
            .EndFunction();
    }

    if (code.HasValue(prop_margins))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetMargins(")
            .as_string(prop_margins)
            .EndFunction();
    }

    if (!code.is_PropValue(prop_packing, 1))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetToolPacking(")
            .as_string(prop_packing)
            .EndFunction();
    }

    return true;
}

bool AuiToolBarGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/aui/auibar.h>", set_src, set_hdr);

    return true;
}

// REVIEW: [KeyWorks - 05-13-2021] Unlike wxToolBar, you can't store a pointer in a wxAuiToolBar
// item -- the closest equivalent is m_userdata, but that's a long so it won't work for storing a
// pointer.
void AuiToolBarGenerator::OnTool(wxCommandEvent& /* event unused */)
{
#if 0
    auto toolbar = wxDynamicCast(event.GetEventObject(), wxAuiToolBar);

    auto wxobject = toolbar->GetToolClientData(event.GetToolId());
    if (wxobject)
    {
        wxGetFrame().getMockup()->SelectNode(wxobject);
    }
#endif
}

// ../../wxSnapShot/src/xrc/xh_auitoolb.cpp
// ../../../wxWidgets/src/xrc/xh_auitoolb.cpp

int AuiToolBarGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxAuiToolBar");

    if (node->as_int(prop_packing) >= 0)
        ADD_ITEM_PROP(prop_packing, "packing")
    if (node->as_int(prop_separation) >= 0)
        ADD_ITEM_PROP(prop_separation, "separation")
    ADD_ITEM_PROP(prop_margins, "margins")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void AuiToolBarGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxAuiToolBarXmlHandler");
}

bool AuiToolBarGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                     GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/aui'");
        return true;
    }
    return false;
}

//////////////////////////////////////////  AuiToolGenerator
/////////////////////////////////////////////

bool AuiToolGenerator::ConstructionCode(Code& code)
{
    GenToolCode(code);
    // GenFfiAuiToolCode() already emits the SetState for a non-normal initial state (the FFI lanes
    // capture the returned wxAuiToolBarItem in a scratch local there); the `.NodeName().SetState`
    // operator form below names no wrapper member.
    if (!code.is_ffi() && code.node()->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL")
    {
        code.Eol().NodeName().Function("SetState(").as_string(prop_initial_state).EndFunction();
    }

    return true;
}

int AuiToolGenerator::GetRequiredVersion(Node* node)
{
    if (node->HasProp(prop_initial_state) &&
        node->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL")
    {
        return std::max(minRequiredVer + 2, BaseGenerator::GetRequiredVersion(node));
    }
    if (node->as_bool(prop_disabled))
    {
        return std::max(minRequiredVer + 1, BaseGenerator::GetRequiredVersion(node));
    }
    return BaseGenerator::GetRequiredVersion(node);
}

int AuiToolGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto item = InitializeXrcObject(node, object);
    GenXrcObjectAttributes(node, item, "tool");
    GenXrcToolProps(node, item, xrc_flags);

    return BaseGenerator::xrc_updated;
}

bool AuiToolGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                   std::set<std::string>& /* set_hdr */, GenLang /* language */)
{
    if (node->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL")
    {
        set_src.insert("#include <wx/aui/framemanager.h>");
        return true;
    }
    return false;
}

//////////////////////////////////////////  AuiToolLabelGenerator
/////////////////////////////////////////////

bool AuiToolLabelGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes call the owning toolbar's AddLabel(tool_id, label, width), which returns
    // a wxAuiToolBarItem (auitoolbar_gen.go:99, wxAuiToolBar_gen.ts:105, wxauitoolbar_gen.jl:112,
    // wxauitoolbar_gen.lua:88, src/aui_tool_bar.rs:147, wx_aui_tool_bar.f90:268). The generic
    // ParentName().Function("AddLabel(") path below names no callable member there.
    if (code.is_ffi())
    {
        Node* node = code.node();
        code.Eol(eol_if_needed);
        GenFfiAuiToolFixedItem(
            code, { "wxAuiToolBar", "AddLabel", "add_label" },
            [&](Code& args)
            {
                GenFfiIdArg(args);
                args.Comma().QuotedString(prop_label).Comma().itoa(node->as_int(prop_width));
            });
        return true;
    }

    if (code.node()->is_Parent(gen_wxAuiToolBar))
    {
        code.ParentName().Function("AddLabel(");
    }
    else
    {
        code.FormFunction("AddLabel(");
    }
    code.as_string(prop_id).Comma().QuotedString(prop_label);
    if (code.IntValue(prop_width) >= 0)
    {
        code.Comma().as_string(prop_width);
    }
    code.EndFunction();

    return true;
}

int AuiToolLabelGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto item = InitializeXrcObject(node, object);
    GenXrcObjectAttributes(node, item, "label");
    GenXrcToolProps(node, item, xrc_flags);

    return BaseGenerator::xrc_updated;
}

//////////////////////////////////////////  AuiToolSpacerGenerator
/////////////////////////////////////////////

bool AuiToolSpacerGenerator::ConstructionCode(Code& code)
{
    // wxAuiToolBar::AddSpacer(pixels) returns a wxAuiToolBarItem and takes the pixel width (not a
    // FromDIP() expression -- no binding wraps wxSize in one).
    if (code.is_ffi())
    {
        Node* node = code.node();
        code.Eol(eol_if_needed);
        GenFfiAuiToolFixedItem(code, { "wxAuiToolBar", "AddSpacer", "add_spacer" },
                               [&](Code& args)
                               {
                                   args.itoa(node->as_int(prop_width));
                               });
        return true;
    }

    if (code.node()->is_Parent(gen_wxAuiToolBar))
    {
        code.ParentName().Function("AddSpacer(");
    }
    else
    {
        code.FormFunction("AddSpacer(");
    }
    code.ParentName().Function("FromDIP(").as_string(prop_width).Str(")").EndFunction();

    return true;
}

int AuiToolSpacerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t /* xrc_flags */)
{
    auto item = InitializeXrcObject(node, object);
    GenXrcObjectAttributes(node, item, "space");
    item.append_child("width").text().set(node->as_string(prop_width));

    return BaseGenerator::xrc_updated;
}

//////////////////////////////////////////  AuiToolStretchSpacerGenerator
/////////////////////////////////////////////

bool AuiToolStretchSpacerGenerator::ConstructionCode(Code& code)
{
    // wxAuiToolBar::AddStretchSpacer(proportion) returns a wxAuiToolBarItem.
    if (code.is_ffi())
    {
        Node* node = code.node();
        code.Eol(eol_if_needed);
        GenFfiAuiToolFixedItem(code, { "wxAuiToolBar", "AddStretchSpacer", "add_stretch_spacer" },
                               [&](Code& args)
                               {
                                   args.itoa(node->as_int(prop_proportion));
                               });
        return true;
    }

    if (code.node()->is_Parent(gen_wxAuiToolBar))
    {
        code.ParentName().Function("AddStretchSpacer(");
    }
    else
    {
        code.FormFunction("AddStretchSpacer(");
    }

    if (code.IntValue(prop_proportion) != 1)
    {
        code.as_string(prop_proportion);
    }
    code.EndFunction();

    return true;
}

int AuiToolStretchSpacerGenerator::GenXrcObject(Node* node, pugi::xml_node& object,
                                                size_t /* xrc_flags */)
{
    auto item = InitializeXrcObject(node, object);
    GenXrcObjectAttributes(node, item, "space");
    item.append_child("proportion").text().set(node->as_string(prop_proportion));

    return BaseGenerator::xrc_updated;
}
