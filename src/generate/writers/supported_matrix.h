/////////////////////////////////////////////////////////////////////////////
// Purpose:   Write the full kwx capability matrix (.private/kwxSupported.md)
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <string>

// Writes the Phase 7 capability matrix for the full generator surface to `path`.
//
// Rows are `(class, role)` pairs -- never one collapsed cell per class. The class list is the
// generator library (every generator declaration except interfaces), unioned with the classes
// named by `src/generate/kwx_verified.json`.
//
// Columns are `c++`, `python`, `ruby`, the six kwx FFI languages and `xrc`. Every cell is one of
// `verified-emitter`, `verified-port`, `binding-missing`, `xrc-missing`, `handler-missing`,
// `absent`, `not-generated` or `unknown` -- never blank. After Phase 4 only `verified-emitter`
// (a `kwx_verified.json` entry covers the pair), `unknown` (a generator declares the class, no
// evidence) and `absent` (no generator declares it) can be derived.
//
// The output is deterministic: it is derived only from the checked-in `kwx_verified.json` and the
// compiled generator list, and every collection is written in sorted order.
//
// Returns false only when the file cannot be written. A missing or unparsable
// `kwx_verified.json` yields no evidence, which claims no capability rather than failing.
[[nodiscard]] bool WriteSupportedMatrix(const std::string& path);
