/////////////////////////////////////////////////////////////////////////////
// Purpose:   Common code generation functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "base_generator.h"              // BaseGenerator -- Base Generator class
#include "code.h"                        // Code -- Helper class for generating code
#include "wxue_namespace/wxue_string.h"  // wxue::string

class Node;

class wxPropertyGridEvent;

class FontProperty;

// Common component functions

// Places the string in wxString::FromUTF8(), adds C++ escapes around any characters the
// compiler wouldn't accept as a normal part of a string, and wraps it in a translation call if
// prop_internationalize is set. wxGetTranslation() is used when the string also needs
// wxString::FromUTF8(), because wxWidgets 3.3's _() only accepts a string literal; otherwise _() is
// used. The translation wrapper is omitted if the string contains no alphabetic characters (e.g.
// "123", "%%", "1,000").
//
// Will return "wxEmptyString" if prop_name is empty.
wxue::string GenerateQuotedString(const wxue::string& str);

// Insert a required include file into either src or hdr set (depending on prop_class_access)
void InsertGeneratorInclude(Node* node, const std::string& include, std::set<std::string>& set_src,
                            std::set<std::string>& set_hdr);

// This is *NOT* the same as get_NodeName() -- this will handle wxStaticBox and
// wxCollapsiblePane parents as well as "normal" parents
wxue::string get_ParentName(Node* node, GenLang language);

// Go: emits ", <id>" -- the id argument every `wx.NewXxx(parent, id, ...)` factory takes.
void GenGoWindowIdArg(Code& code);

// Go: the factory name for a wx class, e.g. "wx.NewStaticText". Falls back to the bare class name
// when it has no `wx` prefix.
[[nodiscard]] std::string GetGoFactoryName(std::string_view wx_class);

// Go: emits ", <left>, <top>, <width>, <height>, <style>" -- the trailing factory arguments. An
// unset position uses -1, and an unset style emits `default_style`. A non-form control with no
// explicit size falls back to its minimum_size, because a control inside a sizer that is
// constructed at zero size never shows; a form keeps -1, -1 so wxWidgets chooses the size.
void GenGoWindowPosSizeStyleArgs(Code& code, std::string_view default_style);

// Go: emits the two statements that add `item` to `sizer`: a `NAME := wx.NewSizerFlags(prop)`
// local, the flag chain terminals (`.Expand()`, `.Border(...)`, ...), then
// `sizer.AddWindowFlags(item.Ptr(), NAME.Ptr())` (or AddSizerFlags for a sizer item). kwxGO's
// Add*Flags take a built wxSizerFlags handle, so the flags cannot be inlined the way the other
// languages' `Add(item, wxSizerFlags())` form allows.
void GenGoSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer);

// TypeScript: the module-level factory for a wx class, e.g. "createWxStaticText". Falls back to
// the bare class name when it has no `wx` prefix.
[[nodiscard]] std::string GetTypeScriptFactoryName(std::string_view wx_class);

// TypeScript: emits ", left, top, width, height, style" -- the trailing factory arguments. An
// unset position uses -1, and an unset style emits `default_style`. A non-form control with no
// explicit size falls back to its minimum_size so it is not constructed at zero size.
// `bigint_style` wraps the style in BigInt(...), which the factories that declare a `bigint`
// style parameter require.
void GenTypeScriptWindowPosSizeStyleArgs(Code& code, std::string_view default_style,
                                         bool bigint_style = false);

// TypeScript: emits the single statement that adds `item` to `sizer`:
// `sizer.AddWindow(item.ptr, proportion, flag, border, null)` -- or AddSizer for a sizer item,
// AddSpacer for a spacer. kwxTypeScript's sizer methods take plain numbers, so the flags are
// joined into an expression and the border is passed as the border size.
void GenTypeScriptSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer);

// Rust: the wrapper type for a wx class, e.g. "StaticText". Falls back to the bare class name
// when it has no `wx` prefix.
[[nodiscard]] std::string GetRustFactoryName(std::string_view wx_class);

// Rust: a wx flag value ("wxEXPAND", "wxOK|wxCANCEL") rewritten as the wrapper's constant
// functions joined with ` | ` ("constants::EXPAND()"). Returns "0" when no flag is set.
[[nodiscard]] std::string GetRustFlagExpression(Node* node, std::string_view wx_flags);

// Rust: emits `let <form_var> = <class>::new(&NO_PARENT, "title");` for a top-level form. When the
// form declares a non-default position or size, `new_full` is used instead, spelling the wrapper's
// `wx::support::Rect`; `default_style` ("DEFAULT_FRAME_STYLE"/"DEFAULT_DIALOG_STYLE") is the style
// the full builder receives when the form sets none.
void GenRustFormCtor(Code& code, std::string_view class_type, std::string_view default_style);

// Rust: emits the single statement that adds `item` to `sizer`:
// `sizer.add_window(&item, proportion, flag, border, std::ptr::null_mut());` -- or add_sizer for a
// sizer item. The kwxRust Sizer methods take plain integers and `&impl WxWindow`.
void GenRustSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer);

// Julia: a wx flag value ("wxEXPAND", "wxOK|wxCANCEL") rewritten as the wrapper's constant
// functions joined with ` | ` ("KwxFFI.EXPAND()"). Returns an empty string when no flag is set.
[[nodiscard]] std::string GetJuliaFlagExpression(Node* node, std::string_view wx_flags);

// Julia: the wrapper spelling of a node's id, e.g. `KwxFFI.ID_ANY()`. The kwxFFI Julia constants
// are zero-argument functions in the KwxFFI submodule.
[[nodiscard]] std::string GetJuliaIdExpression(Node* node);

// Julia: emits ", left, top, width, height, style" -- the trailing factory arguments. An unset
// position uses -1, and an unset style emits `default_style`, which may itself be "0". A
// non-form control with no explicit size falls back to its minimum_size so it is not constructed
// at zero size; a form keeps -1, -1 so wxWidgets chooses the size.
void GenJuliaWindowPosSizeStyleArgs(Code& code, std::string_view default_style);

// Julia: emits the single statement that adds `item` to `sizer`:
// `add_window!(sizer, item, proportion, flag, border, C_NULL)` -- or add_sizer! for a sizer item.
// kwxJulia takes the receiver first and the border as a separate integer argument.
void GenJuliaSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer);

// Fortran: the wrapper spelling of a node's id, e.g. `wxID_ANY()`. kwxFortran's constants are
// zero-argument module functions (wx/kwxffi_global.f90).
[[nodiscard]] std::string GetFortranIdExpression(Node* node);

// Fortran: a wx flag value ("wxEXPAND", "wxOK|wxCANCEL") rewritten as the wrapper's constant
// functions combined with `ior(...)` -- Fortran has no bitwise-or operator. Returns an empty string
// when no flag is set. The Code supplies the constant spelling; no node is needed.
[[nodiscard]] std::string GetFortranFlagExpression(const Code& code, std::string_view wx_flags);

// Fortran: emits ", left, top, width, height, style" -- the trailing factory arguments. An unset
// position uses -1, an unset style emits `default_style` (which may be "0"), and a non-form
// control with no explicit size falls back to its minimum_size (matching
// GenJuliaWindowPosSizeStyleArgs). `style_is_long` wraps the style in `int(..., kind=c_long)` for
// the wrappers whose style dummy is integer(c_long) (wxSlider, wxMenuItem).
void GenFortranWindowPosSizeStyleArgs(Code& code, std::string_view default_style,
                                      bool style_is_long = false);

// Fortran: emits `call wx_sizer_add_window(sizer, item, proportion, flag, border, c_null_ptr)` --
// or wx_sizer_add_sizer for a sizer item. The receiver is first and the border is a separate
// integer.
void GenFortranSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer);

// LuaJIT: a wx flag value ("wxEXPAND", "wxOK|wxCANCEL") rewritten as the `wx` module constants
// joined with ` + ` ("wx.EXPAND + wx.ALL"). Lua has no bitwise-or operator, so a mask is summed
// instead. Returns an empty string when no flag is set.
[[nodiscard]] std::string GetLuaJITFlagExpression(Node* node, std::string_view wx_flags);

// LuaJIT: the wrapper spelling of a node's id, e.g. `wx.ID_ANY`.
[[nodiscard]] std::string GetLuaJITIdExpression(Node* node);

// LuaJIT: emits `, left, top, width, height, style` -- the trailing factory arguments. An unset
// position uses -1, and an unset style emits `default_style`, which may itself be "0". A non-form
// control with no explicit size falls back to its minimum_size so it is not constructed at zero
// size; a form keeps -1, -1 so wxWidgets chooses the size.
void GenLuaJITWindowPosSizeStyleArgs(Code& code, std::string_view default_style);

// LuaJIT: emits `sizer:AddWindow(item, proportion, flag, border, nil)` -- or `:AddSizer` for a
// sizer item. The kwxLuaJIT sizer methods take a plain numeric flag mask and a separate border
// size, and they unwrap the wrapper argument themselves.
void GenLuaJITSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer);

// Returns true when the project targets C++ wxWidgets 3.3.0 or later. In that case generated
// code must use std:: containers, because the wxWidgets container classes are legacy there.
bool UseStdContainers();

// Used for controls that need to call SetBitmap(bitmap). Returns true if wxVector/std::vector
// generated.
//
// Set is_single to true for a non-button control.
bool GenBtnBitmapCode(Node* node, wxue::string& code, bool is_single = false);

// Converts bitmap property into code. Code is set to wxNullBitmap if no bitmap. Art will
// return either a bitmap or an image if scaling is requested. XPM returns wxImage and HDR
// returns wxueImage() (which is a wxImage). pDpiWindow is the name of the window
// to use for wxBitmapBundle::GetBitmapFrom()
wxue::string GenerateBitmapCode(const wxue::string& description);

// Generates the code necessary to create a wxBitmapBundle used to pass as an argument to a
// function, or the start of a code block containing: { wxVector<wxBitmap> bitmaps;
//
// std::vector<wxBitmap> is generated instead if the project targets wxWidgets 3.3 or later.
//
// If svg_size_def has both components greater than zero, it replaces the recorded size of an
// SVG bitmap -- only wxStaticBitmap::Scale_Fill passes this so that the SVG is rasterized at
// the size it will be drawn at.
//
// Returns true if the returned string contains a wxVector or std::vector.
bool GenerateBundleCode(const wxue::string& description, wxue::string& code,
                        const wxSize& svg_size_def = wxDefaultSize);

// Returns the integer value of all style properties for the node. Includes style,
// window_style, tab_position etc.
//
// If style is a friendly name, add the prefix parameter to prefix lookups.
int GetStyleInt(Node* node, const char* prefix = nullptr);

// Returns the integer value of the type_bitlist property for the node.
//
// Note: requires each bitlist option to have been added to node_constants.cpp
int GetBitlistInt(Node* node, GenEnum::PropName prop_name);

// This generates code for the header file for Get() and Set() functions using function names
// specified by the user in the project file.
std::optional<wxue::string> GenGetSetCode(Node* node);

void GenValidatorSettings(Code& code);

// Generates code for any class inheriting from wxTopLevelWindow -- this will generate
// everything needed to set the window's icon.
wxue::string GenerateIconCode(const wxue::string& description);

class GenResults;

void OnGenerateSingleLanguage(GenLang language);

/////////////////////////////////////// Code-enabled Functions /////////////////////////////////

// Generate settings common to all forms
void GenFormSettings(Code& code);

// This is called to add a tool to wxToolBar, wxAuiToolBar or wxRibbonToolBar
void GenToolCode(Code& code);

// Returns true if a bitmaps vector was created (C++ or Python)
//
// C++ Caller should add the function that uses the bitmaps, add the closing brace
bool BitmapList(Code& code, GenEnum::PropName prop);

/////////////////////////////////////// wxPython Functions ///////////////////////////////////////

// Returns true if a list was created. List name will be called "bitmaps".
bool PythonBitmapList(Code& code, GenEnum::PropName prop);

// Deterimes where the python code will be written to, and returns an absolute path to that
// location.
wxue::string MakePythonPath(Node* node);

// Python version of GenBtnBitmapCode()
void PythonBtnBitmapCode(Code& code, bool is_single = false);

/////////////////////////////////////// wxRuby Functions ///////////////////////////////////////

// Deterimes where the ruby code will be written to, and returns an absolute path to that
// location.
wxue::string MakeRubyPath(Node* node);
