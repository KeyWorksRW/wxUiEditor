/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxDialog generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-02-2026]

#include <wx/dialog.h>  // wxDialogBase class

#include <array>  // std::to_array

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // GetGoFormReceiver
#include "gen_base.h"       // BaseCodeGenerator -- Generate Src and Hdr files for Base Class
#include "gen_common.h"     // Common component functions
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "node_creator.h"   // Class used to create nodes
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties
#include "write_code.h"     // WriteCode -- Write code to Scintilla or file
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

#include "gen_dialog.h"

// Static helper functions for ConstructionCode — extracted from ConstructionCode to reduce
// complexity when adding FFI language support.

static void ConstructionCodeCpp(Code& code)
{
    code.Str("bool ").as_string(prop_class_name);
    code += "::Create(wxWindow* parent, wxWindowID id, const wxString& title,\n\tconst "
            "wxPoint& pos, const wxSize& size, "
            "long style, const wxString &name)";
    code.OpenBrace();

    if (code.HasValue(prop_extra_style))
    {
        code.Eol(eol_if_needed)
            .FormFunction("SetExtraStyle(GetExtraStyle() | ")
            .Add(prop_extra_style);
        code.EndFunction();
    }

    if (isScalingEnabled(code.node(), prop_pos) || isScalingEnabled(code.node(), prop_size))
    {
        code.AddComment("Scaling of pos and size are handled after the dialog")
            .AddComment("has been created and controls added.");
    }
    code.Eol(eol_if_needed) += "if (!";
    if (code.node()->HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += "wxDialog";
    }
    code += "::Create(";
    if (code.node()->HasValue(prop_subclass_params))
    {
        code += code.node()->as_string(prop_subclass_params);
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
    code += "parent, id, title, pos, size, style, name))";
    code.OpenBrace().Str("return false;").CloseBrace();
}

static void ConstructionCodePython(Code& code)
{
    // The Python version creates an empty wx.Dialog and generates the Create() method in
    // SettingsCode(). From the user's perspective, it looks like one-step creation, but
    // it's actually two steps.
    code.Add("class ").NodeName().Str("(wx.Dialog):");
    code.Eol().Tab().Add("def __init__(self, parent, id=").as_string(prop_id);
    code.Indent(3);
    code.Comma().Str("title=").QuotedString(prop_title).Comma().Add("pos=").Pos(prop_pos);
    code.Comma().Str("size=").WxSize(prop_size).Comma();
    code.CheckLineLength(std::string_view("style=").size() +
                         code.node()->as_string(prop_style).size() + 4);
    code.Add("style=").Style().Comma();
    const size_t name_len = code.HasValue(prop_window_name) ?
                                code.node()->as_string(prop_window_name).size() :
                                std::string_view("wx.DialogNameStr").size();
    code.CheckLineLength(std::string_view("name=").size() + name_len + 4);
    code.Str("name=");
    if (code.HasValue(prop_window_name))
    {
        code.QuotedString(prop_window_name);
    }
    else
    {
        code.Str("wx.DialogNameStr");
    }
    code.Str("):");
    code.Unindent();
    code.Eol() += "wx.Dialog.__init__(self)";
}

static void ConstructionCodeRuby(Code& code)
{
    code.Add("class ").NodeName().Add(" < Wx::Dialog").Eol();
    code.AddPublicRubyMembers();
    code.Eol(eol_if_needed).Tab().Add("def initialize(parent");
    // Indent any wrapped lines
    code.Indent(3);
    code.Str(", id = ");
    if (code.HasValue(prop_id))
    {
        code.Add(prop_id);
    }
    else
    {
        code.Add("Wx::ID_ANY");
    }
    code.Comma().Str("title = ").QuotedString(prop_title);
    // We have to break these out in order to add the variable assignment (pos=, size=, etc.)
    code.Comma()
        .CheckLineLength(std::string_view("pos = Wx::DEFAULT_POSITION").size())
        .Str("pos = ")
        .Pos(prop_pos);
    code.Comma()
        .CheckLineLength(std::string_view("size = Wx::DEFAULT_SIZE").size())
        .Str("size = ")
        .WxSize(prop_size);
    code.Comma()
        .CheckLineLength(std::string_view("style = Wx::DEFAULT_DIALOG_STYLE").size())
        .Str("style = ")
        .Style();
    if (code.HasValue(prop_window_name))
    {
        code.Comma().CheckLineLength(std::string_view("name = ").size() +
                                     code.node()->as_string(prop_window_name).size() + 2);
        code.Str("name = ").QuotedString(prop_window_name);
    }

    code.EndFunction();
    code.Unindent();
    if (auto indent_pos = code.GetCode().find("initialize(parent"); wxue::is_found(indent_pos))
    {
        indent_pos += sizeof("initialize(") - 1;
        indent_pos -= code.GetCode().rfind("\n", indent_pos);
        const std::string spaces(indent_pos, ' ');
        code.GetCode().Replace("\t\t\t\t", spaces, true);
    }
}

static void ConstructionCodeFortran(Code& code)
{
    // form_window = wx_dialog_create(parent_window, wxID_ANY(), "Main Test Dialog", -1, -1, -1,
    //     -1, wxDEFAULT_DIALOG_STYLE())
    // The kwxFortran factory takes the parent wrapper, the id, the title and the four
    // position/size integers, then the style (wx_dialog.f90:172). The generated entry already
    // declared `form_window` and assigned `parent_window%ptr = parent`.
    code.Str(GetFortranFormVar(code.node())).Str(" = wx_dialog_create(").Str("parent_window");
    code.Comma().Str(GetFortranIdExpression(code.node()));
    code.Comma();
    if (code.HasValue(prop_title))
    {
        code.QuotedString(prop_title);
    }
    else
    {
        code.Str("\"\"");
    }
    GenFortranWindowPosSizeStyleArgs(code, "wxDEFAULT_DIALOG_STYLE()");
    code.EndFunction();
}

static void ConstructionCodeGo(Code& code)
{
    // state.dialog = wx.NewDialog(parent, wx.ID_ANY, "<title>", -1, -1, -1, -1, style)
    code.Str(GetGoFormReceiver(code.node())).Str(" = wx.NewDialog(parent");
    GenGoWindowIdArg(code);
    code.Comma().QuotedString(prop_title);
    GenGoWindowPosSizeStyleArgs(code, "wxDEFAULT_DIALOG_STYLE");
    code.EndFunction();
}

static void ConstructionCodeJulia(Code& code)
{
    // dialog = wxDialog(parent, KwxFFI.ID_ANY(), "<title>", -1, -1, -1, -1,
    // KwxFFI.DEFAULT_DIALOG_STYLE()) The kwxJulia factory takes the parent wrapper, the id, the
    // title and the four position/size integers, then the style as a single integer
    // (wxdialog_gen.jl:3).
    code.Str(GetJuliaFormVar(code.node()))
        .Str(" = wxDialog(")
        .Str("parent")
        .Comma()
        .Str(GetJuliaIdExpression(code.node()))
        .Comma()
        .QuotedString(prop_title);
    GenJuliaWindowPosSizeStyleArgs(code, "KwxFFI.DEFAULT_DIALOG_STYLE()");
    code.EndFunction();
}

static void ConstructionCodeLuaJIT(Code& code)
{
    // local dialog = wx_classes.wxDialog.Create(parent, wx.ID_ANY, "<title>", -1, -1, -1, -1,
    //     wx.DEFAULT_DIALOG_STYLE)
    // The kwxLuaJIT module table is `wx_classes` (kwxffi_idiomatic_gen.lua:502) and its factory is
    // the per-class `Create` (wxdialog_gen.lua:22).
    code.Str("local ")
        .Str(GetLuaJITFormVar(code.node()))
        .Str(" = wx_classes.")
        .Str(code.node()->get_DeclName())
        .Str(".Create(parent");
    code.Comma().Str(GetLuaJITIdExpression(code.node())).Comma();
    if (code.HasValue(prop_title))
    {
        code.QuotedString(prop_title);
    }
    else
    {
        code.Str("\"\"");
    }
    GenLuaJITWindowPosSizeStyleArgs(code, "wx.DEFAULT_DIALOG_STYLE");
    code.EndFunction();
}

static void ConstructionCodeTypeScript(Code& code)
{
    const LanguageTraits& traits = code.get_traits();
    Node* node = code.node();
    const std::string form_var = GetTypeScriptFormVar(node);

    // createWxDialog(parent, id, titlePtr, x, y, width, height, style) -- the title is a
    // wxString pointer and the factory returns a nullable wrapper, asserted non-null with '!'.
    code.Str("const ").Str(form_var).Str(" = createWxDialog(").Str("parent").Str(", ");

    if (code.HasValue(prop_id))
    {
        code.Add(prop_id);
    }
    else
    {
        code.Add("wxID_ANY");
    }
    code.Str(", createWxString(").QuotedString(prop_title).Str(").ptr");

    code.Str(", -1, -1");

    const wxSize dialog_size = node->as_wxSize(prop_size);
    if (dialog_size == wxDefaultSize)
    {
        code.Str(", -1, -1");
    }
    else
    {
        code.Comma().itoa(dialog_size.x).Comma().itoa(dialog_size.y);
    }
    code.Comma();

    if (code.HasValue(prop_style))
    {
        code.Add(prop_style);
    }
    else
    {
        code.Add("wxDEFAULT_DIALOG_STYLE");
    }

    code.Str(")!").Str(traits.stmt_end);
}

static void ConstructionCodeRust(Code& code)
{
    // let dialog = Dialog::new_full(&NO_PARENT, constants::ID_ANY(), "Main Test Dialog",
    //     wx::support::Rect::default(), constants::DEFAULT_DIALOG_STYLE());
    // The kwxRust builder takes `&impl WxWindow`; the form is parentless, so NO_PARENT stands
    // in for the raw handle. `new_full` (GenRustFormCtor) always supplies the style, because
    // the short builder hardcodes style 0 and produces a caption-less dialog.
    GenRustFormCtor(code, "Dialog", "DEFAULT_DIALOG_STYLE");
}

// This is only used for Mockup Preview and XrcCompare -- it is not used by the Mockup panel
wxObject* DialogFormGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxPanel(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                               DlgSize(node, prop_size), GetStyleInt(node));

    if (node->HasValue(prop_extra_style))
    {
        int ex_style = 0;
        // Can't use multiview because get_ConstantAsInt() searches an unordered_map which requires
        // a std::string to pass to it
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

bool DialogFormGenerator::ConstructionCode(Code& code)
{
    ASSERT_MSG(!code.node()->as_string(prop_size).contains("d", wxue::CASE::either),
               "Dialog units should not be used for wxDialog")

    const LanguageTraits& traits = code.get_traits();

    if (traits.is_cpp_family())
    {
        ConstructionCodeCpp(code);
    }
    else if (traits.is_binding_family())
    {
        if (code.get_language() == GenLang::python)
        {
            ConstructionCodePython(code);
        }
        else if (code.get_language() == GenLang::ruby)
        {
            ConstructionCodeRuby(code);
        }
        else
        {
            code.AddComment("Unsupported wxBinding language", true);
        }
    }
    else if (traits.is_ffi_family())
    {
        switch (code.get_language())
        {
            case GenLang::fortran:
                ConstructionCodeFortran(code);
                break;
            case GenLang::go:
                ConstructionCodeGo(code);
                break;
            case GenLang::julia:
                ConstructionCodeJulia(code);
                break;
            case GenLang::luajit:
                ConstructionCodeLuaJIT(code);
                break;
            case GenLang::typescript:
                ConstructionCodeTypeScript(code);
                break;
            case GenLang::rust:
                ConstructionCodeRust(code);
                break;
            default:
                code.AddComment("Unsupported FFI language", true);
                break;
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

bool DialogFormGenerator::SettingsCode(Code& code)
{
    if (code.is_fortran() && !code.node()->is_PropValue(prop_variant, "normal"))
    {
        // kwxFortran: a void member is a subroutine: `call
        // wx_window_set_window_variant(form_window, wxWINDOW_VARIANT_SMALL())`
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
    else if (code.is_julia() && !code.node()->is_PropValue(prop_variant, "normal"))
    {
        // kwxJulia is receiver-first and void member calls carry the `!` suffix
        // (wxwindow_gen.jl:125 `set_window_variant!(obj, variant)`).
        code.Eol(eol_if_empty)
            .Str("set_window_variant!(")
            .Str(GetJuliaFormVar(code.node()))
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
    else if (!code.node()->is_PropValue(prop_variant, "normal"))
    {
        code.Eol(eol_if_empty).FormFunction("SetWindowVariant(");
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

    if (code.is_python())
    {
        if (isScalingEnabled(code.node(), prop_pos) || isScalingEnabled(code.node(), prop_size))
        {
            code.AddComment("Scaling of pos and size are handled after the dialog")
                .AddComment("has been created and controls added.");
        }
        code.Eol(eol_if_needed) += "if not self.Create(parent, id, title, pos, size, style, name):";
        code.Eol().Tab().Str("return");
    }
    else if (code.is_ruby())
    {
        if (isScalingEnabled(code.node(), prop_pos) || isScalingEnabled(code.node(), prop_size))
        {
            code.AddComment("Scaling of pos and size are handled after the dialog")
                .AddComment("has been created and controls added.");
        }
        code.Eol(eol_if_needed).Str("super(parent, id, title, pos, size, style");
        if (code.HasValue(prop_window_name))
        {
            code.Comma().Str("name");
        }
        code.Str(")\n");
    }

    if (code.HasValue(prop_extra_style))
    {
        // C++ calls wxDialog::Create(), which means SetExtraStyle() needs to be set *before* that
        // call. Python and Ruby need to set it after the wxDialog is created.
        if (code.is_python() || code.is_ruby())
        {
            code.Eol(eol_if_needed).FormFunction("SetExtraStyle(");
            code.FormFunction("GetExtraStyle()").Str(" | ").Add(prop_extra_style);
            code.EndFunction();
        }
    }
    code.Eol(eol_if_needed).GenFontColourSettings();

    return true;
}

bool DialogFormGenerator::AfterChildrenCode(Code& code)
{
    Node* form = code.node();
    Node* child_node = form;
    ASSERT_MSG(form->get_ChildCount(), "Trying to generate code for a dialog with no children.")
    if (!form->get_ChildCount())
    {
        return false;  // empty dialog, so nothing to do
    }
    ASSERT_MSG(form->get_Child(0)->is_Sizer(), "Expected first child of a dialog to be a sizer.");
    if (!form->get_Child(0)->is_Sizer())
    {
        return false;
    }
    child_node = form->get_Child(0);

    if (code.is_typescript())
    {
        // kwxTypeScript attaches the dialog's first sizer with Window.SetSizer(sizer, deleteOld).
        // The wrapper has no SetSizerAndFit, and the dialog's own size is already spelled in the
        // ctor, so no separate size handling is needed.
        code.Eol(eol_if_needed)
            .Str(GetTypeScriptFormVar(form))
            .Str(".SetSizer(")
            .NodeName(child_node)
            .Str(".ptr, true")
            .EndFunction();

        const wxue::string& ts_center = form->as_string(prop_center);
        if (!ts_center.empty() && !ts_center.is_sameas("no"))
        {
            code.Eol(eol_if_needed).Str(GetTypeScriptFormVar(form)).Str(".Center(");
            code.AddConstant(ts_center).EndFunction();
        }
        return true;
    }

    if (code.is_go())
    {
        // kwxGO: attach the dialog's first sizer with Window.SetSizer(sizer, deleteOld). The
        // wrapper has no SetSizerAndFit, and the dialog's own size is already spelled in the ctor.
        code.Eol(eol_if_needed)
            .Str(GetGoFormReceiver(form))
            .Str(".SetSizer(")
            .NodeName(child_node)
            .Str(".Ptr(), true")
            .EndFunction();

        const wxue::string& go_center = form->as_string(prop_center);
        if (!go_center.empty() && !go_center.is_sameas("no"))
        {
            code.Eol(eol_if_needed)
                .Str(GetGoFormReceiver(form))
                .Str(".Center(")
                .AddConstant(go_center)
                .EndFunction();
        }
        return true;
    }

    if (code.is_rust())
    {
        // kwxRust: attach the dialog's first sizer with Window::set_sizer(&sizer, delete_old)
        // (window.rs:1548). The wrapper has no set_sizer_and_fit, and the dialog's own size is
        // already spelled in the ctor.
        code.Eol(eol_if_needed)
            .Str(GetRustFormVar(form))
            .Str(".set_sizer(&")
            .NodeName(child_node)
            .Str(", true)")
            .Str(code.get_traits().stmt_end);

        const wxue::string& rust_center = form->as_string(prop_center);
        if (!rust_center.empty() && !rust_center.is_sameas("no"))
        {
            code.Eol(eol_if_needed)
                .Str(GetRustFormVar(form))
                .Str(".center(")
                .Str(GetRustFlagExpression(form, rust_center))
                .Str(")")
                .Str(code.get_traits().stmt_end);
        }
        return true;
    }

    if (code.is_julia())
    {
        // kwxJulia: attach the dialog's first sizer with set_sizer!(obj, sizer, deleteOld)
        // (wxwindow_gen.jl:1637). The wrapper has no set_sizer_and_fit!, and the dialog's own size
        // is already spelled in the ctor.
        code.Eol(eol_if_needed)
            .Str("set_sizer!(")
            .Str(GetJuliaFormVar(form))
            .Comma()
            .NodeName(child_node)
            .Str(", true")
            .EndFunction();

        const wxue::string& julia_center = form->as_string(prop_center);
        if (!julia_center.empty() && !julia_center.is_sameas("no"))
        {
            code.Eol(eol_if_needed)
                .Str("center!(")
                .Str(GetJuliaFormVar(form))
                .Comma()
                .Str(GetJuliaFlagExpression(form, julia_center))
                .EndFunction();
        }
        return true;
    }

    if (code.is_luajit())
    {
        // kwxLuaJIT attaches the dialog's first sizer with Window:SetSizer(sizer, deleteOld)
        // (wxwindow_gen.lua:1207). The wrapper has no SetSizerAndFit shorthand here, so the two
        // calls are spelled out; the dialog's own size is already in the ctor.
        code.Eol(eol_if_needed)
            .Str(GetLuaJITFormVar(form))
            .Function("SetSizer(")
            .NodeName(child_node)
            .Str(", true")
            .EndFunction();

        const wxue::string& lua_center = form->as_string(prop_center);
        if (!lua_center.empty() && !lua_center.is_sameas("no"))
        {
            code.Eol(eol_if_needed)
                .Str(GetLuaJITFormVar(form))
                .Function("Center(")
                .Str(GetLuaJITFlagExpression(form, lua_center))
                .EndFunction();
        }
        return true;
    }

    if (code.is_fortran())
    {
        // kwxFortran: attach the dialog's first sizer with
        // `call wx_window_set_sizer(form_window, sizer, .true.)` (wx_window.f90:2348). The wrapper
        // has no set_sizer_and_fit, and the dialog's own size is already spelled in the ctor.
        code.Eol(eol_if_needed)
            .Str("call wx_window_set_sizer(")
            .Str(GetFortranFormVar(form))
            .Comma()
            .NodeName(child_node)
            .Str(", .true.")
            .EndFunction();

        const wxue::string& fortran_center = form->as_string(prop_center);
        if (!fortran_center.empty() && !fortran_center.is_sameas("no"))
        {
            code.Eol(eol_if_needed)
                .Str("call wx_window_center(")
                .Str(GetFortranFormVar(form))
                .Comma()
                .Str(GetFortranFlagExpression(code, fortran_center))
                .EndFunction();
        }
        return true;
    }

    const wxSize min_size = form->as_wxSize(prop_minimum_size);
    const wxSize max_size = form->as_wxSize(prop_maximum_size);

    const bool is_scaling_enabled =
        isScalingEnabled(code.node(), prop_pos) || isScalingEnabled(code.node(), prop_size);

    if (min_size == wxDefaultSize && max_size == wxDefaultSize &&
        form->as_wxSize(prop_size) == wxDefaultSize && !is_scaling_enabled)
    {
        // If is_scaling_enabled == false, then neither pos or size have high dpi scaling enabled
        code.Eol(eol_if_needed).FormFunction("SetSizerAndFit(").NodeName(child_node).EndFunction();
    }
    else
    {
        if (min_size != wxDefaultSize)
        {
            code.Eol(eol_if_needed)
                .FormFunction("SetMinSize(")
                .WxSize(prop_minimum_size, code::force_scaling)
                .EndFunction();
        }
        if (max_size != wxDefaultSize)
        {
            code.Eol(eol_if_needed)
                .FormFunction("SetMaxSize(")
                .WxSize(prop_maximum_size, code::force_scaling)
                .EndFunction();
        }

        if (code.is_cpp())
        {
            // For C++ the dialog's Create() method is what gets exposed which allows the dev to
            // specify default values for either pos or size when the class in instantiated. If the
            // dev uses 2-step initialization, then the code that creates the dialog may have
            // overridden either pos or size. It they did, then we need to scale those values here.

            code.Eol(eol_if_needed)
                .BeginConditional()
                .Str("pos != ")
                .Add("wxDefaultPosition")
                .EndConditional()
                .OpenBrace(true);
            code.AddComment("Now that the dialog is created, set the scaled position");
            code.FormFunction("SetPosition(")
                .FormFunction("FromDIP(pos)")
                .EndFunction()
                .CloseBrace(true);

            // The default will be size == wxDefaultSize, in which case all we need to do is call
            // SetSizerAndFit(child_node)
            code.Eol()
                .BeginConditional()
                .Str("size == ")
                .Add("wxDefaultSize")
                .EndConditional()
                .OpenBrace(true);
            code.AddComment("If default size let the sizer set the dialog's size");
            code.AddComment("so that it is large enough to fit it's child controls.");
            code.Eol(eol_if_needed)
                .FormFunction("SetSizerAndFit(")
                .NodeName(child_node)
                .EndFunction()
                .CloseBrace(true, false);

            // If size != wxDefaultSize, it's more complicated because either the width or the
            // height might still be set to wxDefaultCoord. In that case, we need to call Fit() to
            // calculate the missing dimension

            code.Eol().Str("else").AddIfPython(":").OpenBrace(true);
            code.FormFunction("SetSizer(").NodeName(child_node).EndFunction();

            code.Eol().BeginConditional().Str("size.x == ").Add("wxDefaultCoord");
            code.AddConditionalOr().Str("size.y == ").Add("wxDefaultCoord");
            code.EndConditional().OpenBrace(true);
            code.AddComment("Use the sizer to calculate the missing dimension");
            code.FormFunction("Fit(").EndFunction();
            code.CloseBrace(true);
            code.Eol().FormFunction("SetSize(");
            code.FormFunction("FromDIP(size)").EndFunction();
            code.Eol().FormFunction("Layout(").EndFunction();
            code.CloseBrace(true);
        }
        else
        {
            // For Python and Ruby, any scaling is handled by the code that instantiates the
            // dialog, so all we need is SetSizerAndFit().
            code.Eol(eol_if_needed)
                .FormFunction("SetSizerAndFit(")
                .NodeName(child_node)
                .EndFunction();
        }
    }

    bool is_focus_set = false;
    auto SetChildFocus = [&](Node* child, auto&& SetChildFocus) -> void
    {
        if (child->HasProp(prop_focus) && child->as_bool(prop_focus))
        {
            code.Eol().NodeName(child).Function("SetFocus(").EndFunction();
            is_focus_set = true;
            return;
        }
        if (child->get_ChildCount())
        {
            for (auto& iter: child->get_ChildNodePtrs())
            {
                SetChildFocus(iter.get(), SetChildFocus);
                if (is_focus_set)
                {
                    return;
                }
            }
        }
    };

    for (auto& iter: form->get_ChildNodePtrs())
    {
        SetChildFocus(iter.get(), SetChildFocus);
        if (is_focus_set)
        {
            code.Eol();
            break;
        }
    }

    const wxue::string& center = form->as_string(prop_center);
    if (!center.empty() && !center.is_sameas("no"))
    {
        code.Eol().FormFunction("Centre(").Add(center).EndFunction();
    }

    return true;
}

bool DialogFormGenerator::HeaderCode(Code& code)
{
    const Node* node = code.node();
    code.NodeName() += "() {}";
    code.Eol().NodeName() += "(wxWindow *parent";
    code.Comma().Str("wxWindowID id = ").as_string(prop_id);
    code.Comma().Str("const wxString& title = ").QuotedString(prop_title);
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

    code.Comma().Eol().Tab().Str("long style = ");
    if (node->HasValue(prop_style))
    {
        code.as_string(prop_style);
    }
    else
    {
        code.Str("wxDEFAULT_DIALOG_STYLE");
    }

    code.Comma().Str("const wxString &name = ");
    if (node->HasValue(prop_window_name))
    {
        code.QuotedString(prop_window_name);
    }
    else
    {
        code.Str("wxDialogNameStr");
    }

    code.Str(")")
        .Eol()
        .OpenBrace()
        .Str("Create(parent, id, title, pos, size, style, name);")
        .CloseBrace();

    code.Eol().Str("bool Create(wxWindow *parent");
    code.Comma().Str("wxWindowID id = ").as_string(prop_id);
    code.Comma().Str("const wxString& title = ").QuotedString(prop_title);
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

    code.Comma().Eol().Tab().Str("long style = ");
    if (node->HasValue(prop_style))
    {
        code.Style();
    }
    else
    {
        code.Str("wxDEFAULT_DIALOG_STYLE");
    }

    code.Comma().Str("const wxString &name = ");
    if (node->HasValue(prop_window_name))
    {
        code.QuotedString(prop_window_name);
    }
    else
    {
        code.Str("wxDialogNameStr");
    }

    // Extra eols at end to force space before "Protected:" section
    code.EndFunction().Eol().Eol();

    return true;
}

bool DialogFormGenerator::BaseClassNameCode(Code& code)
{
    if (code.HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += "wxDialog";
    }

    return true;
}

// ConstructionCode() (TypeScript) reads title/id/size/style; SettingsCode() turns a non-normal
// variant into SetWindowVariant(); AfterChildrenCode() turns center into Centre(). The C++-only
// extra_style is deliberately absent -- the kwx languages do not emit SetExtraStyle() for a
// form -- so a set extra_style is reported.
auto DialogFormGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_title,
        prop_id,
        prop_size,
        prop_style,
        prop_variant,
        prop_center,
    });
    return handled;
}

bool DialogFormGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/dialog.h>", set_src, set_hdr);
    return true;
}

int DialogFormGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    // We use item so that the macros in base_generator.h work, and the code looks the same
    // as other widget XRC generatorsl
    pugi::xml_node item = object;
    GenXrcObjectAttributes(node, item, "wxDialog");

    if (!node->is_PropValue(prop_variant, "normal"))
    {
        ADD_ITEM_PROP(prop_variant, "variant")
    }
    ADD_ITEM_PROP(prop_title, "title")

    if (node->HasValue(prop_style))
    {
        if ((xrc_flags & xrc::add_comments) &&
            node->as_string(prop_style).contains("wxWANTS_CHARS"))
        {
            item.append_child(pugi::node_comment)
                .set_value("The wxWANTS_CHARS style will be ignored when the XRC is loaded.");
        }
        if (!node->HasValue(prop_extra_style))
        {
            item.append_child("style").text().set(node->as_string(prop_style));
        }
        else
        {
            wxue::string all_styles = node->as_string(prop_style);
            all_styles << '|' << node->as_string(prop_extra_style);
            item.append_child("style").text().set(all_styles);
        }
    }

    if (node->HasValue(prop_pos))
    {
        item.append_child("pos").text().set(node->as_string(prop_pos));
    }
    if (node->HasValue(prop_size))
    {
        item.append_child("size").text().set(node->as_string(prop_size));
    }

    if (node->HasValue(prop_center))
    {
        if (node->as_string(prop_center).is_sameas("wxVERTICAL") ||
            node->as_string(prop_center).is_sameas("wxHORIZONTAL"))
        {
            if (xrc_flags & xrc::add_comments)
            {
                item.append_child(pugi::node_comment)
                    .set_value((wxue::string(node->as_string(prop_center))
                                << " cannot be be set in the XRC file."));
            }
            item.append_child("centered").text().set(1);
        }
        else
        {
            item.append_child("centered")
                .text()
                .set(node->as_string(prop_center).is_sameas("no") ? 0 : 1);
        }
    }

    if (node->HasValue(prop_icon))
    {
        wxue::StringVector parts(node->as_string(prop_icon), ';', wxue::TRIM::both);
        ASSERT(parts.size() > 1)
        if (parts[IndexType].is_sameas("Art"))
        {
            wxue::StringVector art_parts(parts[IndexArtID], '|');
            ASSERT(art_parts.size() > 1)
            if (art_parts.size() > 1)
            {
                pugi::xml_node icon = item.append_child("icon");
                icon.append_attribute("stock_id").set_value(art_parts[0]);
                icon.append_attribute("stock_client").set_value(art_parts[1]);
            }
        }
        else
        {
            item.append_child("icon").text().set(parts[IndexImage]);
        }
    }

    if (xrc_flags & xrc::add_comments)
    {
        if (node->as_bool(prop_persist))
        {
            item.append_child(pugi::node_comment)
                .set_value(" persist is not supported in the XRC file. ");
        }

        GenXrcComments(node, item);
    }

    return xrc_updated;
}

void DialogFormGenerator::RequiredHandlers(Node* node, std::set<std::string>& handlers)
{
    handlers.emplace("wxDialogXmlHandler");
    if (node->HasValue(prop_icon))
    {
        handlers.emplace("wxIconXmlHandler");
        handlers.emplace("wxBitmapXmlHandler");
    }
}
