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
#include <unordered_set>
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

std::string DefaultVarName(const Node* node)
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

std::string NodeVarName(const Node* node, GenLang language)
{
    if (node->HasValue(prop_var_name) && !node->as_string(prop_var_name).empty())
    {
        return MakeIdentifier(node->as_string(prop_var_name), language);
    }
    return MakeIdentifier(DefaultVarName(node), language);
}

// The base spelling an emitter writes for a node's wrapper local. Every kwxFFI emitter spells the
// local with node->get_NodeName(language), except Rust, whose locals Code::NodeName() respells
// snake_case through NodeVarName(). FfiLocalName() must start from the same base or a construction
// line and a later reference would disagree.
static std::string FfiLocalBaseName(const Node* node, GenLang language)
{
    if (language == GenLang::rust)
    {
        return NodeVarName(node, GenLang::rust);
    }
    return std::string(node->get_NodeName(language));
}

// True for the nodes whose emitted construction declares a wrapper local. A form is the enclosing
// function, a menu item is appended straight to its menu, and a spacer emits no object of its own
// -- reserving a name for them would rename an unrelated control for no reason. A submenu is the
// same for the C-family lanes, but the TypeScript branch of SubMenuGenerator::ConstructionCode()
// and the Fortran branch (which assigns `submenu = wx_menu_create(...)`) both declare a wrapper
// local, so its name must be reserved like any other control.
static bool EmitsFfiLocal(const Node* node, GenLang language)
{
    if (node->is_Gen(gen_submenu))
    {
        return language == GenLang::typescript || language == GenLang::fortran ||
               language == GenLang::go || language == GenLang::luajit;
    }
    // A pseudo toolbar child emits a call on its parent toolbar and declares no wrapper local of
    // its own; reserving a name for it would rename an unrelated control for no reason. (Its
    // `var_name` is also the node's only name, so before this it was declared as an unknown type.)
    if (IsFfiToolBarChild(node))
    {
        return false;
    }
    // An infobar_btn (IsFfiInfoBarChild) declares no local either, but it is deliberately NOT
    // excluded here: it carries no var_name and no class_name, so dropping it would renumber the
    // locals of every other unnamed node in all six lanes. The name it reserves falls through to
    // the default below and is never emitted -- its only statement names the parent wxInfoBar.
    return !node->is_Form() && !node->is_Gen(gen_wxMenuItem) && !node->is_Gen(gen_separator) &&
           !node->is_Gen(gen_spacer);
}

// Mirrors Node::GenerateUniqueNameFromBase(): strip trailing digits and one trailing '_', then
// append 2, 3, ... until the candidate is unused.
static std::string MakeUniqueFfiName(std::string_view base_name,
                                     const std::unordered_set<std::string>& used)
{
    const std::string base(base_name);
    if (!used.contains(base))
    {
        return base;
    }

    std::string stem(base);
    while (!stem.empty() && std::isdigit(static_cast<unsigned char>(stem.back())) != 0)
    {
        stem.erase(stem.size() - 1, 1);
    }
    if (stem.empty())
    {
        return base;
    }
    if (stem.back() == '_')
    {
        stem.erase(stem.size() - 1, 1);
    }
    if (stem.empty())
    {
        return base;
    }

    std::string candidate(stem);
    for (int suffix = 2; used.contains(candidate); ++suffix)
    {
        candidate = stem + std::to_string(suffix);
    }
    return candidate;
}

std::string FfiLocalName(const Node* node, GenLang language)
{
    if (node == nullptr)
    {
        return {};
    }

    const std::string base_name = FfiLocalBaseName(node, language);
    // Node::get_Form() is non-const, so walk the parents through the const accessors instead.
    const Node* form = node;
    while (form != nullptr && !form->is_Form())
    {
        form = form->get_Parent();
    }
    if (form == nullptr || form == node)
    {
        return base_name;
    }

    // Pre-order over the form's tree -- the order GenConstruction() emits -- so the first node to
    // claim a name keeps it and every later duplicate is suffixed. Resolving the same node twice
    // yields the same name, so a construction line and each later reference agree.
    std::unordered_set<std::string> used;
    std::string resolved;
    bool found_target = false;

    auto walk = [&](const Node* current, auto&& walk_fn) -> void
    {
        if (found_target || current == nullptr)
        {
            return;
        }

        if (current == node)
        {
            resolved = MakeUniqueFfiName(base_name, used);
            found_target = true;
            return;
        }

        if (current != form && EmitsFfiLocal(current, language))
        {
            used.insert(MakeUniqueFfiName(FfiLocalBaseName(current, language), used));
        }

        for (const auto& child: current->get_ChildNodePtrs())
        {
            walk_fn(child.get(), walk_fn);
        }
    };

    walk(form, walk);

    return found_target ? resolved : base_name;
}

std::string GetFfiDeclClass(Node* node)
{
    if (node == nullptr)
    {
        return {};
    }
    if (node->is_Gen(gen_BookPage) || node->is_Gen(gen_TreePage) || node->is_Gen(gen_PanelForm))
    {
        return "wxPanel";
    }
    // A submenu is a wxMenu handed to its parent through wx_menu_append_sub(); the meta name
    // `submenu` is not a wrapper class, so the Fortran emitter would declare `type(submenu_t)`.
    if (node->is_Gen(gen_submenu))
    {
        return "wxMenu";
    }
    // A 3-state checkbox is a wxCheckBox with wxCHK_3STATE, not a class of its own: kwxFortran has
    // neither a `check3_state` module nor a `check3state_t` derived type, so the raw decl name made
    // the generated file `use check3_state` and `type(check3state_t)`, which cannot resolve.
    if (node->is_Gen(gen_Check3State))
    {
        return "wxCheckBox";
    }
    // A close button is a wxBitmapButton (gen_close_btn.cpp); the meta name `CloseButton` is not a
    // wrapper class, so the Fortran walk would declare `type(closebutton_t)` and `use
    // close_button`, neither of which exists in kwxFortran.
    if (node->is_Gen(gen_CloseButton))
    {
        return "wxBitmapButton";
    }
    return std::string(node->get_DeclName());
}

bool IsFfiToolBarChild(const Node* node)
{
    if (node == nullptr)
    {
        return false;
    }
    return node->is_Gen(gen_auitool) || node->is_Gen(gen_auitool_label) ||
           node->is_Gen(gen_auitool_spacer) || node->is_Gen(gen_auitool_stretchable) ||
           node->is_Gen(gen_tool) || node->is_Gen(gen_tool_dropdown) ||
           node->is_Gen(gen_toolSeparator) || node->is_Gen(gen_toolStretchable) ||
           // A ribbon tool is the same kind of pseudo child: it emits one AddTool() call on its
           // parent wxRibbonToolBar and declares no wrapper object, so neither `use ribbon_tool`
           // nor `type(ribbontool_t)` can resolve (kwxFortran has neither the module nor the
           // derived type).
           node->is_Gen(gen_ribbonTool);
}

bool IsFfiInfoBarChild(const Node* node)
{
    return node != nullptr && node->is_Gen(gen_infobar_btn);
}

bool IsFfiRibbonChild(const Node* node)
{
    return node != nullptr &&
           (node->is_Gen(gen_ribbonButton) || node->is_Gen(gen_ribbonGalleryItem));
}

std::string GetGoFormReceiver(Node* form)
{
    if (form && form->is_Gen(gen_wxDialog))
    {
        return "state.dialog";
    }
    if (form && form->is_Gen(gen_PanelForm))
    {
        return "state.panel";
    }
    return "state.frame";
}

std::string GetFfiContentWindowRef(const Node* container, GenLang language)
{
    const std::string local = FfiLocalName(container, language);
    switch (language)
    {
        case GenLang::fortran:
            // A Fortran function result cannot be passed to the polymorphic `class(wxwindow_t)`
            // parent dummy, so CollapsiblePaneGenerator::SettingsCode() materializes the handle in
            // `<local>_content` first. This names that local.
            return local + "_content";

        case GenLang::go:
            // GetPane() returns unsafe.Pointer (collapsiblepane_gen.go:49), which is exactly what a
            // wx.NewXxx parent argument declares -- no .Ptr() is appended.
            return local + ".GetPane()";

        case GenLang::julia:
            // get_pane(obj) -> wxWindowRef (wxcollapsiblepane_gen.jl:39).
            return "get_pane(" + local + ")";

        case GenLang::luajit:
            // M.GetPane(self) -> wxWindow (wxcollapsiblepane_gen.lua:46).
            return local + ":GetPane()";

        case GenLang::rust:
            // get_pane(&self) -> Option<Window> (src/collapsible_pane.rs:86); the pane window
            // always exists once the pane has been created.
            return local + ".get_pane().unwrap()";

        default:  // GenLang::typescript
            // GetPane(): wxWindow | null (wxCollapsiblePane_gen.ts:33).
            return local + ".GetPane()!";
    }
}

std::string GetGoParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer: the
    // sizer only positions it. The exception is a wxStaticBoxSizer: its children are parented to
    // the static box the generator creates beside the sizer (`<sizer>_box`, see
    // StaticBoxSizerGenerator::ConstructionCode). Climb past sizers to the owning form or
    // container.
    const Node* static_box_sizer = nullptr;
    while (parent && parent->is_Sizer())
    {
        if (static_box_sizer == nullptr && parent->is_Gen(gen_wxStaticBoxSizer))
        {
            static_box_sizer = parent;
        }
        parent = parent->get_Parent();
    }
    if (static_box_sizer)
    {
        return FfiLocalName(static_box_sizer, GenLang::go) + "_box.Ptr()";
    }
    if (parent && parent->is_Form())
    {
        return GetGoFormReceiver(parent) + ".Ptr()";
    }
    if (parent && parent->is_Gen(gen_wxCollapsiblePane))
    {
        // The pane's content window, not the pane: see GetFfiContentWindowRef().
        return GetFfiContentWindowRef(parent, GenLang::go);
    }
    if (parent)
    {
        return FfiLocalName(parent, GenLang::go) + ".Ptr()";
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
    if (form && form->is_Gen(gen_PanelForm))
    {
        return "panel";
    }
    return "frame";
}

std::string GetTypeScriptParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer. The
    // exception is a wxStaticBoxSizer: its children are parented to the static box the generator
    // creates beside the sizer (`<sizer>_box`, see StaticBoxSizerGenerator::ConstructionCode).
    const Node* static_box_sizer = nullptr;
    while (parent && parent->is_Sizer())
    {
        if (static_box_sizer == nullptr && parent->is_Gen(gen_wxStaticBoxSizer))
        {
            static_box_sizer = parent;
        }
        parent = parent->get_Parent();
    }
    if (static_box_sizer)
    {
        return FfiLocalName(static_box_sizer, GenLang::typescript) + "_box.ptr";
    }
    if (parent && parent->is_Form())
    {
        return GetTypeScriptFormVar(parent) + ".ptr";
    }
    if (parent && parent->is_Gen(gen_wxCollapsiblePane))
    {
        // The pane's content window, not the pane: see GetFfiContentWindowRef().
        return GetFfiContentWindowRef(parent, GenLang::typescript) + ".ptr";
    }
    if (parent)
    {
        return FfiLocalName(parent, GenLang::typescript) + ".ptr";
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
    if (form && form->is_Gen(gen_PanelForm))
    {
        return "panel";
    }
    return "frame";
}

std::string GetJuliaParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer. The
    // exception is a wxStaticBoxSizer: its children are parented to the static box the generator
    // creates beside the sizer (`<sizer>_box`, see StaticBoxSizerGenerator::ConstructionCode).
    const Node* static_box_sizer = nullptr;
    while (parent && parent->is_Sizer())
    {
        if (static_box_sizer == nullptr && parent->is_Gen(gen_wxStaticBoxSizer))
        {
            static_box_sizer = parent;
        }
        parent = parent->get_Parent();
    }
    if (static_box_sizer)
    {
        return FfiLocalName(static_box_sizer, GenLang::julia) + "_box";
    }
    if (parent && parent->is_Form())
    {
        return GetJuliaFormVar(parent);
    }
    if (parent && parent->is_Gen(gen_wxCollapsiblePane))
    {
        // The pane's content window, not the pane: see GetFfiContentWindowRef().
        return GetFfiContentWindowRef(parent, GenLang::julia);
    }
    if (parent)
    {
        // Use the same spelling the emitter writes into the construction line (FfiLocalName),
        // not MakeIdentifier(): a Julia local keeps the form's var_name case (deltaSizer).
        return FfiLocalName(parent, GenLang::julia);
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
    // A control inside a sizer is still parented to the container window, not the sizer. The
    // exception is a wxStaticBoxSizer: its children are parented to the static box the generator
    // creates beside the sizer (`<sizer>_box`, see StaticBoxSizerGenerator::ConstructionCode).
    const Node* static_box_sizer = nullptr;
    while (parent && parent->is_Sizer())
    {
        if (static_box_sizer == nullptr && parent->is_Gen(gen_wxStaticBoxSizer))
        {
            static_box_sizer = parent;
        }
        parent = parent->get_Parent();
    }
    if (static_box_sizer)
    {
        return FfiLocalName(static_box_sizer, GenLang::fortran) + "_box";
    }
    if (parent && parent->is_Form())
    {
        return GetFortranFormVar(parent);
    }
    if (parent && parent->is_Gen(gen_wxCollapsiblePane))
    {
        // The handle CollapsiblePaneGenerator::SettingsCode() materialized from
        // wx_collapsible_pane_get_pane(); a function result cannot go straight into the
        // polymorphic `class(wxwindow_t)` parent dummy.
        return GetFfiContentWindowRef(parent, GenLang::fortran);
    }
    if (parent)
    {
        // Use the same spelling the emitter writes into the construction line (FfiLocalName).
        return FfiLocalName(parent, GenLang::fortran);
    }
    return "parent_window";
}

std::string GetLuaJITFormVar(Node* form)
{
    if (form && form->is_Gen(gen_wxDialog))
    {
        return "dialog";
    }
    if (form && form->is_Gen(gen_PanelForm))
    {
        return "panel";
    }
    return "frame";
}

std::string GetLuaJITParentRef(Node* child)
{
    Node* parent = child ? child->get_Parent() : nullptr;
    // A control inside a sizer is still parented to the container window, not the sizer: the
    // sizer only positions it. The exception is a wxStaticBoxSizer: its children are parented to
    // the static box the generator creates beside the sizer (`<sizer>_box`, see
    // StaticBoxSizerGenerator::ConstructionCode). Climb past sizers to the owning form or
    // container.
    const Node* static_box_sizer = nullptr;
    while (parent && parent->is_Sizer())
    {
        if (static_box_sizer == nullptr && parent->is_Gen(gen_wxStaticBoxSizer))
        {
            static_box_sizer = parent;
        }
        parent = parent->get_Parent();
    }
    if (static_box_sizer)
    {
        return FfiLocalName(static_box_sizer, GenLang::luajit) + "_box";
    }
    if (parent && parent->is_Form())
    {
        return GetLuaJITFormVar(parent);
    }
    if (parent && parent->is_Gen(gen_wxCollapsiblePane))
    {
        // The pane's content window, not the pane: see GetFfiContentWindowRef().
        return GetFfiContentWindowRef(parent, GenLang::luajit);
    }
    if (parent)
    {
        // Use the same spelling the emitter writes into the construction line (FfiLocalName),
        // not MakeIdentifier(): a LuaJIT local keeps the form's var_name case (deltaSizer).
        return FfiLocalName(parent, GenLang::luajit);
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
    if (parent && parent->is_Gen(gen_wxCollapsiblePane))
    {
        // The pane's content window: get_pane() yields the owned Window value, and `&` on that
        // temporary is valid for the duration of the enclosing construction statement, which is
        // what the constructors take as `&impl WxWindow`.
        return "&" + GetFfiContentWindowRef(parent, GenLang::rust);
    }
    if (parent)
    {
        return "&" + FfiLocalName(parent, GenLang::rust);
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
