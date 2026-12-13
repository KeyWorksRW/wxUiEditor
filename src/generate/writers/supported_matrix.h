/////////////////////////////////////////////////////////////////////////////
// Purpose:   Write the full kwx capability matrix to a caller-supplied path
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
// declared by the six binding-surface manifests under `C:/rwCode/rwKeyCode/.ttd`.
//
// Columns are `c++`, `python`, `ruby`, the six kwx FFI languages and `xrc`. Every cell is one of
// `verified-emitter`, `verified-port`, `binding-missing`, `xrc-missing`, `handler-missing`,
// `absent`, `not-generated` or `unknown` -- never blank. After Phase 4 only `verified-emitter`
// (a surface manifest declares the class), `unknown` (a generator declares the class, no
// evidence) and `absent` (no generator declares it) can be derived.
//
// The output is deterministic: it is derived only from the surface manifests and the
// compiled generator list, and every collection is written in sorted order.
//
// Returns false only when the file cannot be written. Missing manifests yield no evidence, which
// claims no capability rather than failing.
[[nodiscard]] bool WriteSupportedMatrix(const std::string& path);
