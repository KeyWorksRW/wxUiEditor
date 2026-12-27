/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxPanel Form generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-04-2026]

#include <wx/panel.h>  // Base header for wxPanel

#include "ffi_names.h"      // GetTypeScriptFormVar
#include "gen_base.h"       // BaseCodeGenerator -- Generate Src and Hdr files for Base Class
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "node_creator.h"   // Class used to create nodes
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties
#include "write_code.h"     // WriteCode -- Write code to Scintilla or file
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

#include "gen_panel_form.h"

wxObject* PanelFormGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxPanel(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                               DlgSize(node, prop_size), GetStyleInt(node));
    if (node->HasValue(prop_extra_style))
    {
        int ex_style = 0;
        // Can't use multiview because get_ConstantAsInt() searches an unordered_map which
        // requires a std::string to pass to it
        const wxue::StringVector mstr(node->as_string(prop_extra_style), '|');
        for (auto& iter: mstr)
        {
            // Friendly names will have already been converted, so normal lookup works fine.
            ex_style |= NodeCreation.get_ConstantAsInt(iter);
        }

        widget->SetExtraStyle(widget->GetExtraStyle() | ex_style);
    }

    if (node->is_PropValue(prop_variant, "small"))
    {
        widget->SetWindowVariant(wxWINDOW_VARIANT_SMALL);
    }
    else if (node->is_PropValue(prop_variant, "mini"))
    {
        widget->SetWindowVariant(wxWINDOW_VARIANT_MINI);
    }
    else if (node->is_PropValue(prop_variant, "large"))
    {
        widget->SetWindowVariant(wxWINDOW_VARIANT_LARGE);
    }

    return widget;
}

bool PanelFormGenerator::ConstructionCode(Code& code)
{
    // Note: Form construction is called before any indentation is set
    if (code.is_cpp())
    {
        code.Str("bool ").as_string(prop_class_name);
        code += "::Create(wxWindow* parent, wxWindowID id";
        code.Comma().Str("const wxPoint& pos").Comma().Str("const wxSize& size");
        code.Comma().Str("long style").Comma().Str("const wxString& name)");
        code.OpenBrace();
    }
    else if (code.is_python())
    {
        code.Add("class ").NodeName().Add("(wx.Panel):\n");
        code.Eol().Tab().Add("def __init__(self, parent, id=").as_string(prop_id);
        code.Indent(3);
        code.Comma().Add("pos=").Pos(prop_pos, code::force_scaling);
        code.Comma().Add("size=").WxSize(prop_size, code::force_scaling);
        code.Comma().CheckLineLength(sizeof("style=") + code.node()->as_string(prop_style).size() +
                                     4);
        code.Add("style=").Style().Comma();
        const size_t name_len = code.HasValue(prop_window_name) ?
                                    code.node()->as_string(prop_window_name).size() :
                                    sizeof("wx.DialogNameStr");
        code.CheckLineLength(sizeof("name=") + name_len + 4);
        code.Str("name=");
        if (code.HasValue(prop_window_name))
        {
            code.QuotedString(prop_window_name);
        }
        else
        {
            code.Str("wx.PanelNameStr");
        }
        code.Str("):");
        code.Unindent();
        code.Eol() += "wx.Panel.__init__(self)";
    }
    else if (code.is_fortran())
    {
        // panel = wx_panel_create(parent_window, wxID_ANY(), -1, -1, -1, -1, 0) (wx_panel.f90:37).
        // The form handle is `form_window`, which GetFortranParentRef() returns for every child of
        // the form, so the entry's `form = form_window%ptr` returns the panel to the caller.
        code.Str(GetFortranFormVar(code.node()))
            .Str(" = wx_panel_create(parent_window, ")
            .Str(GetFortranIdExpression(code.node()));
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
    }
    else if (code.is_go())
    {
        // state.panel = wx.NewPanel(parent, wx.ID_ANY, -1, -1, -1, -1, 0) (panel_gen.go:29). The
        // form's receiver is `state.panel` (GetGoFormReceiver), which GetGoParentRef() returns for
        // every child of the form, so `return state.panel` returns the panel to the caller.
        code.Str(GetGoFormReceiver(code.node())).Str(" = wx.NewPanel(parent");
        GenGoWindowIdArg(code);
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
    }
    else if (code.is_julia())
    {
        // panel = wxPanel(parent, KwxFFI.ID_ANY(), -1, -1, -1, -1, 0) (wxpanel_gen.jl:3). The
        // form's local is `panel` (GetJuliaFormVar), which GetJuliaParentRef() returns for every
        // child of the form.
        code.Str(GetJuliaFormVar(code.node()))
            .Str(" = wxPanel(parent, ")
            .Str(GetJuliaIdExpression(code.node()));
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
    }
    else if (code.is_typescript())
    {
        // const panel = createWxPanel(parent, ID_ANY, -1, -1, -1, -1, 0)!;
        // (wxPanel_gen.ts:52). The returned TypeScript factory takes the form's panel as its
        // parent, matching GetTypeScriptFormVar().
        code.Str("const ")
            .Str(GetTypeScriptFormVar(code.node()))
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxPanel"))
            .Str("(parent, ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str(")!").Str(code.get_traits().stmt_end);
    }
    else if (code.is_luajit())
    {
        // local panel = wx_classes.wxPanel.Create(parent, wx.ID_ANY, -1, -1, -1, -1, 0)
        // (wxpanel_gen.lua:22). The form's local is `panel` (GetLuaJITFormVar), which
        // GetLuaJITParentRef() returns for every child of the form.
        code.Str("local ")
            .Str(GetLuaJITFormVar(code.node()))
            .Str(" = wx_classes.wxPanel.Create(parent");
        code.Comma().Str(GetLuaJITIdExpression(code.node()));
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
    }
    else if (code.is_ruby())
    {
        code.Add("class ").NodeName().Add(" < Wx::Panel").Eol();
        code.AddPublicRubyMembers();
        code.Eol(eol_if_needed).Tab().Add("def initialize(parent");
        // Indent any wrapped lines
        code.Indent(3);
        code.Str(", id=");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("Wx::ID_ANY");
        }
        // We have to break these out in order to add the variable assignment (pos=, size=, etc.)
        code.Comma()
            .CheckLineLength(sizeof("pos = Wx::DEFAULT_POSITION"))
            .Str("pos = ")
            .Pos(prop_pos);
        code.Comma()
            .CheckLineLength(sizeof("size = Wx::DEFAULT_SIZE"))
            .Str("size = ")
            .WxSize(prop_size);
        code.Comma()
            .CheckLineLength(sizeof("style = Wx::DEFAULT_DIALOG_STYLE"))
            .Str("style = ")
            .Style();
        if (code.HasValue(prop_window_name))
        {
            code.Comma().CheckLineLength(sizeof("name = ") +
                                         code.node()->as_string(prop_window_name).size() + 2);
            code.Str("name = ").QuotedString(prop_window_name);
        }

        code.EndFunction();
        code.Unindent();
        if (auto indent_pos = code.GetCode().find("parent"); wxue::is_found(indent_pos))
        {
            auto rfind_pos = code.GetCode().rfind("\n", indent_pos - 1);
            if (wxue::is_found(rfind_pos))
            {
                indent_pos = indent_pos - (rfind_pos + 1);
                const std::string spaces(indent_pos, ' ');
                code.GetCode().Replace("\t\t\t\t", spaces, true);
            }
        }
    }
    else
    {
        code.AddComment("Unknown language", true);
    }

    code.ResetIndent();
    code.ResetBraces();  // In C++, caller must close the final brace after all construction

    return true;
}

bool PanelFormGenerator::SettingsCode(Code& code)
{
    if (!code.node()->is_PropValue(prop_variant, "normal"))
    {
        const std::string variant_target =
            code.is_typescript() ?
                GetTypeScriptFormVar(code.node()) :
                (code.is_go() ? GetGoFormReceiver(code.node()) :
                                (code.is_luajit() ? GetLuaJITFormVar(code.node()) : std::string()));
        if (code.is_fortran())
        {
            // kwxFortran: call wx_window_set_window_variant(form_window, wxWINDOW_VARIANT_SMALL())
            // (wx_window.f90:553).
            code.Eol(eol_if_empty)
                .Str("call wx_window_set_window_variant(")
                .Str(GetFortranFormVar(code.node()))
                .Comma();
            if (code.node()->is_PropValue(prop_variant, "small"))
            {
                code.Str(code.FfiConstant("WINDOW_VARIANT_SMALL"));
            }
            else if (code.node()->is_PropValue(prop_variant, "mini"))
            {
                code.Str(code.FfiConstant("WINDOW_VARIANT_MINI"));
            }
            else
            {
                code.Str(code.FfiConstant("WINDOW_VARIANT_LARGE"));
            }
            code.EndFunction();
        }
        else if (code.is_typescript())
        {
            // The wrapper member is on the panel local, not an unqualified method.
            code.Eol(eol_if_empty).Str(variant_target).Str(".SetWindowVariant(");
        }
        else if (code.is_go())
        {
            // kwxGO: state.panel.SetWindowVariant(wx.WINDOW_VARIANT_SMALL) (window_gen.go:106).
            code.Eol(eol_if_empty).Str(variant_target).Str(".SetWindowVariant(");
        }
        else if (code.is_luajit())
        {
            // kwxLuaJIT: panel:SetWindowVariant(wx.WINDOW_VARIANT_SMALL) (wxwindow_gen.lua:116).
            code.Eol(eol_if_empty).Str(variant_target).Function("SetWindowVariant(");
        }
        else
        {
            code.Eol(eol_if_empty).FormFunction("SetWindowVariant(");
        }
        if (!code.is_fortran())
        {
            if (code.node()->is_PropValue(prop_variant, "small"))
            {
                code.Add("wxWINDOW_VARIANT_SMALL");
            }
            else if (code.node()->is_PropValue(prop_variant, "mini"))
            {
                code.Add("wxWINDOW_VARIANT_MINI");
            }
            else
            {
                code.Add("wxWINDOW_VARIANT_LARGE");
            }

            code.EndFunction();
        }
    }

    if (code.is_typescript())
    {
        // The TypeScript factory has already created the panel; no Create()/super() follows.
        code.Eol(eol_if_needed);
    }
    else if (code.is_fortran())
    {
        // The kwxFortran factory created the panel; no Create()/super() follows.
        code.Eol(eol_if_needed);
    }
    else if (code.is_julia())
    {
        // The kwxJulia factory created the panel; no Create()/super() follows.
        code.Eol(eol_if_needed);
    }
    else if (code.is_go())
    {
        // The kwxGO factory created the panel; no Create()/super() follows.
        code.Eol(eol_if_needed);
    }
    else if (code.is_luajit())
    {
        // The kwxLuaJIT factory created the panel; no Create()/super() follows.
        code.Eol(eol_if_needed);
    }
    else if (code.is_cpp())
    {
        code.Eol(eol_if_needed) += "if (!";
        if (code.node()->HasValue(prop_subclass))
        {
            code.as_string(prop_subclass);
        }
        else
        {
            code += "wxPanel";
        }
        code += "::Create(parent, id, pos, size, style, name))";
        code.Eol().OpenBrace().Str("return false;").CloseBrace().Eol(eol_always);
    }
    else if (code.is_python())
    {
        code.Eol(eol_if_needed).Str("if not self.Create(parent, id, pos, size, style, name):");
        code.Eol().Tab().Str("return");
    }
    else if (code.is_ruby())
    {
        code.Eol(eol_if_needed).Str("super(parent, id, pos, size, style");
        if (code.HasValue(prop_window_name))
        {
            code.Comma().Str("name");
        }
        code.Str(")");
        // REVIEW: [Randalphwa - 07-17-2023] The following doesn't work with an error that
        // Wx::Panel.create doesn't exist. code.Eol(eol_if_needed).Str("return false unless
        // Wx::Panel.create(parent, id, pos, size, style, name)");
    }
    else
    {
        return false;
    }

    return true;
}

bool PanelFormGenerator::AfterChildrenCode(Code& code)
{
    const Node* form = nullptr;
    Node* node = code.node();
    Node* form_sizer = nullptr;
    if (node->is_Form())
    {
        form = node;
        ASSERT_MSG(form->get_ChildCount(), "Trying to generate code for a wxform with no children.")
        if (!form->get_ChildCount())
        {
            return true;  // empty dialog, so nothing to do
        }
        ASSERT_MSG(form->get_Child(0)->is_Sizer() || form->is_Gen(gen_PanelForm),
                   "Expected first child of a wxform to be a sizer.");
        if (form->get_Child(0)->is_Sizer())
        {
            form_sizer = form->get_Child(0);
        }
    }
    else
    {
        form = node->get_Form();
    }

    const wxSize min_size = form->as_wxSize(prop_minimum_size);
    const wxSize max_size = form->as_wxSize(prop_maximum_size);
    const wxSize size = form->as_wxSize(prop_size);

    if (code.is_typescript())
    {
        // kwxTypeScript attaches the panel's first sizer with Window.SetSizer(sizer, deleteOld)
        // or SetSizerAndFit(sizer, deleteOld) and sets min/max size as two integers
        // (wxWindow_gen.ts:1312/1316/1320/1324).
        const std::string form_var = GetTypeScriptFormVar(code.node());
        if (!form_sizer)
        {
            if (min_size != wxDefaultSize)
            {
                code.Eol()
                    .Str(form_var)
                    .Str(".SetMinSize(")
                    .itoa(min_size.x)
                    .Comma()
                    .itoa(min_size.y)
                    .EndFunction();
            }
            if (max_size != wxDefaultSize)
            {
                code.Eol()
                    .Str(form_var)
                    .Str(".SetMaxSize(")
                    .itoa(max_size.x)
                    .Comma()
                    .itoa(max_size.y)
                    .EndFunction();
            }
            return true;
        }

        if (min_size != wxDefaultSize)
        {
            code.Eol()
                .Str(form_var)
                .Str(".SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        if (max_size != wxDefaultSize)
        {
            code.Eol()
                .Str(form_var)
                .Str(".SetMaxSize(")
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        const bool use_fit = size == wxDefaultSize;
        code.Eol()
            .Str(form_var)
            .Str(use_fit ? ".SetSizerAndFit(" : ".SetSizer(")
            .NodeName(form_sizer)
            .Str(".ptr, true")
            .EndFunction();
        return true;
    }

    if (code.is_fortran())
    {
        // kwxFortran attaches the panel's first sizer with
        // `call wx_window_set_sizer_and_fit(form_window, sizer, .true.)` or
        // `call wx_window_set_sizer(form_window, sizer, .true.)` (wx_window.f90:2352/2359),
        // matching the explicit-size rule the other kwx lanes use. Minimum/maximum size are
        // emitted by GenWindowSettings() (Code::GenMinMaxSize()) for the same form node, so they
        // are not repeated here.
        const std::string form_var = GetFortranFormVar(code.node());
        if (!form_sizer)
        {
            return true;
        }
        const bool use_fit = size == wxDefaultSize;
        code.Eol()
            .Str(use_fit ? "call wx_window_set_sizer_and_fit(" : "call wx_window_set_sizer(")
            .Str(form_var)
            .Comma()
            .NodeName(form_sizer)
            .Str(", .true.")
            .EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // kwxJulia attaches the panel's first sizer with set_sizer_and_fit!(panel, sizer, true)
        // or set_sizer!(panel, sizer, true) (wxwindow_gen.jl:1637/1644) and sets min/max size as
        // two integers (wxwindow_gen.jl:1625/1631).
        const std::string form_var = GetJuliaFormVar(code.node());
        if (min_size != wxDefaultSize)
        {
            code.Eol()
                .Str("set_min_size!(")
                .Str(form_var)
                .Comma()
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        if (max_size != wxDefaultSize)
        {
            code.Eol()
                .Str("set_max_size!(")
                .Str(form_var)
                .Comma()
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        if (!form_sizer)
        {
            return true;
        }
        const bool use_fit = size == wxDefaultSize;
        code.Eol()
            .Str(use_fit ? "set_sizer_and_fit!(" : "set_sizer!(")
            .Str(form_var)
            .Comma()
            .NodeName(form_sizer)
            .Str(", true")
            .EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // kwxLuaJIT attaches the panel's first sizer with panel:SetSizerAndFit(sizer, true)
        // or panel:SetSizer(sizer, true) (wxwindow_gen.lua:1211/1207) and sets min/max size as
        // two integers (wxwindow_gen.lua:1199/1203).
        const std::string form_var = GetLuaJITFormVar(code.node());
        if (min_size != wxDefaultSize)
        {
            code.Eol()
                .Str(form_var)
                .Function("SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        if (max_size != wxDefaultSize)
        {
            code.Eol()
                .Str(form_var)
                .Function("SetMaxSize(")
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        if (!form_sizer)
        {
            return true;
        }
        const bool use_fit = size == wxDefaultSize;
        code.Eol()
            .Str(form_var)
            .Function(use_fit ? "SetSizerAndFit(" : "SetSizer(")
            .NodeName(form_sizer)
            .Str(", true")
            .EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // kwxGO attaches the panel's first sizer with state.panel.SetSizerAndFit(sizer.Ptr(), true)
        // or state.panel.SetSizer(sizer.Ptr(), true) (window_gen.go:1260/1264) and sets min/max
        // size as two integers (window_gen.go:1252/1256).
        const std::string form_var = GetGoFormReceiver(code.node());
        if (min_size != wxDefaultSize)
        {
            code.Eol(eol_if_empty)
                .Str(form_var)
                .Str(".SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        if (max_size != wxDefaultSize)
        {
            code.Eol(eol_if_empty)
                .Str(form_var)
                .Str(".SetMaxSize(")
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        if (!form_sizer)
        {
            return true;
        }
        const bool use_fit = size == wxDefaultSize;
        code.Eol(eol_if_empty)
            .Str(form_var)
            .Str(use_fit ? ".SetSizerAndFit(" : ".SetSizer(")
            .NodeName(form_sizer)
            .Str(".Ptr(), true")
            .EndFunction();
        return true;
    }

    if (!form_sizer)
    {
        if (min_size != wxDefaultSize)
        {
            code.Eol()
                .FormFunction("SetMinSize(")
                .WxSize(prop_minimum_size, code::force_scaling)
                .EndFunction();
        }
        if (max_size != wxDefaultSize)
        {
            code.Eol()
                .FormFunction("SetMaxSize(")
                .WxSize(prop_maximum_size, code::force_scaling)
                .EndFunction();
        }

        // Note that without a sizer, we cannot calculate a default dimension
        if (size != wxDefaultSize)
        {
            code.Eol()
                .FormFunction("SetSize(")
                .WxSize(prop_size, code::force_scaling)
                .EndFunction();
        }

        return true;
    }

    if (min_size == wxDefaultSize && max_size == wxDefaultSize && size == wxDefaultSize)
    {
        code.FormFunction("SetSizerAndFit(").NodeName(form_sizer).EndFunction();
    }
    else
    {
        if (min_size != wxDefaultSize)
        {
            code.Eol()
                .FormFunction("SetMinSize(")
                .WxSize(prop_minimum_size, code::force_scaling)
                .EndFunction();
        }
        if (max_size != wxDefaultSize)
        {
            code.Eol()
                .FormFunction("SetMaxSize(")
                .WxSize(prop_maximum_size, code::force_scaling)
                .EndFunction();
        }

        if (form->as_wxSize(prop_size) != wxDefaultSize)
        {
            // If both size.x and size.y are set to non-default values, then set the window size and
            // call Layout() to layout the child controls to match the new size. However, if one
            // dimension has a default value, then we need to call Fit() first to calculate what
            // that size should be, then call SetSize() and Layout().

            code.FormFunction("SetSizer(").NodeName(form_sizer).EndFunction();
            if (size.x == wxDefaultCoord || size.y == wxDefaultCoord)
            {
                Code code_temp = code;
                code_temp.clear();
                code_temp.FormFunction("SetSize(")
                    .WxSize(prop_size, code::force_scaling)
                    .EndFunction();
                const size_t comment_column = code_temp.size() + 2;

                code_temp = code;
                code_temp.clear();
                code_temp.FormFunction("Fit(").EndFunction();
                while (code_temp.size() < comment_column)
                {
                    code_temp += ' ';
                }
                code.Eol().Str(code_temp);
                if (size.x == wxDefaultCoord)
                {
                    code += "// calculate width";
                }
                else
                {
                    code += "// calculate height";
                }

                code.Eol()
                    .FormFunction("SetSize(")
                    .WxSize(prop_size, code::force_scaling)
                    .EndFunction();
                code.Str("  // set specified and calculated size dimensions");

                code_temp = code;
                code_temp.clear();
                code_temp.FormFunction("Layout(").EndFunction();
                while (code_temp.size() < comment_column)
                {
                    code_temp += ' ';
                }
                code.Eol().Str(code_temp).Str("// change layout to match SetSize() value");
            }
            else
            {
                code.Eol()
                    .FormFunction("SetSize(")
                    .WxSize(prop_size, code::force_scaling)
                    .EndFunction();
                code.Eol().FormFunction("Layout(").EndFunction();
            }
        }
        else
        {
            code.FormFunction("SetSizerAndFit(").NodeName(form_sizer).EndFunction();
        }
    }

    // REVIEW: [Randalphwa - 08-08-2024] gen_dialog checks for a child that has focus and sets it
    // here. Should we do the same for wxPanel?

    return true;
}

bool PanelFormGenerator::HeaderCode(Code& code)
{
    const Node* node = code.node();

    code.NodeName() += "() {}";
    code.Eol().NodeName().Str("(wxWindow* parent, wxWindowID id = ").as_string(prop_id);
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

    const std::string& style = node->as_string(prop_style);
    const std::string& win_style = node->as_string(prop_window_style);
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

    if (!node->as_string(prop_window_name).empty())
    {
        code.Comma().Str("const wxString &name = ").QuotedString(prop_window_name);
    }
    else
    {
        code.Comma().Str("const wxString &name = wxPanelNameStr");
    }

    code.Str(")").Eol().OpenBrace().Str("Create(parent, id, pos, size, style, name);").CloseBrace();

    code.Eol().Str("bool Create(wxWindow *parent");
    code.Comma().Str("wxWindowID id = ").as_string(prop_id);
    code.Comma().Str("const wxPoint& pos = ");

    if (position == wxDefaultPosition)
    {
        code.Str("wxDefaultPosition");
    }
    else
    {
        code.Pos(prop_pos, no_dpi_scaling);
    }

    code.Comma().Str("const wxSize& size = ");

    if (size == wxDefaultSize)
    {
        code.Str("wxDefaultSize");
    }
    else
    {
        code.WxSize(prop_size, no_dpi_scaling);
    }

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

    code.Comma().Str("const wxString &name = ");
    if (node->HasValue(prop_window_name))
    {
        code.QuotedString(prop_window_name);
    }
    else
    {
        code.Str("wxPanelNameStr");
    }

    // Extra eols at end to force space before "Protected:" section
    code.EndFunction().Eol().Eol();

    return true;
}

bool PanelFormGenerator::BaseClassNameCode(Code& code)
{
    if (code.HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += "wxPanel";
    }

    return true;
}

int PanelFormGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    int result = BaseGenerator::xrc_updated;
    if (node->get_Parent() && node->get_Parent()->is_Sizer())
    {
        result = BaseGenerator::xrc_sizer_item_created;
    }
    pugi::xml_node item = InitializeXrcObject(node, object);

    item.append_attribute("class").set_value("wxPanel");
    object.append_attribute("name").set_value(node->as_string(prop_class_name));

    if (!node->is_PropValue(prop_variant, "normal"))
    {
        ADD_ITEM_PROP(prop_variant, "variant")
    }
    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void PanelFormGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxPanelXmlHandler");
}

bool PanelFormGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/panel.h>", set_src, set_hdr);

    return true;
}

wxue::string PanelFormGenerator::GetPythonHelpText(Node* /* node */)
{
    return "wx.Panel";
}

wxue::string PanelFormGenerator::GetRubyHelpText(Node* /* node */)
{
    return "Wx::Panel";
}

wxue::string PanelFormGenerator::GetPythonURL(Node* /* node */)
{
    return "wx.Panel.html";
}

wxue::string PanelFormGenerator::GetRubyURL(Node* /* node */)
{
    return "Wx/Panel.html";
}
