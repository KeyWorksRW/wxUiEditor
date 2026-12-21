/////////////////////////////////////////////////////////////////////////////
// Purpose:   Generate Go code via kwxFFI
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "gen_go.h"

#include <string>
#include <string_view>

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/utils.h>  // wxGetEnv

#include "base_generator.h"   // BaseGenerator -- Base widget generator class
#include "code.h"             // Code -- Helper class for generating code
#include "comment_blocks.h"   // Shared generated comment blocks
#include "ffi_names.h"        // GetFfiFormInfo
#include "gen_common.h"       // Common component functions
#include "image_gen.h"        // Functions for generating embedded images
#include "image_handler.h"    // ImageHandler class
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "write_code.h"       // Write code to Scintilla or file

using namespace GenEnum;

namespace gen_go_detail
{
    // Reads the module path out of kwxGO/go.mod so the generated import matches the repository
    // instead of an unrelated hardcoded path. WXUE_KWXGO_DIR overrides the sibling checkout.
    [[nodiscard]] std::string GetWxModulePath()
    {
        wxString kwxgo_dir;
        if (!(wxGetEnv("WXUE_KWXGO_DIR", &kwxgo_dir) && !kwxgo_dir.empty()))
        {
            // The form may live several levels below the wxLanguages root -- the conformance kit
            // sits in quick/tests/conformance -- so the sibling checkout is not always at
            // <project path>/../kwxGO. Search upward instead of probing one fixed relative path,
            // which logged a "can't open file" error for every kit form.
            wxFileName dir;
            dir.AssignDir(wxString(Project.get_ProjectPath()));
            dir.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);

            kwxgo_dir.clear();
            for (int depth = 0; depth < 5 && dir.GetDirCount() > 0; ++depth)
            {
                const wxString candidate = dir.GetPathWithSep() + "kwxGO";
                if (wxFileName::FileExists(candidate + "/go.mod"))
                {
                    kwxgo_dir = candidate;
                    break;
                }
                dir.RemoveLastDir();
            }

            if (kwxgo_dir.empty())
            {
                return "github.com/KeyWorksRW/kwxGO/wx";
            }
        }

        wxFileName go_mod;
        go_mod.AssignDir(kwxgo_dir);
        go_mod.SetFullName("go.mod");

        wxFile file;
        if (file.Open(go_mod.GetFullPath(), wxFile::read))
        {
            wxString content;
            if (file.ReadAll(&content))
            {
                const std::string text = content.utf8_string();
                const size_t module_pos = text.find("module ");
                if (module_pos != std::string::npos)
                {
                    const size_t start = module_pos + 7;
                    size_t end = text.find_first_of("\r\n", start);
                    if (end == std::string::npos)
                    {
                        end = text.size();
                    }
                    std::string module = text.substr(start, end - start);
                    while (!module.empty() && module.back() == ' ')
                    {
                        module.pop_back();
                    }
                    if (!module.empty())
                    {
                        return module + "/wx";
                    }
                }
            }
        }

        return "github.com/KeyWorksRW/kwxGO/wx";
    }
}  // namespace gen_go_detail

using namespace gen_go_detail;

GoCodeGenerator::GoCodeGenerator(Node* form_node) : BaseCodeGenerator(GenLang::go, form_node) {}

void GoCodeGenerator::GenerateClass(GenLang language, PANEL_PAGE panel_type,
                                    wxProgressDialog* /* progress */)
{
    m_language = language;
    m_panel_type = panel_type;
    ASSERT(m_language == GenLang::go);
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
    // Go's canonical layout (gofmt) indents with tabs, not spaces; the project's language
    // indent properties must not override that or the generated file fails `gofmt -l`.
    m_source->SetTabToSpaces(1, true);
    m_source->SetLastLineBlank();

    // File header comment
    m_source->writeLine(txt_SlashPlainCmtBlock);

    if (m_form_node->is_Gen(gen_Images))
    {
        return;
    }

    const FfiFormInfo info = GetFfiFormInfo(m_form_node, m_language);
    const std::string entry_name = "new" + info.pascal_name;
    const std::string state_type = info.camel + "State";
    const bool is_dialog = m_form_node->is_Gen(gen_wxDialog);
    const bool is_panel_form = m_form_node->is_Gen(gen_PanelForm);

    m_source->writeLine("package main");
    m_source->writeLine();

    m_source->writeLine("import (");
    m_source->Indent();
    m_source->writeLine("\"unsafe\"");
    m_source->writeLine();
    m_source->writeLine("\"" + GetWxModulePath() + "\"");
    m_source->Unindent();
    m_source->writeLine(")");
    m_source->writeLine();

    if (is_dialog)
    {
        m_source->writeLine("type " + info.camel + " struct {");
        m_source->Indent();
        m_source->writeLine("dialog *wx.Dialog");
        m_source->Unindent();
        m_source->writeLine("}");
        m_source->writeLine();
        m_source->writeLine("func " + entry_name + "(parent unsafe.Pointer) *" + info.camel + " {");
        m_source->Indent();
        m_source->writeLine("state := &" + info.camel + "{}");
    }
    else if (is_panel_form)
    {
        // A PanelForm's state field and return type are the wx.Panel wrapper
        // (GetGoFormReceiver() returns state.panel for the same reason).
        m_source->writeLine("type " + state_type + " struct {");
        m_source->Indent();
        m_source->writeLine("panel *wx.Panel");
        m_source->Unindent();
        m_source->writeLine("}");
        m_source->writeLine();
        m_source->writeLine("func " + entry_name + "(parent unsafe.Pointer) *wx.Panel {");
        m_source->Indent();
        m_source->writeLine("state := &" + state_type + "{}");
    }
    else
    {
        m_source->writeLine("type " + state_type + " struct {");
        m_source->Indent();
        m_source->writeLine("frame *wx.Frame");
        m_source->Unindent();
        m_source->writeLine("}");
        m_source->writeLine();
        m_source->writeLine("func " + entry_name + "(parent unsafe.Pointer) *wx.Frame {");
        m_source->Indent();
        m_source->writeLine("state := &" + state_type + "{}");
    }

    // Embedded images are referenced by the body, so write their constants first. The image
    // writer starts with its own end-of-line, which supplies the blank line after the state
    // declaration, so no extra blank is written here.
    if (!m_embedded_images.empty())
    {
        WriteImageConstruction(code);
        m_source->writeLine();
    }

    GenConstruction(m_form_node);

    m_source->writeLine();
    if (is_dialog)
    {
        m_source->writeLine("return state");
    }
    else if (is_panel_form)
    {
        m_source->writeLine("return state.panel");
    }
    else
    {
        m_source->writeLine("return state.frame");
    }
    m_source->Unindent();
    m_source->writeLine("}");

    // gofmt requires a blank line between the last statement's closing brace and the
    // end-of-generated-comment block, or the file is reported by `gofmt -l`.
    m_source->writeLine();

    m_source->ResetIndent();
}
