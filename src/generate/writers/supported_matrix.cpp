/////////////////////////////////////////////////////////////////////////////
// Purpose:   Write the full kwx capability matrix (.private/kwxSupported.md)
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

/*
    The matrix is generated output: it joins checked-in sources and must never be hand-edited
    (Cross-Phase Constraints).

        1. the compiled generator library -- every generator declaration, so classes that are
           not used by quick.wxui still appear;
        2. src/generate/kwx_verified.json -- the sole capability evidence: one entry per
           language, class and role a passing drive actually exercised.

    An evidence entry is the only source of `verified-emitter`. For an FFI column with no entry
    the cell is `unknown` when a generator declares the class and `absent` when none does; the
    same `unknown`/`absent` rule covers the C++ baseline, the two native emitters and XRC, none
    of which record evidence. Nothing here invents a state, and `verified-port` is never
    derived: there is no coverage report and no drive log for it to read.

    Phase 7 column set: c++, python, ruby, fortran, go, julia, lua, rust, typescript, xrc.
    States: verified-emitter, verified-port, binding-missing, xrc-missing, handler-missing,
    absent, not-generated, unknown. The vocabulary is unchanged, but after Phase 4 only
    `verified-emitter`, `unknown` and `absent` can be derived.

    The C++ column is the driven baseline: it has no kwx_verified.json entry, so it never claims
    `verified-emitter`.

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

// Phase 7 matrix states. The vocabulary is retained unchanged, but `kwx_verified.json` records
// only a passing drive, so after Phase 4 a derived cell is `verified-emitter` (evidence covers
// the pair), `unknown` (a generator declares the class, no evidence) or `absent` (no generator
// declares the class). No other state is reachable, and none is invented here.
static constexpr std::array<std::string_view, 8> STATES = { "verified-emitter", "verified-port",
                                                            "binding-missing",  "xrc-missing",
                                                            "handler-missing",  "absent",
                                                            "not-generated",    "unknown" };

using ClassSet = std::set<std::string, std::less<>>;
using RoleSet = std::set<std::string, std::less<>>;
using ClassRoles = std::map<std::string, RoleSet, std::less<>>;

// class -> role -> set of FFI languages whose `kwx_verified.json` entry covers the pair.
using EvidenceRoles = std::map<std::string, std::set<std::string, std::less<>>, std::less<>>;
using EvidencePairs = std::map<std::string, EvidenceRoles, std::less<>>;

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

// Loads `src/generate/kwx_verified.json` and indexes the pairs it records: class -> role ->
// languages. Only a `verified` entry counts -- the evidence module never invents a pass, so an
// entry is the only thing that can make a cell `verified-emitter`. A missing or unparsable file
// yields no entries, which claims no capability rather than failing the whole matrix.
static void LoadEvidence(const std::string& file_path, EvidencePairs& evidence)
{
    for (const KwxEntry& entry: LoadKwxEvidence(file_path))
    {
        if (entry.state != "verified")
        {
            continue;
        }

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

// Resolves one matrix cell from the evidence table. Precedence:
//   1. `verified-emitter` when a `kwx_verified.json` entry covers the (class, role, column);
//   2. `absent` when no generator declares the class (it cannot be built at all);
//   3. `unknown` otherwise -- a declared class with no evidence entry, which covers every
//      FFI column with no entry and the C++/Python/Ruby/XRC columns, none of which record
//      evidence.
// `verified-port` is unreachable: no coverage report or drive log carries it any more.
static std::string DeriveMatrixState(const MatrixCellKey& key, const ClassSet& generator_classes,
                                     const EvidencePairs& evidence)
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
    const std::string evidence_path = "src/generate/kwx_verified.json";

    ClassSet generator_classes;
    AddGeneratorClasses(generator_classes);

    EvidencePairs evidence;
    LoadEvidence(evidence_path, evidence);

    ClassSet classes = generator_classes;
    ClassRoles roles;

    // The row universe is the compiled generator declarations unioned with the evidence entries.
    // Roles exist only where `kwx_verified.json` records them: no coverage report contributes any
    // vocabulary any more, so a generator class with no evidence gets a single `---` row.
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
            // matrix must account for, not a blank.
            for (size_t index = 0; index < MATRIX_COLUMNS.size(); ++index)
            {
                no_role_row.states[index] =
                    DeriveMatrixState({ MATRIX_COLUMNS[index], class_name, "---" },
                                      generator_classes, evidence);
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
                                      generator_classes, evidence);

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
    markdown += "| sources | generator library + `src/generate/kwx_verified.json` |\n";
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
    markdown += "and the `src/generate/kwx_verified.json` entries; a class no language declares "
                "is `absent`,\n";
    markdown += "never blank. `verified-emitter` requires a `src/generate/kwx_verified.json` "
                "entry for the pair;\n";
    markdown += "`src/generate/kwx_verified.json` is the sole evidence source after Phase 4, so a "
                "pair with no entry is\n";
    markdown += "`unknown`. `verified-port` is no longer derivable. The C++ column is the driven "
                "baseline: it has no\n";
    markdown += "`kwx_verified.json` entry, so it never claims `verified-emitter`.\n\n";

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
