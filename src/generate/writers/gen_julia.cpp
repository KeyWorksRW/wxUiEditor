/////////////////////////////////////////////////////////////////////////////
// Purpose:   Generate Julia code via kwxFFI
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "gen_julia.h"

#include <string>

#include <wx/utils.h>  // wxGetEnv

#include "base_generator.h"   // BaseGenerator -- Base widget generator class
#include "code.h"             // Code -- Helper class for generating code
#include "comment_blocks.h"   // Shared generated comment blocks
#include "ffi_names.h"        // GetFfiFormInfo, GetJuliaFormVar
#include "gen_common.h"       // Common component functions
#include "image_gen.h"        // Functions for generating embedded images
#include "image_handler.h"    // ImageHandler class
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "write_code.h"       // Write code to Scintilla or file

using namespace GenEnum;

JuliaCodeGenerator::JuliaCodeGenerator(Node* form_node) :
    BaseCodeGenerator(GenLang::julia, form_node)
{
}

// True when the form contains a property-grid item/category. Those are the only nodes whose binding
// creator returns an owned wrapper -- `_wx_attach_finalizer(..., true)` in
// wxpropertycategory_gen.jl:13 and wxstringproperty_gen.jl:20 -- while wxPropertyGrid takes
// ownership of the property on append (wxpropertygrid_gen.jl:133). The detach helper is emitted
// only for a form that actually appends one.
static bool FormHasGridProperty(const Node* node)
{
    if (node == nullptr)
    {
        return false;
    }
    if (node->is_Gen(gen_propGridItem) || node->is_Gen(gen_propGridCategory))
    {
        return true;
    }
    for (const auto& child: node->get_ChildNodePtrs())
    {
        if (FormHasGridProperty(child.get()))
        {
            return true;
        }
    }
    return false;
}

void JuliaCodeGenerator::GenerateClass(GenLang language, PANEL_PAGE panel_type,
                                       wxProgressDialog* /* progress */)
{
    m_language = language;
    m_panel_type = panel_type;
    ASSERT(m_language == GenLang::julia);
    Code code(m_form_node, m_language);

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
    m_source->writeLine(txt_JuliaCmtBlock);

    if (m_form_node->is_Gen(gen_Images))
    {
        return;
    }

    const FfiFormInfo info = GetFfiFormInfo(m_form_node, m_language);
    const std::string entry_name = "create_" + info.snake;
    // The Julia idiomatic layer names its types after the wx class (`wxFrame`, `wxDialog`).
    // `Frame`/`Dialog` are not defined by the port, and a return-type annotation is evaluated when
    // the function is defined, so the generated file would not load with those names.
    const bool is_dialog = m_form_node->is_Gen(gen_wxDialog);
    const bool is_panel = m_form_node->is_Gen(gen_PanelForm);
    const std::string form_var = GetJuliaFormVar(m_form_node);
    const std::string return_type = is_panel ? "wxPanel" : (is_dialog ? "wxDialog" : "wxFrame");

    m_source->writeLine("using WxWidgets");
    if (!m_embedded_images.empty())
    {
        // An embedded bitmap is decoded from its base64 constant by BitmapExpr().
        m_source->writeLine("import Base64");
    }
    m_source->writeLine();

    if (FormHasGridProperty(m_form_node))
    {
        // A created property is owned by the grid once appended, but its creator attaches an owned
        // finalizer that would delete a pointer wxWidgets owns -- at the next GC, or at process
        // exit after the grid is destroyed. Clearing `ptr` right after the successful append is the
        // "not owned" signal `_wx_attach_finalizer` checks (types_gen.jl:706), and is what the
        // binding's own propgrid sample does in detach_keep_alive()
        // (kwxJulia samples/propgrid/propgrid.jl:177). The helper keeps the append statement a
        // single assignment to the node's local; a repeated definition across two generated forms
        // is harmless, but the guard mirrors how the binding guards its runtime helpers
        // (types_gen.jl:703).
        m_source->writeLine("if !@isdefined(_kwx_append_property)");
        m_source->Indent();
        m_source->writeLine("function _kwx_append_property(grid, prop)");
        m_source->Indent();
        m_source->writeLine("item = append(grid, prop)");
        m_source->writeLine("setfield!(prop, :ptr, C_NULL)");
        m_source->writeLine("return item");
        m_source->Unindent();
        m_source->writeLine("end");
        m_source->Unindent();
        m_source->writeLine("end");
        m_source->writeLine();
    }

    // Every wrapper constructor takes the parent as `Union{wxWindow, Nothing}` (a raw handle
    // cannot be converted back into a wrapper object), which is the shape the port's samples
    // use: `wxFrame(nothing, ...)` for a top-level form, the parent form for a dialog.
    m_source->writeLine("function " + entry_name +
                        "(parent::Union{wxWindow, Nothing})::" + return_type);
    m_source->Indent();

    if (!m_embedded_images.empty())
    {
        WriteImageConstruction(code);
    }

    GenConstruction(m_form_node);

    m_source->writeLine();
    m_source->writeLine("return " + form_var);
    m_source->Unindent();
    m_source->writeLine("end");

    m_source->ResetIndent();
}
