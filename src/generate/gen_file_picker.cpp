/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxFilePickerCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [07-06-2026]

#include <wx/filepicker.h>  // wxFilePickerCtrl, wxDirPickerCtrl base header

#include "gen_file_picker.h"

#include "ffi_names.h"                   // GetGoParentRef, GetJuliaParentRef, ...
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "node.h"                        // Node class
#include "pugixml.hpp"                   // xml read/write/create/process
#include "utils.h"                       // Utility functions that work with properties
#include "wxue_namespace/wxue_string.h"  // wxue::string, wxue::string_view

wxObject* FilePickerGenerator::CreateMockup(Node* node, wxObject* parent)
{
    wxString msg;
    if (node->HasValue(prop_message))
    {
        msg = node->as_wxString(prop_message);
    }
    else
    {
        msg = wxFileSelectorPromptStr;
    }
    wxString wildcard;
    if (node->HasValue(prop_wildcard))
    {
        wildcard = node->as_wxString(prop_wildcard);
    }
    else
    {
        wildcard = wxFileSelectorDefaultWildcardStr;
    }

    auto* widget = new wxFilePickerCtrl(
        wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_initial_path), msg,
        wildcard, DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool FilePickerGenerator::ConstructionCode(Code& code)
{
    // The kwxFFI factories take the full positional list (parent, id, x, y, w, h, path, message,
    // wildcard, style) -- the C++ shape `wxFilePickerCtrl(parent, id, path, message, wildcard,
    // ...)` names nothing callable in any binding (filepickerctrl_gen.go:38,
    // wx_file_picker_ctrl.f90:55).
    if (code.is_ffi())
    {
        const Node* node = code.node();
        const std::string path = node->as_string(prop_initial_path);
        const std::string message = node->as_string(prop_message);
        const std::string wildcard = node->as_string(prop_wildcard);
        // wxFileSelectorPromptStr is not bound in any kwxFFI language; its L0 value is "Select a
        // file" (fldlgcmn.cpp:39), which wx_filepickerctrl.cpp:19 itself falls back to when the
        // caller passes null.
        const std::string style =
            node->HasValue(prop_style) ? node->as_string(prop_style) : "wxFLP_DEFAULT_STYLE";

        GenFfiPickerCtor(
            code, "wxFilePickerCtrl", FfiPickerArgs::after_size,
            [&](Code& emit)
            {
                emit.Comma();
                if (!path.empty())
                {
                    emit.QuotedString(path);
                }
                else
                {
                    emit.Str("\"\"");
                }
                emit.Comma();
                if (!message.empty())
                {
                    emit.QuotedString(message);
                }
                else
                {
                    emit.Str("\"Select a file\"");
                }
                emit.Comma();
                if (!wildcard.empty())
                {
                    emit.QuotedString(wildcard);
                }
                else
                {
                    // The default wildcard is a real wxString in five of the six bindings, so it
                    // must be spelled; TypeScript's factory accepts `string | Pointer` and the
                    // native wrapper substitutes its own default for a null handle
                    // (wx_filepickerctrl.cpp:20).
                    emit.Str(code.is_typescript() ? "null" :
                             code.is_go() || code.is_luajit() ?
                                                    "wx.FileSelectorDefaultWildcardStr" :
                             code.is_fortran() ? "wxFileSelectorDefaultWildcardStr()" :
                             code.is_julia()   ? "KwxFFI.FileSelectorDefaultWildcardStr()" :
                                                 "constants::FileSelectorDefaultWildcardStr()");
                }
            },
            style);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma();

    if (const auto& path = code.node()->as_string(prop_initial_path); !path.empty())
    {
        code.QuotedString(path);
    }
    else
    {
        code.Add("wxEmptyString");
    }

    code.Comma();
    if (const auto& msg = code.node()->as_string(prop_message); !msg.empty())
    {
        code.QuotedString(msg);
    }
    else
    {
        code.AddType("wxFileSelectorPromptStr");
    }

    code.Comma();
    if (const auto& msg = code.node()->as_string(prop_wildcard); !msg.empty())
    {
        code.QuotedString(msg);
    }
    else
    {
        code.AddType("wxFileSelectorDefaultWildcardStr");
    }

    code.PosSizeFlags(code::allow_scaling, true, "wxFLP_DEFAULT_STYLE");

    return true;
}

bool FilePickerGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_focus))
    {
        const Node* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            // The generic NodeName().Function() path emits `wx_window_set_focus()`-less garbage in
            // Fortran/Julia, where focus is a receiver-first module function.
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

bool FilePickerGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/filepicker.h>", set_src, set_hdr);
    return true;
}

std::optional<wxue::string> FilePickerGenerator::GetPropertyDescription(NodeProperty* prop)
{
    if (prop->isProp(prop_message))
    {
        return (wxue::string() << "Title bar text for the file picker dialog. If not specified, "
                                  "\"Select a file\" will be used.");
    }
    return {};
}

// ../../wxSnapShot/src/xrc/xh_filepicker.cpp
// ../../../wxWidgets/src/xrc/xh_filepicker.cpp

int FilePickerGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxFilePickerCtrl");

    ADD_ITEM_PROP(prop_initial_path, "value")
    ADD_ITEM_PROP(prop_message, "message")
    ADD_ITEM_PROP(prop_wildcard, "wildcard")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void FilePickerGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxFilePickerCtrlXmlHandler");
}
