/////////////////////////////////////////////////////////////////////////////
// Purpose:   Rust language strategy for code generation
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "strategy_rust.h"

#include <string>
#include <string_view>

#include "utils.h"  // ConvertToSnakeCase

RustStrategy::RustStrategy(const LanguageTraits& traits) : FFIStrategy(traits) {}

std::string RustStrategy::MapClassName(std::string_view wx_class_name)
{
    // wxButton -> Button (Rust wrapper uses bare type names)
    if (!wx_class_name.starts_with("wx"))
    {
        return std::string(wx_class_name);
    }

    return std::string(wx_class_name.substr(2));
}

// Rust wrapper types strip the wx prefix (src/frame.rs:12 `pub struct Frame`), constructors are
// associated functions (src/frame.rs:154 `pub fn new`), and methods are inherent snake_case
// members invoked with `.` (src/frame.rs:107 `pub fn set_title`).
std::string RustStrategy::ClassTypeName(std::string_view wx_class)
{
    return LanguageStrategy::ClassTypeName(wx_class);
}

// `Frame::new` is the short builder (parent + title); a form with a declared size uses
// `Frame::new_full` (src/frame.rs:161). GenRustFormCtor() spells the one the form needs, so this
// name is the short form.
std::string RustStrategy::ConstructorName(std::string_view wx_class)
{
    return LanguageStrategy::ConstructorName(wx_class);
}

std::string RustStrategy::MethodCall(std::string_view receiver, std::string_view method)
{
    std::string call(receiver);
    call += m_traits.member_operator;
    call += ConvertToSnakeCase(method);
    call += '(';
    return call;
}
