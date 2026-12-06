/////////////////////////////////////////////////////////////////////////////
// Purpose:   LuaJIT language strategy for code generation
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-30-2026]

#include "strategy_luajit.h"

#include "code.h"        // Code -- Helper class for generating code
#include "write_code.h"  // WriteCode class

LuaJITStrategy::LuaJITStrategy(const LanguageTraits& traits) : FFIStrategy(traits) {}

std::string LuaJITStrategy::MapClassName(std::string_view wx_class_name)
{
    // wxButton → Button (LuaJIT uses module-qualified: wx.Frame)
    if (!wx_class_name.starts_with("wx"))
    {
        return std::string(wx_class_name);
    }

    return std::string(wx_class_name.substr(2));
}

// The LuaJIT module table is named after the wx class (kwxLuaJIT/wx/wxframe_gen.lua:22), a
// constructor is the module's `Create` (:22), and a method is a colon method (:79
// `function M:SetTitle(text)` called as `handle:SetTitle(...)`).
std::string LuaJITStrategy::ClassTypeName(std::string_view wx_class)
{
    return LanguageStrategy::ClassTypeName(wx_class);
}

// Every kwxLuaJIT wrapper lives in the master module table as `wx_classes.wx<ClassName>` and its
// factory is that table's `Create`, so a constructor is the module path plus `.Create`. The
// default `Create` alone would lose the module table it is reached through.
std::string LuaJITStrategy::ConstructorName(std::string_view wx_class)
{
    return "wx_classes." + ClassTypeName(wx_class) + ".Create";
}

std::string LuaJITStrategy::MethodCall(std::string_view receiver, std::string_view method)
{
    return LanguageStrategy::MethodCall(receiver, method);
}

void LuaJITStrategy::EmitPlatformBegin(Code& code, std::string_view platforms,
                                       std::string_view conditional)
{
    // LuaJIT: ffi.os check
    bool has_prior = false;

    auto emit_condition = [&](std::string_view platform_name, std::string_view os_value)
    {
        if (platforms.find(platform_name) != std::string_view::npos)
        {
            if (has_prior)
            {
                code << m_traits.logical_or;
            }
            else
            {
                code.Eol() << "if ";
                has_prior = true;
            }
            code << "ffi.os == \"" << os_value << "\"";
        }
    };

    emit_condition("Windows", "Windows");
    emit_condition("Unix", "Linux");
    emit_condition("Mac", "OSX");

    if (!conditional.empty())
    {
        if (has_prior)
        {
            code << m_traits.logical_and;
        }
        else
        {
            code.Eol() << "if ";
            has_prior = true;
        }
        code << conditional;
    }

    if (has_prior)
    {
        code << " then";
    }
}

void LuaJITStrategy::EmitConditionalOnly(Code& code, std::string_view conditional)
{
    code.Eol() << "if " << conditional << " then";
}

void LuaJITStrategy::EmitImport(Code& code, std::string_view module)
{
    // LuaJIT: local module = require("module")
    auto alias = module;
    if (auto dot = alias.rfind('.'); dot != std::string_view::npos)
        alias = alias.substr(dot + 1);
    code.Str("local ").Str(alias).Str(" = require(\"").Str(module).Str("\")");
}

void LuaJITStrategy::EmitVarDecl(Code& code, std::string_view /* type */, std::string_view name)
{
    // LuaJIT: local name
    code.Str("local ").Str(name);
}
