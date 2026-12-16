/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxFileCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/filectrl.h>  // Header for wxFileCtrlBase and other common functions used by

#include "gen_file_ctrl.h"

#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "pugixml.hpp"        // xml read/write/create/process
#include "utils.h"            // Utility functions that work with properties

using namespace code;

wxObject* FileCtrlGenerator::CreateMockup(Node* node, wxObject* parent)
{
    wxString wild;
    if (node->HasValue(prop_wildcard))
    {
        wild = node->as_wxString(prop_wildcard);
    }
    else
    {
        wild = wxFileSelectorDefaultWildcardStr;
    }

    auto* widget = new wxFileCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                  node->as_wxString(prop_initial_folder),
                                  node->as_wxString(prop_initial_filename), wild, GetStyleInt(node),
                                  DlgPoint(node, prop_pos), DlgSize(node, prop_size));

    if (!(node->as_int(prop_style) & wxFC_NOSHOWHIDDEN))
    {
        widget->ShowHidden(node->as_bool(prop_show_hidden));
    }

    if (node->as_int(prop_filter_index) > 0)
    {
        widget->SetFilterIndex(node->as_int(prop_filter_index));
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool FileCtrlGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI factories declare (parent, id, folder, filename, wildcard, x, y, w, h, style) --
    // the three strings sit before the geometry and the style last, unlike the C++ constructor
    // which takes the style before the position and size (wx_file_ctrl.f90:33,
    // wxfilectrl_gen.jl:3, wxfilectrl_gen.lua:22, filectrl_gen.go:21, file_ctrl.rs:64,
    // wxFileCtrl_gen.ts:102). GenFfiPickerCtor's `before_size` shape is exactly that layout.
    //
    // The style dummy is integer(c_int) in Fortran and i32 in Rust (wx_file_ctrl.f90:33,
    // file_ctrl.rs:64), and the TypeScript factory declares `style: number`, so none of them take
    // the c_long/BigInt treatment the pickers need.
    if (code.is_ffi())
    {
        const Node* node = code.node();
        const std::string style =
            node->HasValue(prop_style) ? node->as_string(prop_style) : "wxFC_OPEN";

        // The wildcard default is a real wxString that the C wrapper dereferences
        // (wx_filectrl.cpp:17), so every lane spells the wrapper's own constant. Code::FfiConstant
        // supplies the per-language spelling: wxFileSelectorDefaultWildcardStr() (Fortran),
        // KwxFFI.FileSelectorDefaultWildcardStr() (Julia), wx.FileSelectorDefaultWildcardStr
        // (LuaJIT/Go), constants::FileSelectorDefaultWildcardStr() (Rust) and the bare
        // FileSelectorDefaultWildcardStr const (TypeScript).
        const auto emit_strings = [&](Code& emit)
        {
            emit.Comma();
            if (node->HasValue(prop_initial_folder))
            {
                emit.QuotedString(prop_initial_folder);
            }
            else
            {
                emit.Str("\"\"");
            }
            emit.Comma();
            if (node->HasValue(prop_initial_filename))
            {
                emit.QuotedString(prop_initial_filename);
            }
            else
            {
                emit.Str("\"\"");
            }
            emit.Comma();
            if (node->HasValue(prop_wildcard))
            {
                emit.QuotedString(prop_wildcard);
            }
            else
            {
                emit.Str(GetFfiWxConstant(code, "wxFileSelectorDefaultWildcardStr"));
            }
        };

        FfiPickerCtorOptions options;
        options.fortran_style_width = FfiStyleWidth::int_width;
        options.rust_style_width = FfiStyleWidth::int_width;
        options.typescript_bigint_style = false;
        // FileCtrl::new_full takes `rect: Rect` (file_ctrl.rs:64) rather than four integers, so the
        // geometry is emitted in the wrapper's own shape.
        options.rust_rect_geometry = true;

        GenFfiPickerCtor(code, "wxFileCtrl", FfiPickerArgs::before_size, emit_strings, style,
                         options);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id);
    code.Comma().QuotedString(prop_initial_folder).Comma().QuotedString(prop_initial_filename);
    code.Comma();
    if (code.HasValue(prop_wildcard))
    {
        code.QuotedString(prop_wildcard);
    }
    else
    {
        code.AddType("wxFileSelectorDefaultWildcardStr");
    }

    // Unlike most controls, wxFileCtrl expects the style to be specified *before* the
    // position and size.

    auto what_params = code.WhatParamsNeeded("wxFC_DEFAULT_STYLE");
    if (what_params != nothing_needed)
    {
        code.Comma().CheckLineLength(prop_style).Style();
        if (what_params != style_needed)
        {
            code.Comma().CheckLineLength().Pos().Comma().CheckLineLength().WxSize();
            if (what_params & window_name_needed)
            {
                code.Comma().QuotedString(prop_window_name);
            }
        }
    }
    code.EndFunction();

    return true;
}

bool FileCtrlGenerator::SettingsCode(Code& code)
{
    if (code.is_ruby() && Project.get_ProjectNode()->as_string(prop_wxRuby_version) == "0.9.0")
    {
        return false;
    }

    if (code.IsTrue(prop_focus))
    {
        auto* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            code.Eol(eol_if_empty);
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

    if (code.IntValue(prop_filter_index) > 0)
    {
        code.Eol(eol_if_empty);
        if (code.is_ffi())
        {
            // wx_file_ctrl_set_filter_index(obj, index) -- receiver first, a void subroutine
            // (wx_file_ctrl.f90:142); kwxJulia's member is set_filter_index!
            // (wxfilectrl_gen.jl:93).
            GenFfiCall(code, { "wxFileCtrl", "SetFilterIndex", "set_filter_index!" },
                       [&](Code& call)
                       {
                           call.as_string(prop_filter_index);
                       });
        }
        else
        {
            code.NodeName().Function("SetFilterIndex(").as_string(prop_filter_index).EndFunction();
        }
    }

    if (code.IsTrue(prop_show_hidden))
    {
        code.Eol(eol_if_empty);
        if (code.is_ffi())
        {
            GenFfiCall(code, { "wxFileCtrl", "ShowHidden", "show_hidden!" },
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

    return true;
}

bool FileCtrlGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/filectrl.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_filectrl.cpp
// ../../../wxWidgets/src/xrc/xh_filectrl.cpp

int FileCtrlGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxFileCtrl");

    ADD_ITEM_PROP(prop_initial_folder, "defaultdirectory")
    ADD_ITEM_PROP(prop_initial_filename, "defaultfilename")
    ADD_ITEM_PROP(prop_wildcard, "wildcard")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        if (node->as_int(prop_filter_index) > 0)
        {
            ADD_ITEM_COMMENT("XRC does not support calling SetFilterIndex()")
        }
        if (node->as_bool(prop_show_hidden))
        {
            ADD_ITEM_COMMENT("XRC does not support calling ShowHidden()")
        }
        GenXrcComments(node, item);
    }

    return result;
}

void FileCtrlGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxFileCtrlXmlHandler");
}
