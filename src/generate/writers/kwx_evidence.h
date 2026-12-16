/////////////////////////////////////////////////////////////////////////////
// Purpose:   Load the kwx binding-surface manifests and count FFI diagnostics
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// One entry of a binding-surface manifest. An entry records that a language's manifest declares
// the wx class, so it is the only capability evidence. `roles` is intentionally empty: a manifest
// records classes and methods, not the emitter's UI role vocabulary, so an empty list means
// "class declared, no role-level evidence" rather than "unverified".
struct KwxEntry
{
    std::string lang;
    std::string wx_class;
    std::vector<std::string> roles;
    std::string state;
    std::string evidence;
};

// Loads the six binding-surface manifests in `path` -- the directory holding
// `fortran_surface.json`, `go_surface.json`, `julia_surface.json`, `lua_surface.json`,
// `rust_surface.json` and `typescript_surface.json`.
//
// A missing manifest is skipped, as is one that is not a JSON object, reports an `errors` count
// greater than zero, or has no `classes` array -- an untrustworthy manifest claims no capability.
// Returns an empty vector when no manifest can be read, which is the safe default.
[[nodiscard]] std::vector<KwxEntry> LoadKwxEvidence(const std::string& path);

// Number of FFI emission diagnostics reported since the last reset.
[[nodiscard]] std::size_t GetKwxEvidenceDiagnosticCount();

void ResetKwxEvidenceDiagnosticCount();

// Records one diagnostic and writes `message` through wxLogStderr. Every caller-visible drop is
// counted so the command-line summary can state the total.
void ReportKwxEvidenceDiagnostic(std::string_view message);
