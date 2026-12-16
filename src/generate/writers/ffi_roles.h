/////////////////////////////////////////////////////////////////////////////
// Purpose:   Fixed role vocabulary shared by the six kwxFFI emitters
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <string_view>

// The role vocabulary is the contract between the emitters and the wrapper corpus. `role` names
// an operation a wrapper class must supply; `GetFfiRoleOwner()` names the class that declares the
// underlying member so a Fortran `use` list or a Rust scope qualifier can be derived from the
// role alone without consulting a descriptor.
//
// Owners not in this vocabulary return an empty view: the role is owned by the emitting class
// itself (wxDialog.show_modal, wxMenu.append, wxWindow.set_label, ...).
//
// `create` and `delete` are shared by two families; the caller's wx class decides which one
// applies (wxFont vs wxStdDialogButtonSizer, wxBitmap vs wxFont). The owner reported here is the
// family used by the form tree the emitters build.

// True when `role` is one of the roles the six emitters emit.
[[nodiscard]] bool IsFfiKnownRole(std::string_view role);

// The wrapper class declaring `role`'s member, or an empty view when the emitting class owns it.
[[nodiscard]] std::string_view GetFfiRoleOwner(std::string_view role);

// A wxUiEditor meta name -- the map_GenNames() value for a pseudo node -- is never a wx class, so
// a role lookup on it can only fail, and a Fortran module list built from it names a module that
// does not exist (`use separator`). Translate it to the class that performs the operation before
// resolving anything. A real wx class name is returned unchanged.
[[nodiscard]] std::string_view GetFfiClassName(std::string_view class_name);
