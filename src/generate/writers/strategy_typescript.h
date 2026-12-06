/////////////////////////////////////////////////////////////////////////////
// Purpose:   TypeScript language strategy for code generation
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include "strategy_ffi.h"

class TypeScriptStrategy : public FFIStrategy
{
public:
    explicit TypeScriptStrategy(const LanguageTraits& traits);

    void EmitPlatformBegin(Code& code, std::string_view platforms,
                           std::string_view conditional = {}) override;
    void EmitConditionalOnly(Code& code, std::string_view conditional) override;
    void EmitImport(Code& code, std::string_view module) override;
    void EmitVarDecl(Code& code, std::string_view type, std::string_view name) override;

    // The kwx TypeScript corpus keeps the "wx" prefix on wrapper class names (wxFrame,
    // wxButton), so names are passed through unchanged.
    [[nodiscard]] std::string MapClassName(std::string_view wx_class_name) override;

    // TypeScript: wxFrame -> wxFrame, createWxFrame(...), receiver.Method(...)
    // (wxFrame_gen.ts:17/229 `export class wxFrame`, `createWxFrame`).
    [[nodiscard]] std::string ClassTypeName(std::string_view wx_class) override;
    [[nodiscard]] std::string ConstructorName(std::string_view wx_class) override;
    [[nodiscard]] std::string MethodCall(std::string_view receiver,
                                         std::string_view method) override;
};
