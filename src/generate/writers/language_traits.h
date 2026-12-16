/////////////////////////////////////////////////////////////////////////////
// Purpose:   Language traits and strategy infrastructure for code generation
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <memory>

#include "gen_enums.h"  // Enumerations for generators

class Code;
class EmbeddedImage;
class Node;
class NodeEvent;
class WriteCode;

// Describes a language's static characteristics declaratively.
// Used by the Code class to replace direct language identity checks with trait queries.
struct LanguageTraits
{
    GenLang language;

    // Literal values used in code generation
    std::string_view true_literal;   // "true", "True", "1", ".TRUE."
    std::string_view false_literal;  // "false", "False", "0", ".FALSE."
    std::string_view null_literal;   // "nullptr", "None", "nil", "undef", "C_NULL_PTR"
    std::string_view empty_string;   // "wxEmptyString", "\"\""

    // Object/member access
    std::string_view self_reference;   // "this", "self", "$self"
    std::string_view member_operator;  // "->", ".", "%"
    std::string_view scope_operator;   // "::", "."

    // Variable declaration keyword for local variables
    std::string_view local_var_keyword;  // "auto* ", "my $", "", "let "

    // Comment prefix (includes trailing space)
    std::string_view line_comment;  // "// ", "# ", "! ", "-- "

    // Code formatting defaults
    int indent_size;     // 2 for Ruby, 4 for most
    size_t line_offset;  // Indent multiplier for line break calculation

    // Statement terminator appended after function calls/declarations
    std::string_view stmt_end;  // ";", "" (most scripting languages)

    // Construction suffix appended after class name in object creation
    std::string_view construction_suffix;  // ".new" (Ruby), "" (most languages)

    // Language prefix for wxWidgets constants and free functions
    std::string_view wx_prefix;  // "wx", "Wx::", "wx.", "wx_"

    // Language prefix for class/type names
    std::string_view class_prefix;  // "wx", "Wx::", "wx.", "wx_" — used for class/type names

    // Logical operators (with surrounding spaces)
    std::string_view logical_and;  // " && ", " and "
    std::string_view logical_or;   // " || ", " or "

    // Block structure delimiters
    std::string_view block_begin;  // "{", ""
    std::string_view block_end;    // "}", "end", ""

    // Conditional statement syntax
    std::string_view conditional_begin;  // "if (", "if "
    std::string_view conditional_end;    // ")", ":", ""

    // Language family — reflects calling convention to wxWidgets
    enum class Family : std::uint8_t
    {
        native_cpp,  // C++ (only language with direct wxWidgets access)
        wx_binding,  // wxPython, wxRuby (C wrapper, near-full parity)
        ffi          // All kwxFFI languages (identical naming/constants)
    };
    Family family;

    // Feature coverage relative to the C++ reference implementation
    enum class FeatureParity : std::uint8_t
    {
        full,       // C++ and kwxFFI languages — everything supported
        near_full,  // Python, Ruby — wrapper gaps exist
        declining   // wxPerl — being replaced
    };
    FeatureParity feature_parity;

    // How method names are cased for the language wrapper
    enum class MethodCase : std::uint8_t
    {
        pascal_case,  // SetLabel, GetValue (C++, Go, Python)
        snake_case,   // set_label, get_value (Ruby, Fortran, Julia, LuaJIT)
        camel_case    // setLabel, getValue (TypeScript)
    };

    // How widgets are instantiated
    enum class ConstructionStyle : std::uint8_t
    {
        cpp_new,       // new wxButton(parent, ...)
        binding_call,  // wx.Button(parent, ...) or Wx::Button.new(parent, ...)
        ffi_function   // wx.Frame(parent, ...) — language-wrapper call
    };
    ConstructionStyle construction_style;

    // Feature flags
    bool supports_markup;         // SetLabelMarkup support
    bool supports_lambda_events;  // Inline event handlers
    bool needs_explicit_types;    // Variable type declarations required
    bool has_header_files;        // Separate .h/.hpp files
    MethodCase method_case;       // Method naming convention
    bool removes_empty_parens;    // Ruby: remove trailing "()" from method calls
    bool supports_namespaces;     // Language has namespace/module support
    bool supports_classes;        // Language has class/object support

    // How a wx class name becomes the wrapper's type name.
    enum class ClassTypeStyle : std::uint8_t
    {
        identity,       // wxFrame -> wxFrame (TypeScript, Julia, LuaJIT)
        strip_prefix,   // wxFrame -> Frame   (Go, Rust)
        lower_snake_t,  // wxFrame -> wxframe_t (Fortran)
    };

    // How a wrapper object is constructed.
    enum class CtorStyle : std::uint8_t
    {
        none,                // the language has no wrapper constructor (native C++, wx binding)
        new_prefix,          // Go: NewFrame(...)
        create_prefix,       // TypeScript: createWxFrame(...)
        snake_class_create,  // Fortran: wx_frame_create(...)
        class_function,      // Julia: wxFrame(...), kwxApp_Create(...) for kwx pseudo classes
        create_suffix,       // LuaJIT: <module table>.Create(...)
        type_new,            // Rust: Frame::new(...) / Frame::new_full(...)
    };

    ClassTypeStyle class_type_style { ClassTypeStyle::identity };
    CtorStyle ctor_style { CtorStyle::none };

    // Appended to a wrapper handle to obtain the native pointer, e.g. ".Ptr()" (Go) or ".ptr"
    // (TypeScript). Empty for the languages that pass the handle itself.
    std::string_view pointer_accessor {};

    // Roles whose symbol carries a language-specific scope qualifier, so an emitter that names
    // the bare member must not: Julia `Base.` for bind, Rust `EvtHandler::`/`Sizer::`/... for the
    // role owners. Represented as the qualifier prefix a wrapper call needs; empty when the roles
    // are named plainly.
    std::string_view role_scope_qualifier {};

    // Convenience queries

    [[nodiscard]] bool is_cpp_family() const { return family == Family::native_cpp; }
    [[nodiscard]] bool is_ffi_family() const { return family == Family::ffi; }

    [[nodiscard]] bool is_binding_family() const { return family == Family::wx_binding; }

    [[nodiscard]] bool has_full_parity() const { return feature_parity == FeatureParity::full; }
};

// NOLINTEND
// cppcheck-suppress-end *

// Returns traits for the specified language. Returns nullptr for non-code-generation
// languages (XRC, XML) or unrecognized values.
[[nodiscard]] const LanguageTraits* GetLanguageTraits(GenLang language);

// Number of spaces per indentation level for the language, honoring the project's
// <lang>_indent property; returns the language default when unset. When the project
// selected "tab", this returns the language's default width (used for line-length math).
[[nodiscard]] int GetLanguageIndentSize(GenLang language);

// True when the project's <lang>_indent property is "tab".
[[nodiscard]] bool GetLanguageIndentWithTabs(GenLang language);

// Function/method casing for the language, honoring the project's
// <lang>_function_case property; returns the language default when unset.
[[nodiscard]] LanguageTraits::MethodCase GetLanguageMethodCase(GenLang language);

// Configures the writer's indentation from the language traits plus the project's
// <lang>_indent option.
void SetLanguageIndent(WriteCode* source, GenLang language);

// Abstract base class for language-specific code generation strategies.
// Concrete implementations are created per-language (CppStrategy, PythonStrategy, etc.)
// via CreateLanguageStrategy(). The hierarchy is:
//
//   LanguageStrategy (abstract)
//   ├── CppStrategy                     (direct C++ — unique)
//   └── CWrapperStrategy (abstract)     (shared: all non-C++ go through C wrappers)
//       ├── WxBindingStrategy (abstract)(CPython/Ruby C APIs, near-full parity)
//       │   ├── PythonStrategy
//       │   └── RubyStrategy
//       └── FFIStrategy (abstract)      (kwxFFI C API, full C++ parity)
//           ├── FortranStrategy
//           ├── GoStrategy
//           ├── JuliaStrategy
//           ├── LuaJITStrategy
//           ├── RustStrategy
//           └── TypeScriptStrategy
//
// The strategy pattern handles complex behavioral differences that can't be reduced to
// simple data lookups in LanguageTraits — such as construction patterns, event binding,
// import systems, platform conditionals, and feature-gap workarounds.
class LanguageStrategy
{
public:
    explicit LanguageStrategy(const LanguageTraits& traits) : m_traits(traits) {}
    virtual ~LanguageStrategy() = default;

    [[nodiscard]] const LanguageTraits& get_traits() const { return m_traits; }

    // ---- Core code generation (Phase 4 stubs, migrated incrementally) ----

    // Emit widget construction code (new/create/init patterns vary per language family)
    virtual void EmitConstruction(Code& code, Node* node) = 0;

    // Emit event binding code (Bind/connect/signal patterns vary per language)
    virtual void EmitEventBinding(Code& code, Node* node, NodeEvent* event) = 0;

    // Emit import/module/use statement for the given module name
    virtual void EmitImport(Code& code, std::string_view module) = 0;

    // Emit variable declaration with language-appropriate syntax
    virtual void EmitVarDecl(Code& code, std::string_view type, std::string_view name) = 0;

    // Query whether a specific feature/property is supported in this language
    [[nodiscard]] virtual bool IsFeatureSupported(Node* node, GenEnum::PropName prop) = 0;

    // ---- Platform conditionals ----

    // Emit platform-conditional begin (e.g., #if defined(__WINDOWS__), if wx.Platform == "msw")
    // If conditional is non-empty, it is AND-ed with the platform expression (per-language syntax).
    virtual void EmitPlatformBegin(Code& code, std::string_view platforms,
                                   std::string_view conditional = {}) = 0;

    // Emit a block gated only by the user condition (no platform check).
    // Used when all platforms are enabled but a conditional is specified.
    virtual void EmitConditionalOnly([[maybe_unused]] Code& code,
                                     [[maybe_unused]] std::string_view conditional)
    {
    }

    // Emit platform-conditional end (e.g., #endif, unindent, "end")
    virtual void EmitPlatformEnd(WriteCode* writer) = 0;

    // ---- Class name mapping ----

    // Map a wxWidgets class name to language-appropriate form.
    // e.g., "wxButton" → "wxButton" (C++), "wx.Button" (Python), "Wx::Button" (Ruby)
    [[nodiscard]] virtual std::string MapClassName(std::string_view wx_class_name) = 0;

    // ---- Call-form spelling (kwxFFI languages) ----

    // The wrapper's type name for `wx_class`, derived from `traits.class_type_style`:
    // wxFrame -> Frame (Go, Rust), wxframe_t (Fortran), wxFrame (TypeScript, Julia, LuaJIT).
    [[nodiscard]] virtual std::string ClassTypeName(std::string_view wx_class);

    // The wrapper's constructor symbol for `wx_class`, derived from `traits.ctor_style`:
    // NewFrame (Go), createWxFrame (TypeScript), wx_frame_create (Fortran), wxFrame (Julia),
    // Create (LuaJIT), Frame::new (Rust). Returns an empty string when the language has no
    // wrapper constructor convention.
    [[nodiscard]] virtual std::string ConstructorName(std::string_view wx_class);

    // How `method` is named relative to `receiver`. Returns the text an argument list follows, so
    // a complete call is MethodCall(receiver, method) + args + ")". The default uses the
    // language's member operator (`receiver.method(`); a language whose methods take the receiver
    // as their first argument places it inside the parenthesis.
    [[nodiscard]] virtual std::string MethodCall(std::string_view receiver,
                                                 std::string_view method);

    // ---- Image data emission ----

    // Write embedded image data for a single image (raw bytes, base64, etc.)
    virtual void EmitImageData(Code& code, const EmbeddedImage* embed, WriteCode* writer) = 0;

protected:
    const LanguageTraits& m_traits;

    LanguageStrategy(const LanguageStrategy&) = default;
    LanguageStrategy& operator=(const LanguageStrategy&) = delete;
    LanguageStrategy(LanguageStrategy&&) = default;
    LanguageStrategy& operator=(LanguageStrategy&&) = delete;
};

// Factory: create the appropriate LanguageStrategy for the given language.
// Returns nullptr for non-code-generation languages (XRC, XML).
[[nodiscard]] std::unique_ptr<LanguageStrategy> CreateLanguageStrategy(GenLang language);
