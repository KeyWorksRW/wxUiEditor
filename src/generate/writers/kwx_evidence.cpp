/////////////////////////////////////////////////////////////////////////////
// Purpose:   Load the kwx binding-surface manifests and count FFI diagnostics
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

/*
    The capability evidence is the six binding-surface manifests that `kwxgen`/`kwxFFI` regenerate
    on every run, and that the `key_wx_surface` tool reads:

        <dir>/<lang>_surface.json   for lang in fortran, go, julia, lua, rust, typescript

    Each manifest is a JSON object holding a `classes` ARRAY. Every element declares one class; its
    `cpp` field is the wxWidgets class name the generator declarations use (`wxFrame`, `wxButton`,
    ...), falling back to `"wx"` + `name` when `cpp` is absent. A manifest that is not an object,
    reports a non-zero `errors` count, or has no `classes` array is not trustworthy and is skipped
    entirely; a missing manifest is skipped too.

    The loader never throws: when no manifest can be read it yields an empty table, which claims no
    capability rather than inventing it. `roles` is left empty -- a surface manifest records
    classes and methods, not the emitter's UI role vocabulary, so an entry means "class declared,
    no role-level evidence", never "unverified".
*/

#include "kwx_evidence.h"

#include <array>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <wx/filename.h>  // wxFileName -- manifest directory join and absolute path
#include <wx/log.h>       // wxLogNull, wxLogStderr
#include <wx/wfstream.h>  // wxFFile

#include <glaze/json/generic.hpp>

namespace kwx_evidence_detail
{
    // The six binding-surface manifests. `lua` names `lua_surface.json`; the separate
    // `lua_capi_surface.json` is a raw C-API layer, not part of the emitter surface.
    constexpr std::array<std::string_view, 6> SURFACE_LANGUAGES = {
        "fortran", "go", "julia", "lua", "rust", "typescript"
    };

    // True when the manifest reports `errors` greater than zero, which makes every class it lists
    // untrustworthy. An absent or non-numeric `errors` field counts as zero.
    [[nodiscard]] bool HasReportedErrors(const glz::generic& manifest)
    {
        if (!manifest.is_object() || !manifest.contains("errors"))
        {
            return false;
        }

        const glz::generic& errors = manifest["errors"];
        if (!errors.is_number())
        {
            return false;
        }

        return errors.as<int>() != 0;
    }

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

    const wxLogNull suppress_log;

    // `path` is the directory holding the six `<lang>_surface.json` manifests, not a file.
    std::set<std::pair<std::string, std::string>> seen_pairs;

    for (const std::string_view lang_token: SURFACE_LANGUAGES)
    {
        // AssignDir + SetFullName rather than the (path, name) constructor: it splits a name
        // that contains a dot into name and extension, so GetFullPath() is unambiguous.
        wxFileName manifest_file;
        manifest_file.AssignDir(wxString::FromUTF8(path));
        manifest_file.SetFullName(wxString::FromUTF8(std::string(lang_token) + "_surface.json"));
        if (!manifest_file.FileExists())
        {
            continue;
        }

        // The evidence string records an absolute path so the generated matrix does not depend
        // on the current working directory the tool happened to be launched from.
        manifest_file.MakeAbsolute();
        const std::string manifest_path = manifest_file.GetFullPath().utf8_string();

        std::string text;
        {
            wxFFile file(manifest_file.GetFullPath(), "rb");
            if (!file.IsOpened())
            {
                continue;
            }

            wxString content;
            if (!file.ReadAll(&content))
            {
                continue;
            }
            text = content.utf8_string();
        }

        glz::generic document;
        if (glz::read_json(document, text) || !document.is_object() ||
            HasReportedErrors(document) || !document.contains("classes") ||
            !document["classes"].is_array())
        {
            continue;
        }

        // The manifest's own `lang` wins; the filename token is only a fallback.
        std::string manifest_lang = GetJsonString(document, "lang");
        if (manifest_lang.empty())
        {
            manifest_lang = std::string(lang_token);
        }

        const std::string manifest_digest = GetJsonString(document, "digest");
        const std::string evidence =
            manifest_digest.empty() ? manifest_path : manifest_path + " digest=" + manifest_digest;

        for (const auto& class_value: document["classes"].get_array())
        {
            if (!class_value.is_object())
            {
                continue;
            }

            std::string wx_class = GetJsonString(class_value, "cpp");
            if (wx_class.empty())
            {
                const std::string class_name = GetJsonString(class_value, "name");
                if (class_name.empty())
                {
                    continue;
                }
                wx_class = "wx" + class_name;
            }

            KwxEntry entry;
            entry.lang = manifest_lang;
            entry.wx_class = std::move(wx_class);
            // The binding declares the class; `roles` stays empty because a manifest carries no
            // role vocabulary, and inventing one would claim coverage that was never driven.
            entry.state = "verified";
            entry.evidence = evidence;

            if (!seen_pairs.emplace(entry.lang, entry.wx_class).second)
            {
                continue;
            }

            entries.emplace_back(std::move(entry));
        }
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
