/////////////////////////////////////////////////////////////////////////////
// Purpose:   Go language strategy for code generation
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include "strategy_ffi.h"

class GoStrategy : public FFIStrategy
{
public:
    explicit GoStrategy(const LanguageTraits& traits);

    void EmitPlatformBegin(Code& code, std::string_view platforms,
                           std::string_view conditional = {}) override;
    void EmitConditionalOnly(Code& code, std::string_view conditional) override;
    void EmitImport(Code& code, std::string_view module) override;
    void EmitVarDecl(Code& code, std::string_view type, std::string_view name) override;

    // wxButton → Button (Go uses package-qualified: wx.Button)
    [[nodiscard]] std::string MapClassName(std::string_view wx_class_name) override;

    // Go: wxFrame -> Frame, NewFrame(...), receiver.Method(...)
    [[nodiscard]] std::string ClassTypeName(std::string_view wx_class) override;
    [[nodiscard]] std::string ConstructorName(std::string_view wx_class) override;
    [[nodiscard]] std::string MethodCall(std::string_view receiver,
                                         std::string_view method) override;
};
