/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxGenericDirCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [12-11-2026]

#include <wx/dirctrl.h>  // Directory control base header

#include "ffi_names.h"      // GetFortranParentRef / GetTypeScriptParentRef and friends
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_dir_ctrl.h"

wxObject* GenericDirCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* widget = new wxGenericDirCtrl(
        wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_defaultfolder),
        DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node),
        node->as_wxString(prop_filter), node->as_int(prop_defaultfilter));

    widget->ShowHidden(node->as_bool(prop_show_hidden));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool GenericDirCtrlGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI factories declare (parent, id, dir, x, y, w, h, style, filter, defaultFilter) --
    // the filter pair trails the style, which is why this cannot reuse GenFfiPickerCtor:
    //   - Fortran: wx_generic_dir_ctrl_create(..., style c_long, filter, defaultfilter) -> c_ptr
    //     (wx_generic_dir_ctrl.f90:68)
    //   - Julia: wxGenericDirCtrl(parent, id, dir, x, y, w, h, style, filter, defaultFilter)
    //     (wxgenericdirctrl_gen.jl:3)
    //   - LuaJIT: wx_classes.wxGenericDirCtrl.Create(...) (wxgenericdirctrl_gen.lua:22)
    //   - Go: wx.NewGenericDirCtrl(...) (genericdirctrl_gen.go:31)
    //   - Rust: GenericDirCtrl::new_full(&parent, id, dir, x, y, w, h, style: c_long, filter,
    //     default_filter) (generic_dir_ctrl.rs:72)
    //   - TypeScript: createWxGenericDirCtrl(...) returns a raw Pointer, so wrapWxGenericDirCtrl
    //     turns it into the typed wrapper the sizer call needs (wxGenericDirCtrl_gen.ts:175)
    //
    // The style dummy is integer(c_long) in Fortran and `c_long` in Rust, `number` in TypeScript's
    // createWxGenericDirCtrl (whose style is `bigint`), so each lane states its own conversion.
    if (code.is_ffi())
    {
        // Non-const because every kwx helper below takes Node* (ffi_names.h / gen_common.h).
        Node* node = code.node();
        // The C++ emitter composes wxDIRCTRL_DEFAULT_STYLE, which is unbound in Fortran, Rust and
        // TypeScript. wxDIRCTRL_3D_INTERNAL is that style's value, is bound in all six bindings,
        // and is the class's declared default (src/xml/widgets.xml:559). It is the helper's
        // fallback so it is used only when the node sets neither prop_style nor prop_window_style
        // -- AND-ing it in unconditionally would emit the same bit twice for a node that already
        // has it.
        const std::string fallback_style = GetFfiWxConstant(code, "wxDIRCTRL_3D_INTERNAL");
        std::string style = GetFfiFactoryStyle(code, "0");
        if (style == "0")
        {
            style = fallback_style;
        }

        const auto emit_dir_and_filter = [&]()
        {
            code.Comma();
            if (node->HasValue(prop_defaultfolder))
            {
                code.QuotedString(prop_defaultfolder);
            }
            else
            {
                code.Str(GetFfiWxConstant(code, "wxDirDialogDefaultFolderStr"));
            }
        };
        const auto emit_filter_pair = [&]()
        {
            code.Comma();
            if (node->HasValue(prop_filter))
            {
                code.QuotedString(prop_filter);
            }
            else
            {
                code.Str("\"\"");
            }
            code.Comma().itoa(node->as_int(prop_defaultfilter));
        };

        if (code.is_fortran())
        {
            // wx_generic_dir_ctrl_create returns type(c_ptr) while the node's local is declared
            // `type(wxgenericdirctrl_t)`, so wxgenericdirctrl_from_ptr wraps the handle -- the
            // compiled port spells it the same way (kwxFortran/samples/dnd/dnd.f90:2275).
            code.NodeName()
                .Str(" = wxgenericdirctrl_from_ptr(wx_generic_dir_ctrl_create(")
                .Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            emit_dir_and_filter();
            // wx_generic_dir_ctrl_create takes x, y, w, h between the dir and the style
            // (wx_generic_dir_ctrl.f90:68), so the shared pos/size helper is used and the style is
            // composed separately in the wrapper's integer(c_long) width.
            GenFfiWindowPosSize(code);
            code.Comma();
            code.Str("int(" + style + ", kind=c_long)");
            emit_filter_pair();
            // The native wxGenericDirCtrl is owned by its parent window, so the wrapper must not
            // free it -- the compiled port passes .false. (kwxFortran/samples/dnd/dnd.f90:2275).
            code.Str("), .false.)");
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxGenericDirCtrl(")
                .Str(GetJuliaParentRef(node))
                .Comma();
            code.Str(GetJuliaIdExpression(node));
            emit_dir_and_filter();
            GenJuliaWindowPosSizeStyleArgs(code, fallback_style);
            emit_filter_pair();
            code.EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxGenericDirCtrl.Create(")
                .Str(GetLuaJITParentRef(node))
                .Comma();
            code.Str(GetLuaJITIdExpression(node));
            emit_dir_and_filter();
            GenLuaJITWindowPosSizeStyleArgs(code, fallback_style);
            emit_filter_pair();
            code.EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxGenericDirCtrl"))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            emit_dir_and_filter();
            // GenGoWindowPosSizeStyleArgs() converts its default_style through Code::AddConstant(),
            // so it wants the `wx`-prefixed name, not the already-converted constant.
            GenGoWindowPosSizeStyleArgs(code, "wxDIRCTRL_3D_INTERNAL");
            emit_filter_pair();
            code.EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            // GenericDirCtrl::new_full's style is `c_long`; a multi-piece mask must be
            // parenthesized because `as` binds tighter than `|`.
            std::string style_expression = style;
            if (style_expression.find(" | ") != std::string::npos)
            {
                style_expression = "(" + style_expression + ")";
            }
            code.Str("let ").NodeName().Str(" = GenericDirCtrl::new_full(");
            code.Str(GetRustParentRef(node)).Comma().Str(GetRustIdExpression(node));
            emit_dir_and_filter();
            GenFfiWindowPosSizeArgs(code);
            code.Comma().Str(style_expression).Str(" as std::os::raw::c_long");
            emit_filter_pair();
            code.EndFunction();
            return true;
        }

        // TypeScript: the factory returns a raw Pointer, so wrapWxGenericDirCtrl turns it into the
        // typed wrapper the sizer call needs (wxGenericDirCtrl_gen.ts:189).
        code.Str("const ")
            .NodeName()
            .Str(" = wrapWxGenericDirCtrl(createWxGenericDirCtrl(")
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
        emit_dir_and_filter();
        GenFfiWindowPosSizeArgs(code);
        code.Comma().Str("BigInt(" + style + ")");
        emit_filter_pair();
        code.Str("))").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id).Comma();
    if (code.HasValue(prop_defaultfolder))
    {
        code.QuotedString(prop_defaultfolder);
    }
    else
    {
        // Add(), so the ruby constant map in code_add.cpp respells this as
        // Wx::DIR_DIALOG_DEFAULT_FOLDER_STR -- wxRuby3 has no Wx::DirDialogDefaultFolderStr, and
        // Wx.const_missing raises NameError for it.
        code.Add("wxDirDialogDefaultFolderStr");
    }

    if (!code.HasValue(prop_filter) && code.IntValue(prop_defaultfilter) == 0 &&
        !code.HasValue(prop_window_name))
    {
        code.PosSizeFlags(code::allow_scaling, false, "wxDIRCTRL_DEFAULT_STYLE");
    }
    else
    {
        code.Comma().Pos().Comma().WxSize().Comma().Style();
        code.Comma().QuotedString(prop_filter).Comma().Add(prop_defaultfilter);
        if (code.HasValue(prop_window_name))
        {
            code.Comma().QuotedString(prop_window_name);
        }
        code.EndFunction();
    }

    return true;
}

bool GenericDirCtrlGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_show_hidden))
    {
        code.Eol(eol_if_needed);
        if (code.is_ffi())
        {
            // Fortran's dummy is a logical, and Code::True() spells it `.TRUE.` for that lane;
            // kwxJulia's member is show_hidden! (wxgenericdirctrl_gen.jl:157 for Rust).
            GenFfiCall(code, { "wxGenericDirCtrl", "ShowHidden", "show_hidden!" },
                       [&](Code& call)
                       {
                           call.True();
                       });
        }
        else
        {
            code.NodeName().Function("ShowHidden(").True().EndFunction();
        }
    }

    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            code.Eol(eol_if_needed);
            if (code.is_ffi())
            {
                GenFfiSetFocus(code);
            }
            else
            {
                code.NodeName().Function("SetFocus(").EndFunction();
            }
        }
    }

    return true;
}

bool GenericDirCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                          std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/dirctrl.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_gdctl.cpp
// ../../../wxWidgets/src/xrc/xh_gdctl.cpp

int GenericDirCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxGenericDirCtrl");

    ADD_ITEM_PROP(prop_defaultfolder, "defaultfolder")
    ADD_ITEM_PROP(prop_filter, "filter")
    ADD_ITEM_PROP(prop_defaultfilter, "defaultfilter")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void GenericDirCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxGenericDirCtrlXmlHandler");
}
