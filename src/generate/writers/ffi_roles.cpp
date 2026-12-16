/////////////////////////////////////////////////////////////////////////////
// Purpose:   Fixed role vocabulary shared by the six kwxFFI emitters
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "ffi_roles.h"

#include <array>
#include <utility>

namespace
{
    struct FfiRoleEntry
    {
        std::string_view role;
        std::string_view owner;
    };

    // The 40 roles the emitters use, plus the four flag roles that share the `left` shape.
    constexpr std::array<FfiRoleEntry, 44> s_ffi_roles { {
        { "ctor", "" },
        { "set_value", "" },
        { "set_label", "" },
        { "set_title", "" },
        { "set_icon", "" },
        { "set_bitmap", "" },
        { "set_font", "" },
        { "set_min_size", "" },
        { "set_size", "" },
        { "set_size_hints", "" },
        { "set_sizer", "" },
        { "center", "" },
        { "show", "" },
        { "hide", "" },
        { "delete", "wxBitmap" },
        { "destroy", "" },
        { "ptr", "" },
        { "bind", "wxEvtHandler" },
        { "bind_id", "wxEvtHandler" },
        { "create_statusbar", "" },
        { "set_menubar", "" },
        { "append", "" },
        { "append_by_id", "" },
        { "add_window", "wxSizer" },
        { "add_sizer", "wxSizer" },
        { "add_spacer", "wxSizer" },
        { "show_modal", "" },
        { "end_modal", "" },
        { "set_affirmative_id", "" },
        { "set_escape_id", "" },
        { "add_button", "wxStdDialogButtonSizer" },
        { "realize", "wxStdDialogButtonSizer" },
        { "create", "wxFont" },
        { "from_base64", "wxBitmap" },
        { "get_bitmap", "wxBitmap" },
        { "expand", "wxSizerFlags" },
        { "border", "wxSizerFlags" },
        { "proportion", "wxSizerFlags" },
        { "left", "wxSizerFlags" },
        { "right", "wxSizerFlags" },
        { "top", "wxSizerFlags" },
        { "bottom", "wxSizerFlags" },
        { "align_h", "wxSizerFlags" },
        { "align_v", "wxSizerFlags" },
    } };
}  // namespace

bool IsFfiKnownRole(std::string_view role)
{
    for (const FfiRoleEntry& entry: s_ffi_roles)
    {
        if (entry.role == role)
        {
            return true;
        }
    }
    return false;
}

std::string_view GetFfiRoleOwner(std::string_view role)
{
    for (const FfiRoleEntry& entry: s_ffi_roles)
    {
        if (entry.role == role)
        {
            return entry.owner;
        }
    }
    return {};
}

std::string_view GetFfiClassName(std::string_view class_name)
{
    // A separator is a wxMenuItem whose kind wxMenuItemBase() takes from the id, so
    // `wxMenu::Append(wxID_SEPARATOR)` sets wxITEM_SEPARATOR (wxWidgets src/common/menucmn.cpp) --
    // exactly what the `wxMenu.append_by_id` role emits. A submenu node is a wxMenu handed to the
    // parent through AppendSubMenu. Neither meta name is a wx class, so a descriptor role lookup
    // on it can only fail.
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 2> s_meta_classes { {
        { "separator", "wxMenuItem" },
        { "submenu", "wxMenu" },
    } };

    for (const auto& [meta_name, ffi_class_name]: s_meta_classes)
    {
        if (meta_name == class_name)
        {
            return ffi_class_name;
        }
    }
    return class_name;
}
