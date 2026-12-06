/////////////////////////////////////////////////////////////////////////////
// Purpose:   Generate Fortran code via kwxFFI
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "gen_fortran.h"

#include <set>
#include <string>

#include <wx/utils.h>  // wxGetEnv

#include "base_generator.h"   // BaseGenerator -- Base widget generator class
#include "code.h"             // Code -- Helper class for generating code
#include "comment_blocks.h"   // Shared generated comment blocks
#include "ffi_names.h"        // GetFfiFormInfo, MakeIdentifier, GetFfiClassName
#include "ffi_roles.h"        // GetFfiRoleOwner
#include "gen_common.h"       // Common component functions
#include "image_gen.h"        // Functions for generating embedded images
#include "image_handler.h"    // ImageHandler class
#include "language_traits.h"  // LanguageStrategy::ClassTypeName
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "write_code.h"       // Write code to Scintilla or file

using namespace GenEnum;

// True when the node's construction emits a Fortran local that the body assigns to. A form is
// declared separately as `form_window`; a menu item is appended straight to its menu (no wrapper
// object); a spacer and a submenu emit nothing for Fortran.
[[nodiscard]] static bool NeedsFortranLocal(Node* node)
{
    if (node->is_Form() || node->is_Gen(gen_wxMenuItem) || node->is_Gen(gen_separator) ||
        node->is_Gen(gen_spacer) || node->is_Gen(gen_submenu))
    {
        return false;
    }
    return true;
}

// Walks the form's node tree and collects the `use` modules, the local declarations and the scratch
// locals the emitted body needs. Modules come from the class each node constructs (wxButton ->
// wx_button) plus the classes that own the generic operations the body calls.
static void CollectFortranTree(Node* node, LanguageStrategy* strategy,
                               std::set<std::string>& modules, std::set<std::string>& declarations,
                               bool& needs_menu_append_result, bool& needs_ignored_logical)
{
    if (node == nullptr)
    {
        return;
    }

    const std::string class_name(node->get_DeclName());
    modules.insert(MakeIdentifier(GetFfiClassName(class_name), GenLang::fortran));

    if (NeedsFortranLocal(node))
    {
        declarations.insert("type(" + strategy->ClassTypeName(class_name) +
                            ") :: " + std::string(node->get_NodeName(GenLang::fortran)));
    }

    if (node->get_Parent() && node->get_Parent()->is_Gen(gen_wxMenuBar))
    {
        needs_menu_append_result = true;
    }
    if (node->as_bool(prop_disabled) || node->as_bool(prop_hidden) ||
        (node->is_Gen(gen_wxRichTextCtrl) && node->HasValue(prop_hint)))
    {
        needs_ignored_logical = true;
    }

    for (const auto& child: node->get_ChildNodePtrs())
    {
        CollectFortranTree(child.get(), strategy, modules, declarations, needs_menu_append_result,
                           needs_ignored_logical);
    }
}

// The scratch writer replays the constructed body after the declarations, because Fortran requires
// every local to be declared before the first executable statement.
class FortranScratchWriter : public WriteCode
{
public:
    void Clear() override { m_text.clear(); }
    [[nodiscard]] const std::string& GetText() const { return m_text; }

protected:
    void doWrite(std::string_view text) override { m_text.append(text); }

private:
    std::string m_text;
};

FortranCodeGenerator::FortranCodeGenerator(Node* form_node) :
    BaseCodeGenerator(GenLang::fortran, form_node)
{
}

void FortranCodeGenerator::GenerateClass(GenLang language, PANEL_PAGE panel_type,
                                         wxProgressDialog* /* progress */)
{
    m_language = language;
    m_panel_type = panel_type;
    ASSERT(m_language == GenLang::fortran);
    m_embedded_images.clear();
    SetImagesForm();
    std::set<std::string> img_include_set;
    CollectImageHeaders(m_form_node, img_include_set);
    ParseImageProperties(m_form_node);

    if (m_header)
    {
        m_header->Clear();
    }
    m_source->Clear();
    SetLanguageIndent(m_source, m_language);
    m_source->SetLastLineBlank();

    // File header comment
    m_source->writeLine(txt_FortranCmtBlock);

    if (m_form_node->is_Gen(gen_Images))
    {
        return;
    }

    const FfiFormInfo info = GetFfiFormInfo(m_form_node, m_language);
    const std::string subroutine = "create_" + info.snake;
    const std::string module = info.basename + "_mod";

    // Fortran requires every local declared before the first executable statement, so the tree is
    // walked once to collect the module import list and every local the body will assign to. The
    // construction body itself is then generated into a scratch writer and replayed after the
    // declarations.
    std::set<std::string> modules { "kwx_types", "kwxffi" };
    // The generic operations the body emits are receiver-first, so the module that declares them is
    // the receiver's class, not the node's: wxWindow (wx_window.f90) and wxTopLevelWindow
    // (wx_top_level_window.f90).
    modules.insert("wx_window");
    modules.insert("wx_top_level_window");
    // Every sizer item is appended through a wxSizer member; the role table names that owner.
    if (const std::string_view sizer_owner = GetFfiRoleOwner("add_window"); !sizer_owner.empty())
    {
        modules.insert(MakeIdentifier(sizer_owner, GenLang::fortran));
    }
    std::set<std::string> declarations;
    bool needs_menu_append_result = false;
    bool needs_ignored_logical = false;
    CollectFortranTree(m_form_node, get_strategy(), modules, declarations, needs_menu_append_result,
                       needs_ignored_logical);

    FortranScratchWriter scratch;
    scratch.SetTabToSpaces(GetLanguageIndentSize(m_language),
                           GetLanguageIndentWithTabs(m_language));

    WriteCode* const saved_source = m_source;
    m_source = &scratch;
    GenConstruction(m_form_node);
    m_source = saved_source;

    m_source->writeLine("module " + module);
    m_source->Indent();
    // The intrinsic module comes first (gfortran requires it before any other `use`), then the
    // wrapper modules in sorted order so the file is stable across runs.
    m_source->writeLine("use, intrinsic :: iso_c_binding");
    for (const std::string& used_module: modules)
    {
        m_source->writeLine("use " + used_module);
    }
    m_source->writeLine("implicit none");
    m_source->Unindent();
    m_source->writeLine("contains");
    m_source->writeLine();
    m_source->Indent();
    m_source->writeLine("subroutine " + subroutine + "(parent, form)");
    m_source->Indent();
    m_source->writeLine("type(c_ptr), intent(in) :: parent");
    m_source->writeLine("type(c_ptr), intent(out) :: form");

    // C3 fixes the entry's signature to two c_ptr arguments, but every kwxFortran wrapper takes
    // and returns derived-type handles. Bridge the two shapes with one local of each kind: the
    // body constructs `form_window` from `parent_window`, and `form` receives form_window%ptr.
    const std::string form_class(m_form_node->get_DeclName());
    m_source->writeLine("type(wxwindow_t) :: parent_window");
    m_source->writeLine("type(" + get_strategy()->ClassTypeName(form_class) + ") :: form_window");
    for (const std::string& declaration: declarations)
    {
        m_source->writeLine(declaration);
    }
    if (needs_menu_append_result)
    {
        // wx_menu_bar_append() is a function; Fortran cannot discard its integer result.
        m_source->writeLine("integer(c_int) :: menu_index");
    }
    if (needs_ignored_logical)
    {
        // wx_window_enable()/wx_window_hide() return a logical; Fortran cannot discard it.
        m_source->writeLine("logical :: ignored_result");
    }

    if (!m_embedded_images.empty())
    {
        Code scratch_code(m_form_node, m_language);
        WriteImageConstruction(scratch_code);
    }
    m_source->writeLine();
    m_source->writeLine("parent_window%ptr = parent");

    const std::string body_text = scratch.GetText();
    size_t body_start = 0;
    while (body_start <= body_text.size())
    {
        const size_t body_end = body_text.find('\n', body_start);
        const std::string line = body_text.substr(
            body_start, body_end == std::string::npos ? std::string::npos : body_end - body_start);
        if (!line.empty())
        {
            m_source->writeLine(line);
        }
        if (body_end == std::string::npos)
        {
            break;
        }
        body_start = body_end + 1;
    }

    m_source->writeLine("form = form_window%ptr");

    m_source->Unindent();
    m_source->writeLine("end subroutine " + subroutine);
    m_source->Unindent();

    m_source->ResetIndent();
    m_source->writeLine();
    m_source->writeLine("end module " + module);
}
