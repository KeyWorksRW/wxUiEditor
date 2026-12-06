/////////////////////////////////////////////////////////////////////////////
// Purpose:   Load src/generate/kwx_verified.json and count FFI diagnostics
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// One entry of `src/generate/kwx_verified.json`. An entry records that a language emitted a
// class's roles in a drive that passed, so it is the only capability evidence.
struct KwxEntry
{
    std::string lang;
    std::string wx_class;
    std::vector<std::string> roles;
    std::string state;
    std::string evidence;
};

// Loads `src/generate/kwx_verified.json`. Returns an empty vector when the file is absent,
// unreadable or not valid JSON -- an empty table claims no capability, which is the safe default.
[[nodiscard]] std::vector<KwxEntry> LoadKwxEvidence(const std::string& path);

// Number of FFI emission diagnostics reported since the last reset.
[[nodiscard]] std::size_t GetKwxEvidenceDiagnosticCount();

void ResetKwxEvidenceDiagnosticCount();

// Records one diagnostic and writes `message` through wxLogStderr. Every caller-visible drop is
// counted so the command-line summary can state the total.
void ReportKwxEvidenceDiagnostic(std::string_view message);
