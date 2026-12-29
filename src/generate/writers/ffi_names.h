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
[[nodiscard]] std::string DefaultVarName(const Node* node);

// The local-variable name of a node: its `var_name` when set, otherwise DefaultVarName().
[[nodiscard]] std::string NodeVarName(const Node* node, GenLang language);

// The name the emitted code uses for a node's wrapper local, made unique within its form.
//
// Two nodes can share the default `var_name` (wxStaticText is `m_staticText`, so every static text
// whose author left the name alone spells the same local). In C++ that is harmless -- the emitters
// write class members -- but every kwx lane writes one function scope, so the second declaration is
// a redefinition (TypeScript `Cannot redeclare block-scoped variable`, Go `no new variables on left
// side of :=`, Fortran a duplicate declaration). ProjectHandler::FixDuplicateVarNames() skips a
// value that still equals its property default, so a project authored with default names keeps the
// collision.
//
// The walk is pre-order over the form's tree -- the order GenConstruction() emits -- so the first
// node to claim a name keeps it and later duplicates become `<stem>2`, `<stem>3`, ... The same node
// always resolves to the same name, so a construction line and every later reference agree.
[[nodiscard]] std::string FfiLocalName(const Node* node, GenLang language);

// The wx class a node actually constructs, as a "wx"-prefixed name. A book page is not a
// wxWidgets class at all: CreateMockup() builds a wxPanel and AddPage()s it, and the C++ emitter's
// DetermineClassName() returns "wxPanel" for it (code.cpp:988). The kwxFFI lanes need the same
// substitution because the Fortran emitter derives the wrapper module and derived-type name from
// the class, and neither `book_page` nor `bookpage_t` exists in kwxFortran.
[[nodiscard]] std::string GetFfiDeclClass(Node* node);

// True for the pseudo toolbar children (auitool, toolSeparator, auitool_stretchable, ...). None of
// them is a wxWidgets class: each emits a single call on its parent toolbar (AddTool, AddSeparator,
// AddStretchSpacer, ...), so it constructs no wrapper of its own and neither a module
// (`use auitool`) nor a derived type (`type(auitool_t)`) can be derived from its declaration name.
[[nodiscard]] bool IsFfiToolBarChild(const Node* node);

// True for the pseudo wxInfoBar child (`infobar_btn`). It is not a wxWidgets class either: its
// construction emits a single AddButton() call on the parent wxInfoBar, so it declares no wrapper
// local of its own and neither a module (`use infobar_btn`) nor a derived type
// (`type(infobar_btn_t)`) can be derived from its declaration name.
[[nodiscard]] bool IsFfiInfoBarChild(const Node* node);

// True for the pseudo wxRibbonButtonBar / wxRibbonGallery children (`ribbonButton`,
// `ribbonGalleryItem`). Neither is a wxWidgets class: each emits a single AddButton()/Append() call
// on its parent bar or gallery, so it declares no wrapper local of its own and neither a module
// (`use ribbon_button`, `use ribbon_gallery_item`) nor a derived type (`type(ribbonbutton_t)`) can
// be derived from its declaration name.
[[nodiscard]] bool IsFfiRibbonChild(const Node* node);

// Go: the expression naming the generated state struct's form field. A wxDialog form puts its
// window in `state.dialog`, every other form in `state.frame` (gen_go.cpp writes both fields).
[[nodiscard]] std::string GetGoFormReceiver(Node* form);

// The wrapper expression naming a container's *content window*, for the six kwxFFI lanes.
//
// Only wxCollapsiblePane has one: its children and their sizer belong to the panel
// wxCollapsiblePane::GetPane() returns, which is the indirection the C++-family emitter spells in
// ValidParentName() (code.cpp:1209) and get_ParentName() (gen_common.cpp:233). A child parented to
// the pane itself (`pane.SetSizerAndFit(...)`, `wx.NewStaticText(pane.Ptr(), ...)`) compiles and
// runs but lays out into wxControl, not the collapsible panel, so every lane must route through
// this expression instead. Returns the container's own local for a container with no content
// window.
//
// The result is a *receiver object* (usable for a method call) except for GenLang::go, whose
// GetPane() already yields the raw handle the factories take; the per-language parent-ref helpers
// below adapt it to their factory argument.
[[nodiscard]] std::string GetFfiContentWindowRef(const Node* container, GenLang language);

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
