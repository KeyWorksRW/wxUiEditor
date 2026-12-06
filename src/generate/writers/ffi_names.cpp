/////////////////////////////////////////////////////////////////////////////
// Purpose:   Identifier and form-name spellings shared by the six kwxFFI emitters
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "ffi_names.h"

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler

using namespace GenEnum;

std::vector<std::string> SplitTokens(std::string_view name)
{
    std::vector<std::string> tokens;
    std::string current;
    for (const char character: name)
    {
        if (character == '_' || character == '-' || character == '.')
        {
            if (!current.empty())
            {
                tokens.emplace_back(current);
                current.clear();
            }
            continue;
        }
        if (std::isupper(static_cast<unsigned char>(character)) != 0 && !current.empty())
        {
            tokens.emplace_back(current);
            current.clear();
        }
        current += static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    if (!current.empty())
    {
        tokens.emplace_back(current);
    }

    // Expand the two spellings the C3 table treats as compound identifiers.
    std::vector<std::string> expanded;
    for (const std::string& token: tokens)
    {
        if (token == "mainframe")
        {
            expanded.emplace_back("main");
            expanded.emplace_back("frame");
        }
        else if (token == "dlg")
        {
            expanded.emplace_back("dialog");
        }
        else
        {
            expanded.emplace_back(token);
        }
    }
    return expanded;
}

std::string JoinSnake(const std::vector<std::string>& tokens)
{
    std::string result;
    for (const std::string& token: tokens)
    {
        if (!result.empty())
        {
            result += '_';
        }
        result += token;
    }
    return result;
}

std::string JoinPascal(const std::vector<std::string>& tokens)
{
    std::string result;
    for (const std::string& token: tokens)
    {
        if (token.empty())
        {
            continue;
        }
        result += static_cast<char>(std::toupper(static_cast<unsigned char>(token[0])));
        result += token.substr(1);
    }
    return result;
}

bool IsSnakeLanguage(GenLang language)
{
    return language == GenLang::julia || language == GenLang::luajit || language == GenLang::rust ||
           language == GenLang::fortran;
}

std::string MakeIdentifier(std::string_view raw_name, GenLang language)
{
    std::string name(raw_name);
    if (name.starts_with("m_"))
    {
        name.erase(0, 2);
    }
    const std::vector<std::string> tokens = SplitTokens(name);
    if (IsSnakeLanguage(language))
    {
        return JoinSnake(tokens);
    }
    std::string camel = JoinPascal(tokens);
    if (!camel.empty())
    {
        camel[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(camel[0])));
    }
    return camel;
}

std::string DefaultVarName(Node* node)
{
    const std::string class_name(node->get_DeclName());
    if (class_name == "wxTextCtrl")
    {
        return "text_ctrl";
    }
    if (class_name == "wxBoxSizer" || class_name.ends_with("Sizer"))
    {
        return "sizer";
    }
    if (class_name == "wxStaticBitmap")
    {
        return "bitmap";
    }
    if (class_name == "wxStdDialogButtonSizer")
    {
        return "std_btn";
    }
    if (class_name == "wxMenuItem")
    {
        return "menu_item";
    }
    return class_name;
}

std::string NodeVarName(Node* node, GenLang language)
{
    if (node->HasValue(prop_var_name) && !node->as_string(prop_var_name).empty())
    {
        return MakeIdentifier(node->as_string(prop_var_name), language);
    }
    return MakeIdentifier(DefaultVarName(node), language);
}

std::string GetGoFormReceiver(Node* form)
{
    if (form && form->is_Gen(gen_wxDialog))
    {
        return "state.dialog";
    }
    return "state.frame";
}

std::string GetGoParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer: the
    // sizer only positions it. Climb past sizers to the owning form or container.
    while (parent && parent->is_Sizer())
    {
        parent = parent->get_Parent();
    }
    if (parent && parent->is_Form())
    {
        return GetGoFormReceiver(parent) + ".Ptr()";
    }
    if (parent)
    {
        return std::string(parent->get_NodeName(GenLang::go)) + ".Ptr()";
    }
    return "nil";
}

std::string GetTypeScriptFormVar(Node* form)
{
    if (form && form->is_Gen(gen_wxWizard))
    {
        return "wizard";
    }
    if (form && form->is_Gen(gen_wxDialog))
    {
        return "dialog";
    }
    return "frame";
}

std::string GetTypeScriptParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer.
    while (parent && parent->is_Sizer())
    {
        parent = parent->get_Parent();
    }
    if (parent && parent->is_Form())
    {
        return GetTypeScriptFormVar(parent) + ".ptr";
    }
    if (parent)
    {
        return std::string(parent->get_NodeName(GenLang::typescript)) + ".ptr";
    }
    return "null";
}

std::string GetRustFormVar(Node* form)
{
    if (form && form->is_Gen(gen_wxDialog))
    {
        return "dialog";
    }
    return "frame";
}

std::string GetJuliaFormVar(Node* form)
{
    if (form && form->is_Gen(gen_wxDialog))
    {
        return "dialog";
    }
    return "frame";
}

std::string GetJuliaParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer: the
    // sizer only positions it. Climb past sizers to the owning form or container.
    while (parent && parent->is_Sizer())
    {
        parent = parent->get_Parent();
    }
    if (parent && parent->is_Form())
    {
        return GetJuliaFormVar(parent);
    }
    if (parent)
    {
        // Use the same spelling the emitter writes into the construction line (get_NodeName),
        // not MakeIdentifier(): a Julia local keeps the form's var_name case (deltaSizer).
        return std::string(parent->get_NodeName(GenLang::julia));
    }
    return "nothing";
}

std::string GetFortranFormVar(Node* /* form */)
{
    // Fortran's generated entry declares the form handle as `form_window` whatever the class is
    // (gen_fortran.cpp: `type(<type>) :: form_window`), so there is one spelling to emit.
    return "form_window";
}

std::string GetFortranParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer: the
    // sizer only positions it. Climb past sizers to the owning form or container.
    while (parent && parent->is_Sizer())
    {
        parent = parent->get_Parent();
    }
    if (parent && parent->is_Form())
    {
        return GetFortranFormVar(parent);
    }
    if (parent)
    {
        // Use the same spelling the emitter writes into the construction line (get_NodeName).
        return std::string(parent->get_NodeName(GenLang::fortran));
    }
    return "parent_window";
}

std::string GetLuaJITFormVar(Node* form)
{
    if (form && form->is_Gen(gen_wxDialog))
    {
        return "dialog";
    }
    return "frame";
}

std::string GetLuaJITParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer: the
    // sizer only positions it. Climb past sizers to the owning form or container.
    while (parent && parent->is_Sizer())
    {
        parent = parent->get_Parent();
    }
    if (parent && parent->is_Form())
    {
        return GetLuaJITFormVar(parent);
    }
    if (parent)
    {
        // Use the same spelling the emitter writes into the construction line (get_NodeName),
        // not MakeIdentifier(): a LuaJIT local keeps the form's var_name case (deltaSizer).
        return std::string(parent->get_NodeName(GenLang::luajit));
    }
    return "parent";
}

std::string GetRustParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer.
    while (parent && parent->is_Sizer())
    {
        parent = parent->get_Parent();
    }
    if (parent && parent->is_Form())
    {
        return "&" + GetRustFormVar(parent);
    }
    if (parent)
    {
        return "&" + NodeVarName(parent, GenLang::rust);
    }
    return "&NO_PARENT";
}

FfiFormInfo GetFfiFormInfo(Node* form, GenLang language)
{
    std::string source;
    if (form && Project.get_ProjectNode())
    {
        auto [path, has_base_file] = Project.GetOutputPath(form, language);
        if (has_base_file)
        {
            const std::string full(path.c_str());
            const size_t slash = full.find_last_of("/\\");
            source = slash == std::string::npos ? full : full.substr(slash + 1);
            const size_t dot_position = source.rfind('.');
            if (dot_position != std::string::npos)
            {
                source.erase(dot_position);
            }
        }
    }
    if (source.empty() && form)
    {
        source = form->as_string(prop_class_name);
    }

    FfiFormInfo info;
    info.basename = source;
    const std::vector<std::string> tokens = SplitTokens(source);
    info.snake = JoinSnake(tokens);
    info.pascal_name = JoinPascal(tokens);
    info.camel = info.pascal_name;
    if (!info.camel.empty())
    {
        info.camel[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(info.camel[0])));
    }
    return info;
}
