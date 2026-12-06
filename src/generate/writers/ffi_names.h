/////////////////////////////////////////////////////////////////////////////
// Purpose:   Identifier and form-name spellings shared by the six kwxFFI emitters
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "gen_enums.h"  // GenLang

class Node;

// Identifier spellings derived from the form's output filename. `quick_mainframe` gives
// snake "quick_main_frame", pascal "QuickMainFrame", camel "quickMainFrame"; `quick_dlg` gives
// snake "quick_dialog", pascal "QuickDialog" (the C3 acceptance spelling).
struct FfiFormInfo
{
    std::string basename;     // raw output basename, e.g. quick_mainframe
    std::string snake;        // quick_main_frame
    std::string pascal_name;  // QuickMainFrame
    std::string camel;        // quickMainFrame
};

// Derives the C3 names from the output path configured for the form. Falls back to the form's
// class name when the project has no per-language file property yet.
[[nodiscard]] FfiFormInfo GetFfiFormInfo(Node* form, GenLang language);

// Splits an identifier on '_', '-', '.', and case boundaries, then expands the two spellings the
// C3 table treats as compound identifiers (`mainframe` -> main/frame, `dlg` -> dialog).
[[nodiscard]] std::vector<std::string> SplitTokens(std::string_view name);

// Joins tokens with '_', e.g. { "quick", "main", "frame" } -> "quick_main_frame".
[[nodiscard]] std::string JoinSnake(const std::vector<std::string>& tokens);

// Joins tokens as PascalCase, e.g. { "quick", "main", "frame" } -> "QuickMainFrame".
[[nodiscard]] std::string JoinPascal(const std::vector<std::string>& tokens);

// True for the languages whose locals are snake_case (Julia, LuaJIT, Rust, Fortran).
[[nodiscard]] bool IsSnakeLanguage(GenLang language);

// Converts a property or class name to the language's local-variable spelling: snake_case for a
// snake language, camelCase otherwise.
[[nodiscard]] std::string MakeIdentifier(std::string_view raw_name, GenLang language);

// The class-name-based local a node uses when it has no `var_name` property.
[[nodiscard]] std::string DefaultVarName(Node* node);

// The local-variable name of a node: its `var_name` when set, otherwise DefaultVarName().
[[nodiscard]] std::string NodeVarName(Node* node, GenLang language);

// Go: the expression naming the generated state struct's form field. A wxDialog form puts its
// window in `state.dialog`, every other form in `state.frame` (gen_go.cpp writes both fields).
[[nodiscard]] std::string GetGoFormReceiver(Node* form);

// Go: the native handle expression a child window is parented to, e.g. "state.frame.Ptr()".
[[nodiscard]] std::string GetGoParentRef(Node* child);

// TypeScript: the local variable naming the form's window object. A wxDialog form uses
// `dialog`, a wxWizard `wizard`, and every other form `frame` (gen_typescript.cpp emits the
// matching `const <name> = createWx...(...)!` declaration).
[[nodiscard]] std::string GetTypeScriptFormVar(Node* form);

// TypeScript: the native handle expression a child window is parented to, e.g. "frame.ptr".
[[nodiscard]] std::string GetTypeScriptParentRef(Node* child);

// Rust: the local variable naming the form's window object. A wxDialog form uses `dialog`, every
// other form `frame` (gen_rust.cpp emits the matching `let <name> = Frame::new(...)`).
[[nodiscard]] std::string GetRustFormVar(Node* form);

// Julia: the local variable naming the form's window object. A wxDialog form uses `dialog`, every
// other form `frame` (gen_julia.cpp emits the matching `frame = wxFrame(...)` assignment).
[[nodiscard]] std::string GetJuliaFormVar(Node* form);

// Julia: the wrapper object a child window is parented to, e.g. "frame". The Julia factories take
// the parent wrapper (`Union{wxWindow, Nothing}`), not its `ptr`, so no accessor is appended.
[[nodiscard]] std::string GetJuliaParentRef(Node* child);

// Fortran: the local naming the form's window object ("form_window"). The generated entry declares
// it as a derived-type handle and assigns it from the wrapper factory; `form = form_window%ptr`
// returns it to the C caller.
[[nodiscard]] std::string GetFortranFormVar(Node* form);

// Fortran: the wrapper object a child window is parented to. Every kwxFortran factory takes the
// parent wrapper (`class(wxwindow_t)`), not its `ptr`.
[[nodiscard]] std::string GetFortranParentRef(Node* child);

// Rust: the parent expression a child window is constructed with, e.g. "&frame". The kwxRust
// constructors take `&impl WxWindow`, so the wrapper object itself is passed by reference.
[[nodiscard]] std::string GetRustParentRef(Node* child);

// LuaJIT: the local naming the form's window object. A wxDialog form uses `dialog`, every other
// form `frame` (gen_luajit.cpp emits the `local <name> = wx_classes.wxXxx.Create(...)` entry and
// returns it).
[[nodiscard]] std::string GetLuaJITFormVar(Node* form);

// LuaJIT: the wrapper object a child window is parented to, e.g. "frame". Every kwxFFI LuaJIT
// factory takes the parent wrapper and unwraps it with `_H.ptr(parent)` inside the module, so no
// accessor is appended.
[[nodiscard]] std::string GetLuaJITParentRef(Node* child);
