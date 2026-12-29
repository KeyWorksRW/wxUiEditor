/////////////////////////////////////////////////////////////////////////////
// Purpose:   Common code generation functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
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

// Rust: emits ", x, y, width, height" -- the four geometry integers the short `Type::new`
// constructors of ActivityIndicator, AnimationCtrl and HtmlWindow take after the parent. An unset
// position is -1, -1, and a child with no explicit size falls back to its minimum_size so it is not
// constructed at zero size.
void GenRustWindowXywh(Code& code);

// Rust: the `wx::support::Rect` a `new_full` constructor takes for prop_pos/prop_size. A child with
// no explicit size yields `wx::support::Rect::default()` (which is -1, -1, -1, -1).
// Named ...FromNode because gen_checkbox.cpp has a file-local GetRustRectExpression() over its own
// geometry struct.
[[nodiscard]] std::string GetRustRectFromNode(const Node* node);

// The language spelling of a wx constant named with its `wx` prefix, e.g. "wxHW_SCROLLBAR_AUTO" ->
// `wxHW_SCROLLBAR_AUTO()` (Fortran), `KwxFFI.HW_SCROLLBAR_AUTO()` (Julia), `wx.HW_SCROLLBAR_AUTO`
// (LuaJIT/Go), `HW_SCROLLBAR_AUTO` (TypeScript) or `constants::HW_SCROLLBAR_AUTO()` (Rust).
// Code::FfiConstant() is the spelling authority; this only strips the prefix first.
[[nodiscard]] std::string GetFfiWxConstant(const Code& code, std::string_view wx_name);

// Rust: emits `let <form_var> = <class>::new_full(&NO_PARENT, <id>, "title", <rect>, <style>);`
// for a top-level form. The short `::new(parent, title)` builder hardcodes style 0 (no caption or
// border), so it is never used; `default_style` ("DEFAULT_FRAME_STYLE"/"DEFAULT_DIALOG_STYLE") is
// the style the full builder receives when the form sets none.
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

// ---- kwxFFI sizer construction helpers ---------------------------------------------------
//
// The four grid/wrap sizers are constructed by class-specific factories, not by the generic
// `Class(args)` form: kwxFortran uses `wx_wrap_sizer_create(...)`, kwxGO `wx.NewWrapSizer(...)`,
// kwxRust `WrapSizer::new(...)`, kwxLuaJIT `wx_classes.wxWrapSizer.Create(...)`, kwxTypeScript
// `createWxWrapSizer(...)!` and kwxJulia `wxWrapSizer(...)`. The helpers below emit those call
// forms so each class emitter only has to supply its own argument list.

// The binding surface for all four sizers is class-based, so the caller keeps the `[vgap, hgap]`
// etc. ordering and wraps the head/tail around it.
void GenFfiSizerCtorHead(Code& code);
void GenFfiSizerCtorTail(Code& code);

// `call wx_sizer_set_min_size(sizer, w, h)` / `sizer.SetMinSize(w, h)` / `set_min_size!(sizer, w,
// h)` / `sizer:SetMinSize(w, h)` / `sizer.set_min_size(Size { .. });` / `sizer.SetMinSize(w, h);`
void GenFfiSizerSetMinSize(Code& code, wxSize size);

// wxGridBagSizer's own two-integer setter (`call wx_grid_bag_sizer_set_empty_cell_size(...)`,
// `SetEmptyCellSize(...)`, `set_empty_cell_size!(...)`).
void GenFfiSizerSetEmptyCellSize(Code& code, wxSize size);

// `AddGrowableRow`/`AddGrowableCol` in the language's call form. Rust and TypeScript declare the
// index type as `usize`/`bigint`, so the literal is adapted there.
void GenFfiSizerGrowable(Code& code, bool is_row, int idx, int proportion);

// `SetFlexibleDirection`/`SetNonFlexibleGrowMode` in the language's call form from a single wx
// flag.
void GenFfiSizerFlagSetter(Code& code, bool flexible_direction, std::string_view wx_flag);

// `ShowItems(<bool>)` in the language's call form.
void GenFfiSizerShowItems(Code& code, bool show);

// Attaches `code.node()`'s sizer to a form-level parent, mirroring the kwx attach idioms
// (call wx_window_set_sizer_and_fit / SetSizer / set_sizer! / :SetSizer / set_sizer / SetSizer).
// Only the six kwxFFI lanes call this; C++/Python/Ruby keep their own generic path.
void GenFfiSizerAttachToParent(Code& code);

// A child of a wxGridBagSizer: `AddWindow(window, row, col, rowspan, colspan, flag, border, null)`
// (or AddSizer/AddSizerAt for a sizer item) in the language's call form. One statement. The
// language is passed explicitly because the fixture's WriteCode target does not carry it.
void GenFfiGridBagChild(WriteCode* source, GenLang language, Node* sizer, Node* item,
                        bool item_is_sizer);

// A spacer inside a wxGridBagSizer: `AddSpacer(w, h, row, col, rowspan, colspan, flag, border,
// null)` in the language's call form. The statement is written into `code` (whose language and node
// are the spacer's), because the fixture's WriteCode target does not carry either.
void GenFfiGridBagSpacer(Code& code);

// The argument shapes the kwxFFI window factories declare. A label sits between the id and the
// position; an item array (or the rearrange arrays) sits between the size and the style. That is
// why the shared Gen*WindowPosSizeStyleArgs() helpers -- which always append the style last --
// cannot express these factories.
enum class FfiCtorKind : std::uint8_t
{
    plain_window,    // parent, id, x, y, width, height, style
    labeled_window,  // parent, id, label, x, y, width, height, style
    item_list,       // parent, id, x, y, width, height, count, items, style
    rearrange,       // parent, id, x, y, width, height, order, items, style
};

// Emits the complete construction statement for a kwxFFI window factory, e.g.
//   Go         listbox := wx.NewListBox(page.Ptr(), wx.ID_ANY, -1, -1, -1, -1, 0, nil, 0)
//   Julia      listbox = wxListBox(page, KwxFFI.ID_ANY(), -1, -1, -1, -1, 0, C_NULL, 0)
//   LuaJIT     local listbox = wx_classes.wxListBox.Create(page, wx.ID_ANY, -1, -1, -1, -1, 0, nil,
//   0) Fortran    listbox = wx_list_box_create(page, wxID_ANY(), -1, -1, -1, -1, 0,
//                                          [character(len=1) ::], 0)
//   Rust       let listbox = ListBox::new_full(&page, constants::ID_ANY(),
//                                             wx::support::Rect::default(), 0,
//                                             std::ptr::null_mut(), 0);
//   TypeScript const listbox = createWxListBox(page.ptr, ID_ANY, -1, -1, -1, -1, 0, null, 0)!;
//
// The empty item array is the language's own zero-value spelling: nil for Go/LuaJIT, C_NULL for
// Julia, null for TypeScript, a zero-length character array for Fortran, and a null handle for
// Rust (whose ListBox/CheckListBox builders take the count and the raw pointer).
void GenFfiWindowCtor(Code& code, std::string_view wx_class, FfiCtorKind kind,
                      std::string_view default_style = "0");

// One call on a toolbar child node's parent toolbar.
struct FfiToolBarCall
{
    std::string_view wx_class;  // wxAuiToolBar -- the wrapper class that declares the member
    std::string_view method;    // AddSeparator -- the PascalCase member (Rust derives snake_case)
    std::string_view julia_method;  // add_separator -- the kwxJulia free-function spelling
};

// Emits one call on a toolbar child node's parent toolbar, in the receiver form each binding
// declares. `wx_class` is the wrapper class that declares the member (wxAuiToolBar or wxToolBar);
// every Add* member returns the tool-item wrapper, so the Fortran variant assigns to the scratch
// local named for the container class. `emit_args` emits the arguments AFTER the receiver; pass
// an empty function for a no-argument member (AddSeparator, AddStretchableSpace).
//   Go/TypeScript  receiver.Method(args)   LuaJIT receiver:Method(args)
//   Julia          julia_method(receiver, args)   Rust receiver.method(args);
//   Fortran        <item local> = wx_<class>_<method>(receiver, args)
void GenFfiToolBarItemCall(Code& code, const FfiToolBarCall& call,
                           const std::function<void(Code&)>& emit_args = {});

// Emits the single statement that appends a control to a wxAuiToolBar or wxToolBar, in the call
// form the binding declares. Every binding returns the tool-item wrapper (a derived type Fortran
// cannot discard), so the Fortran variant assigns to its item scratch local:
//   Go         auiToolBar.AddControl(slider.Ptr(), "")
//   TypeScript auiToolBar.AddControl(slider.ptr, "");
//   Julia      add_control(auiToolBar, slider, "")
//   LuaJIT     auiToolBar:AddControl(slider, "")
//   Rust       aui_tool_bar.add_control(&slider, "");
//   Fortran    aui_item = wx_aui_tool_bar_add_control(auiToolBar, slider, "")   -- or
//              toolbar_item = wx_tool_bar_add_control(toolbar, slider, "")
// Sources: auitoolbar_gen.go:105, wxAuiToolBar_gen.ts:117, wxauitoolbar_gen.jl:123,
// wxauitoolbar_gen.lua:95, src/aui_tool_bar.rs:157, wx_aui_tool_bar.f90:280.
void GenFfiToolBarAddControl(Code& code);

// Emits a wxAuiToolBar fixed-item Add* member call (AddLabel, AddSpacer, AddStretchSpacer) on the
// node's owning toolbar, in the call form each binding declares. `emit_args` emits the arguments
// AFTER the receiver. Every member returns a wxAuiToolBarItem, so Fortran assigns its result to
// the aui_item scratch local:
//   Go         auiToolBar.AddStretchSpacer(1)
//   TypeScript auiToolBar.AddStretchSpacer(1);
//   Julia      add_stretch_spacer(auiToolBar, 1)
//   LuaJIT     auiToolBar:AddStretchSpacer(1)
//   Rust       aui_tool_bar.add_stretch_spacer(1);
//   Fortran    aui_item = wx_aui_tool_bar_add_stretch_spacer(auiToolBar, 1)
void GenFfiAuiToolFixedItem(Code& code, const FfiToolBarCall& call,
                            const std::function<void(Code&)>& emit_args);

// The complete statement for an `auitool` node: the AddToolByLabelBundle call on its owning
// wxAuiToolBar, in the exact form each binding declares (Go auitoolbar_gen.go:367, TypeScript
// wxAuiToolBar_gen.ts:419, Julia wxauitoolbar_gen.jl:485, LuaJIT wxauitoolbar_gen.lua:352, Rust
// src/aui_tool_bar.rs:469, Fortran wx_aui_tool_bar.f90:718):
//   Go         auiToolBar.AddToolByLabelBundle(wx.ID_ANY, "", bundle.Ptr(), "", wx.ITEM_NORMAL)
//   TypeScript auiToolBar.AddToolByLabelBundle(ID_ANY, "", bundle.ptr, "", ITEM_NORMAL);
//   Julia      add_tool_by_label_bundle(auiToolBar, KwxFFI.ID_ANY(), "", bundle, "",
//                  KwxFFI.ITEM_NORMAL())
//   LuaJIT     auiToolBar:AddToolByLabelBundle(wx.ID_ANY, "", bundle, "", wx.ITEM_NORMAL)
//   Rust       aui_tool_bar.add_tool_by_label_bundle(constants::ID_ANY(), "", &bundle, "",
//                  constants::ITEM_NORMAL());
//   Fortran    aui_bundle = <bundle>
//              aui_item = wx_aui_tool_bar_add_tool_by_label_bundle(aui_tool_bar, wxID_ANY(), "",
//                  aui_bundle, "", wxITEM_NORMAL())
//              call wx_bitmap_bundle_delete(aui_bundle)
// A non-empty statusbar property is applied with SetToolLongHelp() afterwards, because the
// label-bundle member has no long-help argument.
void GenFfiAuiToolCode(Code& code);

// Emits ", left, top, width, height" -- the four integers every window factory takes between the
// id (or the label) and the style. An unset position is -1, -1; a non-form control with no
// explicit size falls back to its minimum_size so it is not constructed at zero size.
void GenFfiWindowPosSize(Code& code);

// The complete statement for a wxRibbonBar art provider: creates the provider class and installs it
// with wxRibbonBar::SetArtProvider(). wxRibbonDefaultArtProvider is an L0 typedef
// (wxRibbonMSWArtProvider on MSW, wxRibbonAUIArtProvider elsewhere, wx/ribbon/art.h:1088) and no
// binding declares it, so the "Default" theme installs the MSW class -- what the compiled ribbon
// ports do (kwxGO samples/ribbon/handlers.go:306, kwxJulia samples/ribbon/events.jl:114,
// kwxLuaJIT samples/ribbon/ribbon_events.lua:284, kwxFortran samples/ribbon/ribbon.f90:2171).
// wxRibbonBar::SetArtProvider() takes ownership of the provider and deletes the previous one
// (wxWidgets src/ribbon/bar.cpp:1121), so the Julia wrapper's owned finalizer is disarmed.
//   Go         rbnBar.SetArtProvider(wx.NewRibbonMSWArtProviderDefault(true).Ptr())
//   TypeScript rbnBar.SetArtProvider(createWxRibbonMSWArtProviderDefault(true)!.ptr);
//   Julia      rbnBar_art_provider = wxRibbonMSWArtProvider(true)
//              set_art_provider!(rbnBar, rbnBar_art_provider)
//              rbnBar_art_provider.ptr = C_NULL
//   LuaJIT     rbnBar:SetArtProvider(wx_classes.wxRibbonMSWArtProvider.CreateDefault(true))
//   Rust       rbn_bar.set_art_provider(&RibbonMSWArtProvider::create_default(true));
//   Fortran    rbnBar_art_provider = wx_ribbon_msw_art_provider_create_default(.true.)
//              call wx_ribbon_bar_set_art_provider(rbnBar, rbnBar_art_provider)
// Sources: ribbonmswartprovider_gen.go:21, wxRibbonMSWArtProvider_gen.ts:255,
// wxribbonmswartprovider_gen.jl:3, wxribbonmswartprovider_gen.lua:22,
// src/ribbon_msw_art_provider.rs:55, wx_ribbon_msw_art_provider.f90:94.
// `provider_class` is the wrapper class that performs the operation: "wxRibbonMSWArtProvider" for
// the node's Default/MSW themes, "wxRibbonAUIArtProvider" for Generic.
void GenFfiRibbonArtProvider(Code& code, std::string_view provider_class);

// Fortran: the module (and creator prefix) of a ribbon art-provider class --
// "wxRibbonMSWArtProvider" -> "wx_ribbon_msw_art_provider", "wxRibbonAUIArtProvider" ->
// "wx_ribbon_aui_art_provider". Spelled out rather than derived through MakeIdentifier(), which
// splits each of the three consecutive capitals into its own token and would produce
// wx_ribbon_a_u_i_art_provider. Sources: wx_ribbon_msw_art_provider.f90:2,
// wx_ribbon_aui_art_provider.f90:2.
[[nodiscard]] std::string GetFfiFortranRibbonArtProviderModule(std::string_view provider_class);

// The art-provider class a wxRibbonBar `theme` property names. wxRibbonDefaultArtProvider is an L0
// typedef -- wxRibbonMSWArtProvider on MSW, wxRibbonAUIArtProvider elsewhere
// (wx/ribbon/art.h:1088) -- and no binding declares the typedef, so the "Default" theme installs
// the MSW class, the substitution every compiled ribbon port makes (kwxGO
// samples/ribbon/handlers.go:306, kwxJulia samples/ribbon/events.jl:114, kwxLuaJIT
// samples/ribbon/ribbon_events.lua:284, kwxFortran samples/ribbon/ribbon.f90:2171). Returns an
// empty string for an unknown theme, which the caller reports.
[[nodiscard]] std::string GetFfiRibbonArtProviderClass(std::string_view theme);

// Emits the complete construction statement for a kwxFFI window factory whose style dummy is wider
// than the control constants: integer(c_long) in Fortran, c_long in Rust and bigint in TypeScript
// (wxAuiToolBar, wxAuiNotebook). The other three lanes take the plain numeric mask. This is the
// shape the compiled ports use:
//   Go         aui_tool_bar := wx.NewAuiToolBar(parent.Ptr(), wx.ID_ANY, -1, -1, -1, -1,
//                  wx.AUI_TB_DEFAULT_STYLE|wx.AUI_TB_PLAIN_BACKGROUND)
//   Fortran    aui_tool_bar = wx_aui_tool_bar_create(parent, wxID_ANY(), -1, -1, -1, -1,
//                  int(ior(wxAUI_TB_DEFAULT_STYLE(), wxAUI_TB_PLAIN_BACKGROUND()), kind=c_long))
//   Julia      aui_tool_bar = wxAuiToolBar(parent, KwxFFI.ID_ANY(), -1, -1, -1, -1,
//                  KwxFFI.AUI_TB_DEFAULT_STYLE() | KwxFFI.AUI_TB_PLAIN_BACKGROUND())
//   LuaJIT     local aui_tool_bar = wx_classes.wxAuiToolBar.Create(parent, wx.ID_ANY, -1, -1, -1,
//                  -1, wx.AUI_TB_DEFAULT_STYLE + wx.AUI_TB_PLAIN_BACKGROUND)
//   Rust       let aui_tool_bar = AuiToolBar::new_full(&parent, constants::ID_ANY(),
//                  Point { x: -1, y: -1 }, Size { width: -1, height: -1 },
//                  (constants::AUI_TB_DEFAULT_STYLE()) as std::os::raw::c_long);
//   TypeScript const aui_tool_bar = createWxAuiToolBar(parent.ptr, ID_ANY, -1, -1, -1, -1,
//                  BigInt(AUI_TB_DEFAULT_STYLE))!;
// `default_style` is handed to GetFfiFactoryStyle(); pass "0" when prop_style carries the whole
// mask, because GetFfiFactoryStyle appends the default and then prop_style without de-duplicating.
void GenFfiWindowCtorLongStyle(Code& code, std::string_view wx_class,
                               std::string_view default_style = "0");

// Fortran: the scratch local that holds the tool-item wrapper a wxToolBar / wxAuiToolBar child call
// returns. Fortran cannot discard a function result, and the wrapper type differs per class
// (wxauitoolbaritem_t vs wxtoolbartoolbase_t), so gen_fortran.cpp declares one per class and the
// emitters address them by these names.
inline constexpr std::string_view FFI_FORTRAN_AUI_ITEM_LOCAL = "aui_item";
inline constexpr std::string_view FFI_FORTRAN_TOOLBAR_ITEM_LOCAL = "toolbar_item";

// Fortran: the scratch local a wxRibbonToolBar AddTool() result is assigned to (the wrapper
// returns type(wxribbontoolbartoolbase_t), which Fortran cannot discard), plus the two bitmap
// handles its `class(wxbitmap_t)` dummies need (<local>_bmp, <local>_disabled_bmp).
inline constexpr std::string_view FFI_FORTRAN_RIBBON_ITEM_LOCAL = "ribbon_item";

// Fortran: the scratch local a wxRibbonButtonBar AddButton() result is assigned to (the wrapper
// returns type(wxribbonbuttonbarbuttonbase_t), which Fortran cannot discard:
// wx_ribbon_button_bar.f90:205), plus the two bitmap handles its four `class(wxbitmap_t)` dummies
// need (<local>_bmp for the node's bitmap and <local>_null_bmp for the three faces the ribbonButton
// node does not carry).
inline constexpr std::string_view FFI_FORTRAN_RIBBON_BUTTON_ITEM_LOCAL = "ribbon_button_item";

// Fortran: the scratch local a wxRibbonGallery Append() result is assigned to (the wrapper returns
// type(wxribbongalleryitem_t), wx_ribbon_gallery.f90:181), plus the bitmap handle its one
// `class(wxbitmap_t)` dummy needs (<local>_bmp).
inline constexpr std::string_view FFI_FORTRAN_RIBBON_GALLERY_ITEM_LOCAL = "ribbon_gallery_item";

// Emits the node's own id in the binding's spelling (`wx.ID_ANY` Go/LuaJIT, `ID_ANY` TypeScript,
// `KwxFFI.ID_ANY()` Julia, `wxID_ANY()` Fortran, `constants::ID_ANY()` Rust). An id carrying a
// numeric assignment (id="NAME=number") emits the literal number. The four per-language id
// emitters are file-local to gen_common.cpp, so the per-class emitters call this wrapper.
void GenFfiIdArg(Code& code);

// Go/TypeScript: the native-handle argument a ribbon member takes when the bitmap factory returns
// an owned wrapper object. GenerateBundleParameter()'s TypeScript art and base64 emitters already
// spell the native handle (`...!.ptr`), while the Go ones return *Bitmap; a blind append produced
// `wxArtProvider_GetBitmap(...)!.ptr.ptr` (TS2531) and `Property 'ptr' does not exist on type
// 'bigint'` (TS2339). Go always needs `.Ptr()`; TypeScript appends `.ptr` only when the expression
// does not already end in one.
[[nodiscard]] std::string GetFfiBitmapHandleArg(std::string_view bitmap_expr, GenLang language);

// The kwxFFI wrapper class of a toolbar node: "wxToolBar" for a wxToolBar (or the ToolBar form),
// "wxAuiToolBar" for a wxAuiToolBar (or the AuiToolBar form). A toolbar child's Add* member is
// declared on the container class, and its returned item wrapper is typed by it.
[[nodiscard]] std::string_view GetFfiToolBarClassName(const Node* toolbar);

// A wx flag value ("wxEXPAND", "wxOK|wxCANCEL") in the language's declared spelling: Go and
// TypeScript join bare constants with ` | `, LuaJIT sums `wx.` constants with ` + `, Rust joins
// `constants::X()` accessors with ` | `, Julia joins `KwxFFI.X()` calls with ` | `, and Fortran
// nests `ior(a, b)` over zero-argument constant functions. Returns an empty string when no flag
// is set.
[[nodiscard]] std::string GetFfiFlagExpression(const Code& code, std::string_view wx_flags);

// The style argument a factory takes: the caller's default (a control type such as wxLB_SINGLE,
// treated as an extra flag), plus prop_style, prop_window_style and -- for wxListView -- the mode.
// Returns "0" when nothing is set.
//
// Named ...FactoryStyle rather than ...StyleExpression because gen_choice.cpp, gen_combobox.cpp and
// gen_bitmap_combo.cpp each define a file-local `GetFfiStyleExpression` for their own item-array
// factories; a same-named extern declaration in this header would make those `static` definitions
// a conflicting redeclaration.
[[nodiscard]] std::string GetFfiFactoryStyle(const Code& code,
                                             std::string_view default_style = "0");

// The trailing style argument the kwxFFI picker factories take: the flag mask in the language's
// spelling.
enum class FfiStyleWidth : std::uint8_t
{
    int_width,   // the style dummy is integer(c_int) / i32 -- the mask needs no conversion
    long_width,  // integer(c_long) in Fortran and `c_long` in Rust -- both need an explicit cast
};
// Values: fortran_width for the kwxFortran dummy, rust_width for the kwxRust dummy. Fortran
// converts the integer(c_int) constant accessor with int(..., kind=c_long); Rust has no implicit
// integer widening, so the i32 accessor is cast to std::os::raw::c_long. TypeScript always wraps
// the mask in BigInt() (its picker dummies are bigint). Go, Julia and LuaJIT take the plain mask.
// `typescript_bigint` is false for a factory that declares `style: number` (createWxRadioBox)
// instead of `style: bigint` (the pickers).
void GenFfiPickerStyleArg(Code& code, std::string_view wx_flags,
                          FfiStyleWidth fortran_width = FfiStyleWidth::long_width,
                          FfiStyleWidth rust_width = FfiStyleWidth::long_width,
                          bool typescript_bigint = true);

// Rust: the id argument, spelled as the wrapper's constant accessor, e.g. `constants::ID_ANY()`,
// or as the literal number when the node's id carries a numeric assignment (id="NAME=number").
[[nodiscard]] std::string GetRustIdExpression(Node* node);

// Emits the focus request for the node's control in the receiver form that language declares:
// `call wx_window_set_focus(obj)` (Fortran), `set_focus!(obj)` (Julia), `obj.set_focus()` (Rust),
// `obj:SetFocus()` (LuaJIT) or `obj.SetFocus()` (Go/TypeScript). The generic
// `NodeName().Function("SetFocus(")` path produces `<obj>_SetFocus()` in Fortran and
// `SetFocus(<obj>)`-less garbage in Julia, so the pickers route through here.
void GenFfiSetFocus(Code& code);

// Where a picker factory's per-control arguments sit relative to the geometry. wxFilePickerCtrl and
// wxDirPickerCtrl take their path/message/wildcard between the size and the style; the font,
// colour, date and time pickers take a single initial-value argument between the id and the
// position. wxRadioBox is the labeled factory: a label after the id, then the choice table.
enum class FfiPickerArgs : std::uint8_t
{
    none,                // parent, id, x, y, width, height, style
    before_size,         // parent, id, <extra>, x, y, width, height, style
    after_size,          // parent, id, x, y, width, height, <extra>, style
    labeled_after_size,  // parent, id, <label>, x, y, width, height, <extra>, style
};

// Overrides for a picker whose binding spells its factory differently from the default
// New<P>PickerCtrl / wx_<class>_create / <Class> / wx_classes.<Class>.Create / <Type>::new_full
// / createWx<P>PickerCtrl derivation. An empty field keeps the derivation for that language.
struct FfiPickerCtorOptions
{
    std::string_view go_factory;          // complete callee, e.g. "wx.NewColorPickerCtrl"
    std::string_view fortran_factory;     // e.g. "wx_colour_picker_ctrl_new"
    std::string_view julia_factory;       // e.g. "wxColourPickerCtrl"
    std::string_view luajit_factory;      // e.g. "wx_classes.wxColourPickerCtrl.New"
    std::string_view rust_factory;        // e.g. "ColorPickerCtrl"  (::new_full is appended)
    std::string_view typescript_factory;  // e.g. "createWxColourPickerCtrlNew"

    // Emitted on its own line after the construction statement (e.g. freeing a temporary
    // wrapper the factory copied). Never called for a language that leaves it empty.
    std::function<void(Code&)> emit_trailer;

    // Emitted on its own line(s) BEFORE the construction statement -- the mashaling preamble a
    // factory needs (a materialized colour, a C string table). Never called when empty.
    std::function<void(Code&)> emit_preamble;

    // Julia: text emitted between `= ` and the factory name -- `GC.@preserve <bufs> <ptrs> ` for a
    // factory whose mashaling locals must stay rooted across the call (the radio-box char**).
    // Owned, because the caller builds it from concatenated locals (a string_view would dangle).
    std::string julia_prefix;

    // TypeScript: spell the label as a created wxString handle (`createWxString("...").ptr`) for a
    // factory that declares `text: string | Pointer` (createWxRadioBox, wxRadioBox_gen.ts:200).
    // False emits the bare quoted literal.
    bool typescript_wrapped_label { false };

    // TypeScript: the factory declares `style: bigint` (the pickers), so the mask is wrapped in
    // BigInt(); false is for a factory that declares `style: number` (createWxRadioBox).
    bool typescript_bigint_style { true };

    // Rust: the factory's geometry argument is a `wx::support::Rect` (RadioBox::new_full,
    // radio_box.rs:92) instead of the four integers a picker takes.
    bool rust_rect_geometry { false };

    // Which width the style dummy needs; see GenFfiPickerStyleArg.
    FfiStyleWidth fortran_style_width { FfiStyleWidth::long_width };
    FfiStyleWidth rust_style_width { FfiStyleWidth::long_width };
};

// Emits the complete construction statement for a kwxFFI picker factory, e.g.
//   Go         filePicker := wx.NewFilePickerCtrl(page.Ptr(), wx.ID_ANY, -1, -1, -1, -1, "", ...)
//   Fortran    filePicker = wx_file_picker_ctrl_create(page, wxID_ANY(), -1, -1, -1, -1, ...)
//   TypeScript const filePicker = createWxFilePickerCtrl(page.ptr, ID_ANY, -1, -1, -1, -1, ...)!
// `emit_extra` emits the per-control arguments named by `kind`, each with its own leading comma;
// it is never called for FfiPickerArgs::none. The style is emitted last in the wrapper's own
// spelling (see GenFfiPickerStyleArg).
//
// `options` carries the per-language factory-name overrides a binding needs when it spells its
// factory differently from the derivation above, plus an optional preamble emitted before the
// statement and an optional trailer statement emitted after it.
void GenFfiPickerCtor(Code& code, std::string_view wx_class, FfiPickerArgs kind,
                      const std::function<void(Code&)>& emit_extra, std::string_view wx_flags,
                      const FfiPickerCtorOptions& options = {});

// Emits ", x, y, width, height" from prop_pos/prop_size: an unset position is -1, -1, and a
// child with no explicit size falls back to its minimum_size so it is never constructed at zero
// size. Shared by the kwxFFI picker factory and the radio-box factory.
void GenFfiWindowPosSizeArgs(Code& code);

// How a kwxFFI wrapper reports a value the emitted statement does not use. Fortran cannot discard
// a function result, so it captures it in a scratch local; every other language may ignore it.
enum class FfiFortranResult : std::uint8_t
{
    none,     // the wrapper is a subroutine: `call wx_..._append(obj, ...)`
    integer,  // returns integer: assigned to the `ignored_int` scratch local when discarded
    logical,  // returns logical: assigned to the `ignored_result` scratch local when discarded
    // Returns a derived-type wrapper (wxauitoolbaritem_t / wxtoolbartoolbase_t) that Fortran cannot
    // discard. Assigned to the scratch local named by the wrapper class -- aui_item for
    // wxAuiToolBar, toolbar_item for wxToolBar (see GetFfiFortranItemLocal).
    item,
};

// The Fortran scratch local a wrapper class' item-returning member call assigns its result to.
[[nodiscard]] std::string_view GetFfiFortranItemLocal(std::string_view wx_class);

// Emits the single statement that appends a property-grid item to the closest wxPropertyGrid
// ancestor, in the form that binding declares:
//   Fortran      propertyGridItem = wx_property_grid_append(grid,
//   wx_property_category_create_with_name("L", "L")) Go
//   grid.Append(wx.NewPropertyCategoryWithName("L", "L").Ptr()) Julia        propertyGridItem =
//   _kwx_append_property(grid, wxPropertyCategory("L", "L")) LuaJIT       local propertyGridItem
//   = grid:Append(wx_classes.wxPropertyCategory.CreateWithName("L", "L")) Rust         let
//   property_grid_item = property_grid.append(&PropertyCategory::create_with_name("L", "L"));
//   TypeScript   const propertyGridItem = grid.Append(createWxPropertyCategoryWithName("L",
//   "L")!.ptr);
//
// `property_class` is the wx class of the property to create (`wxPropertyCategory` for a category,
// otherwise `wx<Type>Property`). A category is created with label/name; every other class is
// created with label, the binding's PG_LABEL name ("derive the name from the label") and the
// property's help text as its value -- the same argument list the C++/Python/Ruby path emits, and
// the shape the compiled ports use (kwxGO samples/propgrid/grid.go:588, kwxRust
// samples/propgrid/src/populate_with_examples.rs:222, kwxJulia samples/propgrid/grid.jl:488,
// kwxTypeScript samples/propgrid/propgrid.kwxts:1728, kwxFortran
// samples/propgrid/propgrid.f90:763).
//
// Julia alone routes the create through a helper emitted by the Julia file writer: the property
// creators attach an owned finalizer while wxPropertyGrid takes the property over on append, so
// the helper (gen_julia.cpp) clears the wrapper's pointer after the append to keep the finalizer
// from deleting an object wxWidgets owns.
void GenFfiPropertyGridAppend(Code& code, std::string_view property_class);

// One kwxFFI wrapper method call. The fields are ordered so a call site may stop at the last one
// it needs: the positional `{ class, member, julia, extra, result }` form stays valid.
struct FfiCallArgs
{
    std::string_view wx_class;      // wxListBox -- the wrapper class that declares the member
    std::string_view method;        // Append -- the PascalCase member (Rust derives snake_case)
    std::string_view julia_method;  // append -- the kwxJulia free-function spelling
    // Text appended after the emitted arguments, including its own leading ", ". The convenience
    // `select` parameter that some wrappers declare is spelled per language (", true" in Go,
    // LuaJIT, TypeScript and Rust, ", .true." in Fortran), and two wrappers omit it entirely, so it
    // cannot be derived here.
    std::string_view extra_args {};
    FfiFortranResult fortran_result { FfiFortranResult::none };
    // Receiver local. Empty means the node's own name; a support object (the wxArrayString a
    // SetStrings call is given) names its local explicitly.
    std::string_view receiver {};
};

// Emits a call to a wrapper member in the spelling that language declares:
//   Go/TypeScript/Rust  receiver.Append(args) / receiver.append(args);
//   LuaJIT              receiver:Append(args)
//   Julia               append(receiver, args)
//   Fortran             call wx_list_box_append(receiver, args)
// `emit_args` must emit at least one argument: Julia and Fortran place the receiver inside the
// parenthesis, so an empty argument list would leave a trailing comma.
void GenFfiCall(Code& code, const FfiCallArgs& call, const std::function<void(Code&)>& emit_args);

// One wrapper member call with no arguments, in the receiver form each lane declares:
//   Go/TypeScript receiver.Method()   LuaJIT receiver:Method()   Julia julia_method(receiver)
//   Rust receiver.method();   Fortran <fortran_result> = wx_<class>_<method>(receiver)
struct FfiNoArgCall
{
    std::string_view wx_class;      // wxAuiToolBar -- the wrapper class that declares the member
    std::string_view method;        // Realize -- the PascalCase member (Rust derives snake_case)
    std::string_view julia_method;  // realize -- the kwxJulia free-function spelling
    std::string_view receiver;      // the wrapper local the call is made on
    FfiFortranResult fortran_result { FfiFortranResult::none };
};

// GenFfiCall() cannot express a no-argument call: Julia and Fortran place the receiver inside the
// parenthesis and GenFfiCall always writes `, ` after it, which would leave a trailing comma.
void GenFfiNoArgCall(Code& code, const FfiNoArgCall& call);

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
