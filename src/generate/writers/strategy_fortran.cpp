/////////////////////////////////////////////////////////////////////////////
// Purpose:   Fortran language strategy for code generation
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-30-2026]

#include "strategy_fortran.h"

#include "code.h"        // Code -- Helper class for generating code
#include "write_code.h"  // WriteCode class

FortranStrategy::FortranStrategy(const LanguageTraits& traits) : FFIStrategy(traits) {}

std::string FortranStrategy::MapClassName(std::string_view wx_class_name)
{
    // wxButton → wx_Button (Fortran uses wx_ prefix as part of the type name)
    if (!wx_class_name.starts_with("wx"))
    {
        return std::string(wx_class_name);
    }

    std::string result("wx_");
    result += wx_class_name.substr(2);
    return result;
}

// Fortran wrapper types are `<lower_snake>_t` (kwxFortran/wx/wx_frame.f90:204 `type(wxframe_t)`),
// constructors are `<snake class>_create` (:204 `wx_frame_create`), and a method takes `self` as
// its first argument (:136 `wx_frame_set_title(self, text)`).
std::string FortranStrategy::ClassTypeName(std::string_view wx_class)
{
    return LanguageStrategy::ClassTypeName(wx_class);
}

std::string FortranStrategy::ConstructorName(std::string_view wx_class)
{
    return LanguageStrategy::ConstructorName(wx_class);
}

std::string FortranStrategy::MethodCall(std::string_view receiver, std::string_view method)
{
    std::string call(method);
    call += '(';
    call += receiver;
    call += ", ";
    return call;
}

void FortranStrategy::EmitPlatformBegin(Code& code, std::string_view platforms,
                                        std::string_view conditional)
{
    // Fortran uses preprocessor directives for platform conditionals
    bool has_prior = false;

    if (platforms.find("Windows") != std::string_view::npos)
    {
        code.Eol() << "#if defined(_WIN32)";
        has_prior = true;
    }
    if (platforms.find("Unix") != std::string_view::npos)
    {
        if (has_prior)
        {
            code << " || ";
        }
        else
        {
            code.Eol() << "#if ";
            has_prior = true;
        }
        code << "defined(__unix__)";
    }
    if (platforms.find("Mac") != std::string_view::npos)
    {
        if (has_prior)
        {
            code << " || ";
        }
        else
        {
            code.Eol() << "#if ";
            has_prior = true;
        }
        code << "defined(__APPLE__)";
    }

    if (!conditional.empty())
    {
        if (has_prior)
        {
            code << " && ";
        }
        else
        {
            code.Eol() << "#if ";
            has_prior = true;
        }
        code << conditional;
    }
}

void FortranStrategy::EmitConditionalOnly(Code& code, std::string_view conditional)
{
    code.Eol() << "#if " << conditional;
}

void FortranStrategy::EmitPlatformEnd(WriteCode* writer)
{
    // Caller guarantees EmitPlatformBegin was invoked first with valid platforms.
    writer->writeLine("#endif");
}

void FortranStrategy::EmitImport(Code& code, std::string_view module)
{
    // Fortran: use <module>
    code.Str("use ").Str(module);
}

void FortranStrategy::EmitVarDecl(Code& code, std::string_view type, std::string_view name)
{
    // Fortran: type(c_ptr) :: name  (for opaque handles)
    if (type.empty())
    {
        code.Str("type(c_ptr) :: ").Str(name);
    }
    else
    {
        code.Str(type).Str(" :: ").Str(name);
    }
}
