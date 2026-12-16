/////////////////////////////////////////////////////////////////////////////
// Purpose:   Write the full kwx capability matrix to a caller-supplied path
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

/*
    The matrix is generated output: it joins checked-in sources and must never be hand-edited
    (Cross-Phase Constraints).

        1. the compiled generator library -- every generator declaration, so classes that are
           not used by quick.wxui still appear;
        2. the six binding-surface manifests that kwxgen/kwxFFI regenerate on every run --
           `C:/rwCode/rwKeyCode/.ttd/<lang>_surface.json` for fortran, go, julia, lua, rust and
           typescript. Each manifest lists the classes its binding declares.

    A class a manifest declares is `verified-emitter` in that language's column: the binding
    declares it, so it can emit it. A manifest records classes and methods but no role
    vocabulary, so role-level evidence is empty and every evidence row is the class-level `---`
    row. For an FFI column with no manifest entry the cell is `unknown` when a generator declares
    the class and `absent` when none does; the same `unknown`/`absent` rule covers the C++
    baseline, the two native emitters and XRC, none of which has a manifest. Nothing here invents
    a state, and `verified-port` is never derived: there is no coverage report and no drive log
    for it to read.

    Phase 7 column set: c++, python, ruby, fortran, go, julia, lua, rust, typescript, xrc.
    States: verified-emitter, verified-port, binding-missing, xrc-missing, handler-missing,
    absent, not-generated, unknown. The vocabulary is unchanged, but after Phase 4 only
    `verified-emitter`, `unknown` and `absent` can be derived.

    The C++ column is the driven baseline: no manifest exists for it, so it never claims
    `verified-emitter` -- and neither do the python, ruby or xrc columns.

    Determinism: no wall-clock value is written, and every collection is ordered by
    std::map / std::set.
*/

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <wx/log.h>       // wxLogStderr
#include <wx/wfstream.h>  // wxFFile

#include "supported_matrix.h"

#include "gen_enums.h"     // GenLang, map_GenNames
#include "kwx_evidence.h"  // KwxEntry, LoadKwxEvidence
#include "node_creator.h"  // NodeCreation
#include "node_decl.h"     // NodeDeclaration

// Phase 7 column order: the C++ baseline, the two native emitters, the six kwx FFI languages and
// the XRC writer.
static constexpr std::array<std::string_view, 10> MATRIX_COLUMNS = {
    "c++", "python", "ruby", "fortran", "go", "julia", "lua", "rust", "typescript", "xrc"
};

// Phase 7 matrix states. The vocabulary is retained unchanged, but a surface manifest records
// only that a binding declares a class, so after Phase 4 a derived cell is `verified-emitter`
// (the language's manifest declares the class), `unknown` (a generator declares the class, no
// manifest entry) or `absent` (no generator declares the class). No other state is reachable, and
// none is invented here.
static constexpr std::array<std::string_view, 8> STATES = { "verified-emitter", "verified-port",
                                                            "binding-missing",  "xrc-missing",
                                                            "handler-missing",  "absent",
                                                            "not-generated",    "unknown" };

using ClassSet = std::set<std::string, std::less<>>;
using RoleSet = std::set<std::string, std::less<>>;
using ClassRoles = std::map<std::string, RoleSet, std::less<>>;

// class -> role -> set of FFI languages whose evidence covers the pair. A surface manifest has no
// role vocabulary, so this map stays empty today; it is kept so role-level evidence can return
// without restructuring the matrix.
using EvidenceRoles = std::map<std::string, std::set<std::string, std::less<>>, std::less<>>;
using EvidencePairs = std::map<std::string, EvidenceRoles, std::less<>>;

// class -> set of FFI languages whose surface manifest declares the class. This is the evidence
// the matrix actually uses: a manifest records classes, not role pairs.
using ClassLanguages = std::map<std::string, std::set<std::string, std::less<>>, std::less<>>;

// A single (column, class, role) matrix position. Grouped into a struct so the three
// string_views cannot be passed to DeriveMatrixState in the wrong order.
struct MatrixCellKey
{
    std::string_view column;
    std::string_view wx_class;
    std::string_view role;
};

// One output line of the pair-level table. Every cell is a matrix state; there is no blank.
struct MatrixRow
{
    std::string wx_class;
    std::string role;
    std::array<std::string, MATRIX_COLUMNS.size()> states;
    int emitter_count {};
};

// Loads the six binding-surface manifests from `directory` and indexes the classes they declare:
// class -> languages, plus class -> role -> languages for any role-level evidence (none today).
// The evidence module skips a manifest that is missing, unparsable or reports `errors` greater
// than zero, so every class returned here is one the binding declares. A directory with no
// readable manifest yields no entries, which claims no capability rather than failing the whole
// matrix.
static void LoadEvidence(const std::string& directory, EvidencePairs& evidence,
                         ClassLanguages& class_languages)
{
    for (const KwxEntry& entry: LoadKwxEvidence(directory))
    {
        if (entry.state != "verified")
        {
            continue;
        }

        // Recorded for every entry regardless of `roles`: the manifest declares the class, and
        // that declaration is the class-level evidence a `---` row derives `verified-emitter`
        // from.
        class_languages[entry.wx_class].emplace(entry.lang);

        EvidenceRoles& class_roles = evidence[entry.wx_class];
        for (const std::string& role_name: entry.roles)
        {
            class_roles[role_name].emplace(entry.lang);
        }
    }
}

// Adds every generator declaration that is not an interface. Interfaces (validators, settings,
// foldering helpers) have NodeDeclarations but implement no generator.
static void AddGeneratorClasses(ClassSet& classes)
{
    const NodeDeclarationArray& declarations = NodeCreation.get_NodeDeclarationArray();

    for (const auto& name_entry: GenEnum::map_GenNames)
    {
        const size_t index = static_cast<size_t>(name_entry.first);
        if (index >= declarations.size())
        {
            continue;
        }

        const NodeDeclaration* declaration = declarations[index];
        if (declaration == nullptr || declaration->is_Type(GenEnum::type_interface))
        {
            continue;
        }

        classes.emplace(declaration->get_DeclName());
    }
}

// Resolves one matrix cell from the evidence tables. Precedence:
//   1. `verified-emitter` when role-level evidence covers the (class, role, column);
//   2. `verified-emitter` when the row is the class-level `---` row and the class's language set
//      (built from the surface manifests) contains the column -- the binding declares the class,
//      so it can emit it, even without role-level evidence;
//   3. `absent` when no generator declares the class (it cannot be built at all);
//   4. `unknown` otherwise -- a declared class with no manifest entry, which covers every FFI
//      column without an entry and the C++/Python/Ruby/XRC columns, none of which has a
//      manifest (so step 2 can never fire for them).
// `verified-port` is unreachable: no coverage report or drive log carries it any more.
static std::string DeriveMatrixState(const MatrixCellKey& key, const ClassSet& generator_classes,
                                     const EvidencePairs& evidence,
                                     const ClassLanguages& class_languages)
{
    const EvidencePairs::const_iterator class_iter = evidence.find(key.wx_class);
    if (class_iter != evidence.end())
    {
        const EvidenceRoles::const_iterator role_iter = class_iter->second.find(key.role);
        if (role_iter != class_iter->second.end() &&
            role_iter->second.contains(std::string(key.column)))
        {
            return "verified-emitter";
        }
    }

    // A `---` row is a class with no role rows. The surface manifest still tells us the binding
    // declares the class, which is enough for a class-level `verified-emitter`.
    if (key.role == "---")
    {
        const ClassLanguages::const_iterator lang_iter = class_languages.find(key.wx_class);
        if (lang_iter != class_languages.end() &&
            lang_iter->second.contains(std::string(key.column)))
        {
            return "verified-emitter";
        }
    }

    if (!generator_classes.contains(key.wx_class))
    {
        return "absent";
    }

    return "unknown";
}

static size_t GetStateIndex(std::string_view state)
{
    const std::array<std::string_view, STATES.size()>::const_iterator iter =
        std::ranges::find(STATES, state);
    return static_cast<size_t>(std::distance(STATES.begin(), iter));
}

bool WriteSupportedMatrix(const std::string& path)
{
    // The capability evidence is the directory holding the six `<lang>_surface.json` manifests.
    const std::string evidence_directory = "C:/rwCode/rwKeyCode/.ttd";

    ClassSet generator_classes;
    AddGeneratorClasses(generator_classes);

    EvidencePairs evidence;
    ClassLanguages class_languages;
    LoadEvidence(evidence_directory, evidence, class_languages);

    ClassSet classes = generator_classes;
    ClassRoles roles;

    // The row universe is the compiled generator declarations unioned with the evidence entries.
    // A surface manifest has no role vocabulary, so `roles` stays empty and every evidence class
    // gets a single `---` row; `class_languages` carries the class-level evidence instead.
    for (const auto& class_entry: evidence)
    {
        classes.emplace(class_entry.first);

        RoleSet& class_roles = roles[class_entry.first];
        for (const auto& role_entry: class_entry.second)
        {
            class_roles.emplace(role_entry.first);
        }
    }

    std::vector<MatrixRow> rows;
    size_t no_role_classes = 0;

    for (const std::string& class_name: classes)
    {
        const ClassRoles::const_iterator roles_iter = roles.find(class_name);
        if (roles_iter == roles.end() || roles_iter->second.empty())
        {
            MatrixRow no_role_row;
            no_role_row.wx_class = class_name;
            no_role_row.role = "---";

            // A class with no role row still needs a state in every column: it is a class the
            // matrix must account for, not a blank. Today every evidence class is such a row,
            // because a surface manifest carries no role vocabulary.
            for (size_t index = 0; index < MATRIX_COLUMNS.size(); ++index)
            {
                no_role_row.states[index] =
                    DeriveMatrixState({ MATRIX_COLUMNS[index], class_name, "---" },
                                      generator_classes, evidence, class_languages);
            }

            rows.emplace_back(std::move(no_role_row));
            ++no_role_classes;
            continue;
        }

        for (const std::string& role_name: roles_iter->second)
        {
            MatrixRow matrix_row;
            matrix_row.wx_class = class_name;
            matrix_row.role = role_name;

            for (size_t index = 0; index < MATRIX_COLUMNS.size(); ++index)
            {
                std::string state =
                    DeriveMatrixState({ MATRIX_COLUMNS[index], class_name, role_name },
                                      generator_classes, evidence, class_languages);

                if (state == "verified-emitter")
                {
                    ++matrix_row.emitter_count;
                }
                matrix_row.states[index] = std::move(state);
            }

            rows.emplace_back(std::move(matrix_row));
        }
    }

    std::array<std::array<size_t, STATES.size()>, MATRIX_COLUMNS.size()> counts {};
    for (const MatrixRow& matrix_row: rows)
    {
        for (size_t index = 0; index < matrix_row.states.size(); ++index)
        {
            const std::string& state = matrix_row.states[index];
            if (state.empty())
            {
                continue;
            }

            const size_t state_index = GetStateIndex(state);
            if (state_index < STATES.size())
            {
                ++counts[index][state_index];
            }
        }
    }

    std::string markdown;
    markdown.reserve(128U * 1024U);

    markdown += "# kwx supported matrix (full surface, nine languages + XRC)\n\n";
    markdown += "Generated by `wxUiEditor --gen_supported`; do not edit by hand.\n\n";

    markdown += "| field | value |\n|---|---|\n";
    markdown += "| sources | generator library + `C:/rwKeyCode/.ttd/<lang>_surface.json` manifests "
                "|\n";
    markdown += std::format("| classes (generator + evidence) | {} |\n", classes.size());
    markdown += std::format("| `(class, role)` pairs | {} |\n", rows.size() - no_role_classes);
    markdown += std::format("| classes with no role row (`---`) | {} |\n", no_role_classes);
    markdown += std::format("| generator classes | {} |\n", generator_classes.size());

    markdown += "| matrix states |";
    for (const std::string_view state: STATES)
    {
        markdown += std::format(" `{}`", state);
    }
    markdown += " |\n\n";

    markdown += "Rows are `(class, role)` pairs. The row universe is the union of the compiled "
                "generator declarations\n";
    markdown += "and the classes the `C:/rwKeyCode/.ttd/<lang>_surface.json` manifests declare; a "
                "class no language declares\n";
    markdown += "is `absent`, never blank. `verified-emitter` requires the language's surface "
                "manifest to declare the\n";
    markdown += "class (or, for a role row, a role-level entry); the manifests are the sole "
                "evidence source, so a pair\n";
    markdown += "with no entry is `unknown`. `verified-port` is no longer derivable. The C++ "
                "column is the driven\n";
    markdown += "baseline: no manifest exists for it, so it never claims `verified-emitter` -- and "
                "neither do the\n";
    markdown += "python, ruby or xrc columns.\n\n";

    markdown += "## Counts per state per language\n\n| language |";
    for (const std::string_view state: STATES)
    {
        markdown += std::format(" {} |", state);
    }
    markdown += " total |\n|---|---|";
    for (size_t index = 0; index < STATES.size(); ++index)
    {
        markdown += "---|";
    }
    markdown += "\n";

    for (size_t index = 0; index < MATRIX_COLUMNS.size(); ++index)
    {
        markdown += std::format("| {} |", MATRIX_COLUMNS[index]);
        size_t total = 0;
        for (const size_t count: counts[index])
        {
            markdown += std::format(" {} |", count);
            total += count;
        }
        markdown += std::format(" {} |\n", total);
    }

    markdown += "\n## Verified-emitter in all six kwx languages (ratchet)\n\n";
    std::vector<std::string> ratchet_pairs;
    for (const MatrixRow& matrix_row: rows)
    {
        if (matrix_row.emitter_count == 6)
        {
            ratchet_pairs.emplace_back(matrix_row.wx_class + "." + matrix_row.role);
        }
    }

    if (ratchet_pairs.empty())
    {
        markdown += "None. No `(class, role)` pair is `verified-emitter` in all six kwx "
                    "languages yet.\n";
    }
    else
    {
        for (const std::string& pair_name: ratchet_pairs)
        {
            markdown += std::format("- `{}`\n", pair_name);
        }
    }

    markdown += "\n## Matrix\n\n| class | role |";
    for (const std::string_view column: MATRIX_COLUMNS)
    {
        markdown += std::format(" {} |", column);
    }
    markdown += "\n|---|---|";
    for (size_t index = 0; index < MATRIX_COLUMNS.size(); ++index)
    {
        markdown += "---|";
    }
    markdown += "\n";

    for (const MatrixRow& matrix_row: rows)
    {
        markdown += std::format("| {} | {} |", matrix_row.wx_class, matrix_row.role);
        for (const std::string& state: matrix_row.states)
        {
            markdown += std::format(" `{}` |", state);
        }
        markdown += "\n";
    }

    wxFFile file(wxString::FromUTF8(path), "wb");
    if (!file.IsOpened())
    {
        wxLogStderr(nullptr).LogText(wxString("--gen_supported: cannot write ") +
                                     wxString::FromUTF8(path));
        return false;
    }

    if (file.Write(markdown.data(), markdown.size()) != markdown.size())
    {
        wxLogStderr(nullptr).LogText(wxString("--gen_supported: short write to ") +
                                     wxString::FromUTF8(path));
        return false;
    }

    return file.Close();
}
