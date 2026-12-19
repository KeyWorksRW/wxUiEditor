/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxDocParent common generator functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2025-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/propgrid/propgrid.h>  // wxPropertyGrid

#include "gen_frame_common.h"

#include "code.h"        // Code -- Helper class for generating code
#include "ffi_names.h"   // GetGoFormReceiver, NodeVarName, GetFfiFormInfo
#include "gen_common.h"  // GeneratorLibrary -- Generator classes
#include "utils.h"       // Utility functions that work with properties

using namespace FrameCommon;

static void ConstructionCodeCpp(Code& code, FrameType frame_type)
{
    code.Str("bool ").as_string(prop_class_name).Str("::Create(");

    // Note that with the exception of wxAui, all the MDI type windows require a wxFrame as the
    // parent, not a wxWindow.
    if (frame_type == FrameType::frame_sdi_doc || frame_type == FrameType::frame_mdi_doc)
    {
        code.Str("wxDocManager* manager, wxFrame* parent").Comma();
    }
    else if (frame_type == FrameType::frame_sdi_child || frame_type == FrameType::frame_mdi_child)
    {
        code.Str("wxDocManager* manager, wxView* view, wxFrame* parent").Comma();
    }
    else
    {
        code.Str("wxWindow* parent").Comma();
    }
    code += "wxWindowID id, const wxString& title,\n\tconst wxPoint& pos, const wxSize& size, "
            "long style, const wxString &name)";
    code.OpenBrace();

    if (code.HasValue(prop_extra_style))
    {
        code.Eol(eol_if_needed)
            .FormFunction("SetExtraStyle(GetExtraStyle() | ")
            .Add(prop_extra_style);
        code.EndFunction();
    }
}

static void ConstructionCodePython(Code& code, FrameType frame_type)
{
    // https://docs.wxpython.org/wx.lib.docview.DocMDIParentFrame.html
    // https://docs.wxpython.org/wx.lib.docview.DocParentFrame.html
    code.Add("class ").NodeName();
    if (frame_type == FrameType::frame_aui)
    {
        code.Str("wx.aui.AuiMDIParentFrame):\n");
    }
    else
    {
        code.Str("(wx.Frame):\n");
    }
    code.Eol().Tab().Add("def __init__(self, ");
    if (frame_type == FrameType::frame_sdi_doc || frame_type == FrameType::frame_mdi_doc)
    {
        code.Str("manager").Comma();
    }
    else if (frame_type == FrameType::frame_sdi_child || frame_type == FrameType::frame_mdi_child)
    {
        code.Str("manager, view").Comma();
    }
    code.Str("parent, id=").as_string(prop_id);
    code.Indent(3);
    code.Comma().Str("title=").QuotedString(prop_title).Comma().Add("pos=").Pos(prop_pos);
    code.Comma().Add("size=").WxSize(prop_size, code::no_scaling);
    code.Comma().CheckLineLength(sizeof("style=") + code.node()->as_string(prop_style).size() + 4);
    code.Add("style=").Style().Comma();
    const size_t name_len = code.HasValue(prop_window_name) ?
                                code.node()->as_string(prop_window_name).size() :
                                sizeof("wx.FrameNameStr");
    code.CheckLineLength(sizeof("name=") + name_len + 4);
    code.Str("name=");
    if (code.HasValue(prop_window_name))
    {
        code.QuotedString(prop_window_name);
    }
    else
    {
        code.Str("wx.FrameNameStr");
    }
    code.Str("):");
    code.Unindent();
    code.Eol() += "wx.Frame.__init__(self)";
}

static void ConstructionCodeRuby(Code& code, FrameType frame_type)
{
    if (frame_type == FrameType::frame_sdi_doc)
    {
        code.AddComment("wxDocParentFrame is not currently supported in wxRuby3. Generating a "
                        "wxFrame instead.",
                        true);
    }
    else if (frame_type == FrameType::frame_mdi_doc)
    {
        code.AddComment("wxDocMDIParentFrame is not currently supported in wxRuby3. Generating "
                        "a wxFrame instead.",
                        true);
    }
    code.Add("class ").NodeName();
    if (frame_type == FrameType::frame_aui)
    {
        code.Str(" < Wx::AUI::AuiMDIParentFrame").Eol();
    }
    else
    {
        code.Str(" < Wx::Frame").Eol();
    }
    code.AddPublicRubyMembers();
    code.Eol(eol_if_needed).Tab().Str("def initialize(parent");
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
    code.Comma().CheckLineLength(sizeof("pos = Wx::DEFAULT_POSITION")).Str("pos = ").Pos(prop_pos);
    code.Comma()
        .CheckLineLength(sizeof("size = Wx::DEFAULT_SIZE"))
        .Str("size = ")
        .WxSize(prop_size);
    code.Comma().CheckLineLength(sizeof("style = Wx::DEFAULT_FRAME_STYLE")).Str("style = ").Style();
    if (code.HasValue(prop_window_name))
    {
        code.Comma().CheckLineLength(sizeof("name = ") +
                                     code.node()->as_string(prop_window_name).size() + 2);
        code.Str("name = ").QuotedString(prop_window_name);
    }

    code.EndFunction();
    code.Unindent();
    if (size_t indent_pos = code.GetCode().find("parent"); wxue::is_found(indent_pos))
    {
        indent_pos -= code.GetCode().rfind("\n", indent_pos);
        const std::string spaces(indent_pos, ' ');
        code.GetCode().Replace("\t\t\t\t", spaces, true);
    }
}

static void ConstructionCodeFortran(Code& code, FrameType /* frame_type */)
{
    // form_window = wx_frame_create(parent_window, wxID_ANY(), "<title>", -1, -1, -1, -1,
    //     wxDEFAULT_FRAME_STYLE())
    // The kwxFortran factory takes the parent wrapper, the id, the title and the four
    // position/size integers, then the style (wx_frame.f90:204). The generated entry already
    // declared `form_window` and assigned `parent_window%ptr = parent`.
    code.Str(GetFortranFormVar(code.node())).Str(" = wx_frame_create(").Str("parent_window");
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
    GenFortranWindowPosSizeStyleArgs(code, "wxDEFAULT_FRAME_STYLE()");
    code.EndFunction();
}

static void ConstructionCodeGo(Code& code, FrameType /* frame_type */)
{
    // state.frame = wx.NewFrame(parent, wx.ID_ANY, "<title>", -1, -1, -1, -1, style)
    code.Str(GetGoFormReceiver(code.node())).Str(" = wx.NewFrame(parent");
    GenGoWindowIdArg(code);
    code.Comma().QuotedString(prop_title);
    GenGoWindowPosSizeStyleArgs(code, "wxDEFAULT_FRAME_STYLE");
    code.EndFunction();
}

static void ConstructionCodeJulia(Code& code, FrameType /* frame_type */)
{
    // frame = wxFrame(parent, KwxFFI.ID_ANY(), "<title>", -1, -1, -1, -1,
    // KwxFFI.DEFAULT_FRAME_STYLE()) The kwxJulia factory takes the parent wrapper, the id, the
    // title and the four position/size integers, then the style as a single integer
    // (wxframe_gen.jl:3).
    code.Str(GetJuliaFormVar(code.node()))
        .Str(" = wxFrame(")
        .Str("parent")
        .Comma()
        .Str(GetJuliaIdExpression(code.node()))
        .Comma()
        .QuotedString(prop_title);
    GenJuliaWindowPosSizeStyleArgs(code, "KwxFFI.DEFAULT_FRAME_STYLE()");
    code.EndFunction();
}

static void ConstructionCodeLuaJIT(Code& code, FrameType /* frame_type */)
{
    // local frame = wx_classes.wxFrame.Create(parent, wx.ID_ANY, "<title>", -1, -1, -1, -1,
    //     wx.DEFAULT_FRAME_STYLE)
    // The kwxLuaJIT module table is `wx_classes` (kwxffi_idiomatic_gen.lua:176) and its factory is
    // the per-class `Create` (wxframe_gen.lua:22). It takes the parent wrapper, the id, the title
    // and the four position/size integers, then the style.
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
    GenLuaJITWindowPosSizeStyleArgs(code, "wx.DEFAULT_FRAME_STYLE");
    code.EndFunction();
}

static void ConstructionCodeTypeScript(Code& code, FrameType /* frame_type */)
{
    const LanguageTraits& traits = code.get_traits();
    Node* node = code.node();
    const std::string form_var = GetTypeScriptFormVar(node);

    // kwxTypeScript factories take the title as a wxString pointer and the position and size as
    // four separate integers. The factory returns a nullable wrapper, so the result is asserted
    // non-null with '!'.
    code.Str("const ").Str(form_var).Str(" = createWxFrame(").Str("parent").Str(", ");
    if (code.HasValue(prop_id))
    {
        code.Add(prop_id);
    }
    else
    {
        code.Add("wxID_ANY");
    }
    code.Str(", createWxString(").QuotedString(prop_title).Str(").ptr");

    // Position: -1, -1 signals default position to the wrapper factory.
    code.Str(", -1, -1");

    // Size: the frame's own size (the minimum_size is applied later by SettingsCode()).
    const wxSize frame_size = node->as_wxSize(prop_size);
    if (frame_size == wxDefaultSize)
    {
        code.Str(", -1, -1");
    }
    else
    {
        code.Comma().itoa(frame_size.x).Comma().itoa(frame_size.y);
    }

    code.Comma();
    if (code.HasValue(prop_style))
    {
        code.Add(prop_style);
    }
    else
    {
        code.Add("wxDEFAULT_FRAME_STYLE");
    }

    code.Str(")!").Str(traits.stmt_end);
}

static void ConstructionCodeRust(Code& code, FrameType /* frame_type */)
{
    // let frame = Frame::new_full(&NO_PARENT, constants::ID_ANY(), "title",
    //     wx::support::Rect::default(), constants::DEFAULT_FRAME_STYLE());
    // The kwxRust builder takes `&impl WxWindow`; the form is parentless, so the NO_PARENT
    // sentinel stands in for the raw handle. `new_full` (GenRustFormCtor) always supplies the
    // style, because the short builder hardcodes style 0 and produces a caption-less frame.
    GenRustFormCtor(code, "Frame", "DEFAULT_FRAME_STYLE");
}

bool FrameCommon::ConstructionCode(Code& code, FrameType frame_type)
{
    const LanguageTraits& traits = code.get_traits();

    if (traits.is_cpp_family())
    {
        ConstructionCodeCpp(code, frame_type);
    }
    else if (traits.is_binding_family())
    {
        if (code.get_language() == GenLang::python)
        {
            ConstructionCodePython(code, frame_type);
        }
        else if (code.get_language() == GenLang::ruby)
        {
            ConstructionCodeRuby(code, frame_type);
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
                ConstructionCodeFortran(code, frame_type);
                break;
            case GenLang::go:
                ConstructionCodeGo(code, frame_type);
                break;
            case GenLang::julia:
                ConstructionCodeJulia(code, frame_type);
                break;
            case GenLang::luajit:
                ConstructionCodeLuaJIT(code, frame_type);
                break;
            case GenLang::typescript:
                ConstructionCodeTypeScript(code, frame_type);
                break;
            case GenLang::rust:
                ConstructionCodeRust(code, frame_type);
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

bool FrameCommon::SettingsCode(Code& code, FrameType frame_type)
{
    // TypeScript has no unqualified SetWindowVariant() call -- the form field carries it.
    if (!code.is_typescript() && code.is_fortran() &&
        !code.node()->is_PropValue(prop_variant, "normal"))
    {
        // kwxFortran is receiver-first and a void member is a subroutine: `call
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
    else if (!code.is_typescript() && code.is_julia() &&
             !code.node()->is_PropValue(prop_variant, "normal"))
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
    else if (!code.is_typescript() && !code.node()->is_PropValue(prop_variant, "normal"))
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

    if (code.is_cpp())
    {
        if (const std::string icon_code = GenerateIconCode(code.node()->as_string(prop_icon));
            !icon_code.empty())
        {
            code += icon_code;
            code.Eol();
        }
    }
    else
    {
        // TODO: [Randalphwa - 12-31-2022] Add Python and Ruby code for setting icon
    }

    if (isScalingEnabled(code.node(), prop_pos) || isScalingEnabled(code.node(), prop_size))
    {
        code.AddComment("Don't scale pos and size until after the window has been created.");
    }

    if (code.get_traits().is_cpp_family())
    {
        code.Eol(eol_if_needed) += "if (!";
        if (code.node()->HasValue(prop_subclass))
        {
            code.as_string(prop_subclass);
        }
        else
        {
            code.Class(code.node()->get_DeclName());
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
        if (frame_type == FrameType::frame_sdi_doc || frame_type == FrameType::frame_mdi_doc)
        {
            code.Str("manager").Comma();
        }
        else if (frame_type == FrameType::frame_sdi_child ||
                 frame_type == FrameType::frame_mdi_child)
        {
            code.Str("manager, view").Comma();
        }
        code += "parent, id, title, pos, size, style, name))";
        code.Eol().OpenBrace().Str("return false;").CloseBrace().Eol(eol_always);
    }
    else if (code.get_language() == GenLang::python)
    {
        code.Eol(eol_if_needed)
            .Str("if not self.Create(parent, id, title, pos, size, style, name):");
        code.Eol().Tab().Str("return\n");
    }
    else if (code.get_language() == GenLang::ruby)
    {
        code.Eol(eol_if_needed).Str("super(parent, id, title, pos, size, style");
        if (code.HasValue(prop_window_name))
        {
            code.Comma().Str("name");
        }
        code.Str(")\n");
    }

    // TypeScript skips the Create()/super() call entirely: the kwxFFI factory has already
    // created the window, so execution continues with the size handling below.
    if (code.get_traits().is_cpp_family() &&
        (isScalingEnabled(code.node(), prop_pos, code.get_language()) ||
         isScalingEnabled(code.node(), prop_size, code.get_language())))
    {
        code.Eol(eol_if_needed).BeginConditional();
        code.Str("pos != ").AddConstant("wxDefaultPosition").AddConditionalOr();
        code.Str("size != ").AddConstant("wxDefaultSize").EndConditional().OpenBrace(true);
        code.FormFunction("SetSize(");
        code.FormFunction("FromDIP(pos).x").Comma().FormFunction("FromDIP(pos).y").Comma().Eol();
        code.FormFunction("FromDIP(size).x").Comma().FormFunction("FromDIP(size).y").Comma();
        code.Add("wxSIZE_USE_EXISTING").EndFunction();
        code.CloseBrace(true);
    }

    const Node* frame = code.node();
    const wxSize min_size = frame->as_wxSize(prop_minimum_size);
    const wxSize max_size = frame->as_wxSize(prop_maximum_size);
    // TypeScript and Go set the form's own min/max size here: Code::GenMinMaxSize() skips a form
    // (allow_minmax is false), so this is the only place the two-integer wrapper call is emitted
    // for the form.
    if (min_size != wxDefaultSize)
    {
        if (code.is_typescript())
        {
            // kwxFFI signature: SetMinSize(width: number, height: number)
            code.Eol()
                .Str(GetTypeScriptFormVar(code.node()))
                .Str(".SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        else if (code.is_go())
        {
            // kwxGO signature: SetMinSize(width int, height int) on the form wrapper.
            code.Eol()
                .Str(GetGoFormReceiver(code.node()))
                .Str(".SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        else if (code.is_rust())
        {
            // kwxRust signature: set_min_size(size: wx::support::Size).
            code.Eol()
                .Str(GetRustFormVar(code.node()))
                .Str(".set_min_size(wx::support::Size { width: ")
                .itoa(min_size.x)
                .Str(", height: ")
                .itoa(min_size.y)
                .Str(" })")
                .Str(code.get_traits().stmt_end);
        }
        else if (code.is_julia())
        {
            // kwxJulia signature: set_min_size!(obj, width, height) (wxtoplevelwindow_gen.jl:141).
            code.Eol()
                .Str("set_min_size!(")
                .Str(GetJuliaFormVar(code.node()))
                .Comma()
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        else if (code.is_fortran())
        {
            // kwxFortran: call wx_top_level_window_set_min_size(form_window, width, height)
            // (wx_top_level_window.f90:229). A frame is a wxTopLevelWindow, so that is the wrapper
            // the corpus uses for a form's own minimum size.
            code.Eol()
                .Str("call wx_top_level_window_set_min_size(")
                .Str(GetFortranFormVar(code.node()))
                .Comma()
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        else if (code.is_luajit())
        {
            // kwxLuaJIT: Window:SetMinSize(width, height) on the form wrapper
            // (wxtoplevelwindow_gen.lua:121).
            code.Eol()
                .Str(GetLuaJITFormVar(code.node()))
                .Function("SetMinSize(")
                .itoa(min_size.x)
                .Comma()
                .itoa(min_size.y)
                .EndFunction();
        }
        else
        {
            code.Eol()
                .FormFunction("SetMinSize(")
                .WxSize(prop_minimum_size, code::force_scaling)
                .EndFunction();
        }
    }
    if (max_size != wxDefaultSize)
    {
        if (code.is_typescript())
        {
            code.Eol()
                .Str(GetTypeScriptFormVar(code.node()))
                .Str(".SetMaxSize(")
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        else if (code.is_go())
        {
            code.Eol()
                .Str(GetGoFormReceiver(code.node()))
                .Str(".SetMaxSize(")
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        else if (code.is_rust())
        {
            code.Eol()
                .Str(GetRustFormVar(code.node()))
                .Str(".set_max_size(wx::support::Size { width: ")
                .itoa(max_size.x)
                .Str(", height: ")
                .itoa(max_size.y)
                .Str(" })")
                .Str(code.get_traits().stmt_end);
        }
        else if (code.is_julia())
        {
            // kwxJulia signature: set_max_size!(obj, width, height) (wxwindow_gen.jl:1631).
            code.Eol()
                .Str("set_max_size!(")
                .Str(GetJuliaFormVar(code.node()))
                .Comma()
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        else if (code.is_fortran())
        {
            // kwxFortran: call wx_window_set_max_size(form_window, width, height)
            // (wx_window.f90:2341).
            code.Eol()
                .Str("call wx_window_set_max_size(")
                .Str(GetFortranFormVar(code.node()))
                .Comma()
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        else if (code.is_luajit())
        {
            // kwxLuaJIT: Window:SetMaxSize(width, height) on the form wrapper
            // (wxwindow_gen.lua:1203).
            code.Eol()
                .Str(GetLuaJITFormVar(code.node()))
                .Function("SetMaxSize(")
                .itoa(max_size.x)
                .Comma()
                .itoa(max_size.y)
                .EndFunction();
        }
        else
        {
            code.Eol()
                .FormFunction("SetMaxSize(")
                .WxSize(prop_maximum_size, code::force_scaling)
                .EndFunction();
        }
    }

    if (!code.is_typescript() && code.is_fortran() && code.HasValue(prop_window_extra_style))
    {
        // kwxFortran: call wx_window_set_extra_style(form_window,
        //     int(ior(wx_window_get_extra_style(form_window), <style>), kind=c_long))
        // (wx_window.f90:2246, wx_window.f90:792). The setter's dummy is integer(c_long), the
        // getter returns integer(c_int), so the combined mask is converted explicitly.
        code.Eol(eol_if_needed)
            .Str("call wx_window_set_extra_style(")
            .Str(GetFortranFormVar(code.node()))
            .Str(", int(ior(wx_window_get_extra_style(")
            .Str(GetFortranFormVar(code.node()))
            .Str("), ")
            .Str(GetFortranFlagExpression(code, code.node()->as_string(prop_window_extra_style)))
            .Str("), kind=c_long)")
            .EndFunction();
    }
    else if (!code.is_typescript() && code.is_julia() && code.HasValue(prop_window_extra_style))
    {
        // kwxJulia: set_extra_style!(obj, get_extra_style(obj) | <style>)
        // (wxwindow_gen.jl:1549, wxwindow_gen.jl:326).
        code.Eol(eol_if_needed)
            .Str("set_extra_style!(")
            .Str(GetJuliaFormVar(code.node()))
            .Str(", get_extra_style(")
            .Str(GetJuliaFormVar(code.node()))
            .Str(") | ")
            .Str(GetJuliaFlagExpression(code.node(),
                                        code.node()->as_string(prop_window_extra_style)))
            .EndFunction();
    }
    else if (!code.is_typescript() && code.HasValue(prop_window_extra_style))
    {
        code.Eol(eol_if_needed).FormFunction("SetExtraStyle(").FormFunction("GetExtraStyle");
        if (!code.get_traits().removes_empty_parens)
        {
            // Ruby removes empty parens from function calls; other languages keep them.
            code.Str("()");
        }
        code.Str(" | ").Add(prop_window_extra_style).EndFunction();
    }

    return true;
}

bool FrameCommon::AfterChildrenCode(Code& code, FrameType /* frame_type */)
{
    Node* form = code.node();
    if (form->get_ChildCount())
    {
        bool is_focus_set = false;
        auto SetChildFocus = [&](Node* child, auto&& SetChildFocus) -> void
        {
            if (child->HasProp(prop_focus))
            {
                if (child->as_bool(prop_focus))
                {
                    if (code.is_fortran())
                    {
                        // call wx_window_set_focus(choice) -- the kwxFortran member is a
                        // subroutine owned by wxWindow taking the receiver first
                        // (wx_window.f90:2252); the generic NodeName().Function() path emits the
                        // non-existent `choice_set_focus(...)` expression statement.
                        code.Str("call wx_window_set_focus(").NodeName(child).EndFunction();
                    }
                    else if (code.is_julia())
                    {
                        // set_focus!(choice) -- receiver first, void so the `!` stays
                        // (wxwindow_gen.jl:1555).
                        code.Str("set_focus!(").NodeName(child).EndFunction();
                    }
                    else
                    {
                        code.NodeName(child).Function("SetFocus(").EndFunction();
                    }
                    is_focus_set = true;
                    return;
                }
            }
            else if (child->get_ChildCount())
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
    }

    const wxue::string& center = code.node()->as_string(prop_center);
    if (!center.empty() && !center.is_sameas("no"))
    {
        if (code.is_typescript())
        {
            // TypeScript has no unqualified Centre() -- it is a method on the wrapper object.
            code.Eol(eol_if_needed).Str(GetTypeScriptFormVar(code.node())).Str(".Center(");
            code.AddConstant(center).EndFunction();
        }
        else if (code.is_go())
        {
            // kwxGO spells the wrapper method Center() (window_gen.go:789).
            code.Eol(eol_if_needed).Str(GetGoFormReceiver(code.node())).Str(".Center(");
            code.AddConstant(center).EndFunction();
        }
        else if (code.is_rust())
        {
            // kwxRust spells it center(direction) on Window (window.rs:985), and the direction is a
            // zero-argument constants:: function.
            code.Eol(eol_if_needed)
                .Str(GetRustFormVar(code.node()))
                .Str(".center(")
                .Str(GetRustFlagExpression(code.node(), center))
                .Str(")")
                .Str(code.get_traits().stmt_end);
        }
        else if (code.is_julia())
        {
            // kwxJulia spells it center!(obj, direction) (wxwindow_gen.jl:1016), and the
            // direction is a zero-argument KwxFFI constant function.
            code.Eol(eol_if_needed)
                .Str("center!(")
                .Str(GetJuliaFormVar(code.node()))
                .Comma()
                .Str(GetJuliaFlagExpression(code.node(), center))
                .EndFunction();
        }
        else if (code.is_fortran())
        {
            // kwxFortran spells it `call wx_window_center(form_window, direction)`
            // (wx_window.f90:1614), where the direction is a zero-argument constant function.
            code.Eol(eol_if_needed)
                .Str("call wx_window_center(")
                .Str(GetFortranFormVar(code.node()))
                .Comma()
                .Str(GetFortranFlagExpression(code, center))
                .EndFunction();
        }
        else if (code.is_luajit())
        {
            // kwxLuaJIT spells it Window:Center(direction) (wxwindow_gen.lua:769), where the
            // direction is a `wx` module constant.
            code.Eol(eol_if_needed)
                .Str(GetLuaJITFormVar(code.node()))
                .Function("Center(")
                .Str(GetLuaJITFlagExpression(code.node(), center))
                .EndFunction();
        }
        else
        {
            code.Eol(eol_if_needed).FormFunction("Centre(").AddConstant(center).EndFunction();
        }
    }

    return true;
}

bool FrameCommon::HeaderCode(Code& code, FrameType frame_type)
{
    const Node* node = code.node();
    code.NodeName() += "() = default;";
    code.Eol().NodeName().Str("(");
    if (frame_type == FrameType::frame_sdi_doc || frame_type == FrameType::frame_mdi_doc)
    {
        // Since manager has to be supplied, parent can default to nullptr
        code.Str("wxDocManager* manager, wxFrame* parent = nullptr");
    }
    else if (frame_type == FrameType::frame_sdi_child || frame_type == FrameType::frame_mdi_child)
    {
        // Since manager has to be supplied, parent can default to nullptr
        code.Str("wxDocManager* manager, wxView* view, wxFrame* parent");
    }
    else if (frame_type == FrameType::frame_aui_child)
    {
        // Since manager has to be supplied, parent can default to nullptr
        code.Str("wxAuiMDIParentFrame* manager");
    }
    else
    {
        // If this is the first parameter, then we can't use nullptr as the default because then
        // wxFrame() could be the empty ctor, or the one that calls Create().
        code.Str("wxWindow* parent");
    }
    code.Comma().Str("wxWindowID id = ").as_string(prop_id);
    code.Comma().Str("const wxString& title = ");
    code.QuotedString(prop_title);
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
        code.Comma().Str("const wxString &name = wxFrameNameStr");
    }

    code.Str(")").Eol().OpenBrace().Str("Create(");
    if (frame_type == FrameType::frame_sdi_doc || frame_type == FrameType::frame_mdi_doc)
    {
        code.Str("manager").Comma();
    }
    else if (frame_type == FrameType::frame_sdi_child || frame_type == FrameType::frame_mdi_child)
    {
        code.Str("manager, view").Comma();
    }
    code.Str("parent, id, title, pos, size, style, name);").CloseBrace();

    code.Eol().Str("bool Create(");
    if (frame_type == FrameType::frame_sdi_doc || frame_type == FrameType::frame_mdi_doc)
    {
        code.Str("wxDocManager* manager, wxFrame* parent = nullptr");
    }
    else if (frame_type == FrameType::frame_sdi_child || frame_type == FrameType::frame_mdi_child)
    {
        code.Str("wxDocManager* manager, wxView* view, wxFrame* parent");
    }
    else
    {
        code.Str("wxWindow* parent");
    }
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
        code.Str("wxFrameNameStr");
    }

    // Extra eols at end to force space before "Protected:" section
    code.EndFunction().Eol().Eol();

    return true;
}

bool FrameCommon::BaseClassNameCode(Code& code)
{
    if (code.HasValue(prop_subclass))
    {
        code.as_string(prop_subclass);
    }
    else
    {
        code += code.node()->get_DeclName();
    }

    return true;
}

bool FrameCommon::AllowPropertyChange(wxPropertyGridEvent* event, NodeProperty* prop, Node* node)
{
    if (prop->isProp(prop_extra_style))
    {
        const wxFlagsProperty* property = wxStaticCast(event->GetProperty(), wxFlagsProperty);
        if (!property)
        {
            return true;
        }
        wxVariant variant = event->GetPropertyValue();
        const wxue::string newValue = property->ValueToString(variant).utf8_string();
        if (newValue.empty())
        {
            return true;
        }

        if (newValue.contains("wxFRAME_EX_CONTEXTHELP"))
        {
            const std::string& style = node->as_string(prop_style);
            if (style.contains("wxDEFAULT_FRAME_STYLE") || style.contains("wxMINIMIZE_BOX") ||
                style.contains("wxMAXIMIZE_BOX"))
            {
                event->SetValidationFailureMessage(
                    "You can't add a context help button if there is a minimize or maximize button "
                    "(wxDEFAULT_FRAME_STYLE contains these).");
                event->Veto();
                return false;
            }
        }
    }

    return true;
}
