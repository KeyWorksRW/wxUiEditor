/////////////////////////////////////////////////////////////////////////////
// Purpose:   Load src/generate/kwx_verified.json and count FFI diagnostics
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

/*
    `src/generate/kwx_verified.json` is seeded once from the pre-existing verified capability data
    and is the only capability evidence. It records, per language and wx class, the roles a passing
    drive actually exercised:

        { "schema": 1,
          "entries": [
            { "lang": "go", "class": "wxFrame", "roles": ["ctor", "center"],
              "state": "verified", "evidence": "tests/quick_probe VERDICT PASS ..." }
          ] }

    The loader never throws: a missing or invalid file yields an empty table, which claims no
    capability rather than inventing it.
*/

#include "kwx_evidence.h"

#include <string>
#include <string_view>
#include <vector>

#include <wx/filefn.h>    // wxFileExists
#include <wx/log.h>       // wxLogNull, wxLogStderr
#include <wx/wfstream.h>  // wxFFile

#include <glaze/json/generic.hpp>

namespace kwx_evidence_detail
{
    // Returns the string value of `key_name`, or an empty string when it is absent or not a
    // string.
    [[nodiscard]] std::string GetJsonString(const glz::generic& object, std::string_view key_name)
    {
        if (!object.is_object() || !object.contains(key_name))
        {
            return {};
        }

        const glz::generic& value = object[key_name];
        if (!value.is_string())
        {
            return {};
        }

        return value.get<std::string>();
    }

    std::size_t& DiagnosticCounter()
    {
        static std::size_t count {};
        return count;
    }
}  // namespace kwx_evidence_detail

using namespace kwx_evidence_detail;

std::vector<KwxEntry> LoadKwxEvidence(const std::string& path)
{
    std::vector<KwxEntry> entries;

    if (!wxFileExists(wxString::FromUTF8(path)))
    {
        return entries;
    }

    const wxLogNull suppress_log;

    std::string text;
    {
        wxFFile file(wxString::FromUTF8(path), "rb");
        if (!file.IsOpened())
        {
            return entries;
        }

        wxString content;
        if (!file.ReadAll(&content))
        {
            return entries;
        }
        text = content.utf8_string();
    }

    glz::generic document;
    if (glz::read_json(document, text) || !document.is_object() || !document.contains("entries") ||
        !document["entries"].is_array())
    {
        return entries;
    }

    for (const auto& entry_value: document["entries"].get_array())
    {
        if (!entry_value.is_object())
        {
            continue;
        }

        KwxEntry entry;
        entry.lang = GetJsonString(entry_value, "lang");
        entry.wx_class = GetJsonString(entry_value, "class");
        entry.state = GetJsonString(entry_value, "state");
        entry.evidence = GetJsonString(entry_value, "evidence");

        if (entry_value.contains("roles") && entry_value["roles"].is_array())
        {
            for (const auto& role_value: entry_value["roles"].get_array())
            {
                if (role_value.is_string())
                {
                    entry.roles.emplace_back(role_value.get<std::string>());
                }
            }
        }

        if (entry.lang.empty() || entry.wx_class.empty())
        {
            continue;
        }

        entries.emplace_back(std::move(entry));
    }

    return entries;
}

std::size_t GetKwxEvidenceDiagnosticCount()
{
    return DiagnosticCounter();
}

void ResetKwxEvidenceDiagnosticCount()
{
    DiagnosticCounter() = 0;
}

void ReportKwxEvidenceDiagnostic(std::string_view message)
{
    ++DiagnosticCounter();
    wxLogStderr(nullptr).LogText(wxString::FromUTF8(std::string(message)));
}
