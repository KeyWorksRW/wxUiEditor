/////////////////////////////////////////////////////////////////////////////
// Purpose:   Top level Object construction code
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-30-2026]

#include "code.h"                // Code -- Helper class for generating code
#include "ffi_names.h"           // GetLuaJITFormVar
#include "gen_base.h"            // BaseCodeGenerator -- Generate Src and Hdr files for Base Class
#include "gen_common.h"          // Common component functions
#include "gen_ribbon_gallery.h"  // RibbonGalleryGenerator
#include "kwx_evidence.h"        // ReportKwxEvidenceDiagnostic
#include "language_traits.h"     // LanguageTraits, LanguageStrategy
#include "mainapp.h"             // App -- get_CmdLineLog()
#include "node.h"                // Node class
#include "node_decl.h"           // NodeDeclaration class
#include "project_handler.h"     // ProjectHandler class
#include "utils.h"               // Miscellaneous utilities
#include "write_code.h"          // Write code to Scintilla or file

#include "wxue_namespace/wxue_string.h"  // wxue::string

// clang-format off

// These are the types that need to have generator->AdditionalCode() called after the type is constructed
GenType aftercode_types[] = {
    type_menubar,
    type_menu,
    type_submenu,
    type_tool,
    type_listbook,
    type_simplebook,
    type_notebook,
    type_auinotebook,
    type_treelistctrl,
    type_treepage,
    gen_type_unknown
};
// clang-format on

void BaseCodeGenerator::GenConstruction(Node* node)
{
    if (auto& disable_langs = node->as_string(prop_disable_language); !disable_langs.empty())
    {
        if (m_language == GenLang::cplusplus && disable_langs.contains("C++"))
        {
            return;
        }

        if (m_language == GenLang::python && disable_langs.contains("wxPython"))
        {
            return;
        }
        if (m_language == GenLang::ruby && disable_langs.contains("wxRuby"))
        {
            return;
        }
    }

    const GenType type = node->get_GenType();
    const NodeDeclaration* declaration = node->get_NodeDeclaration();
    BaseGenerator* generator = declaration->get_Generator();
    if (!generator)
    {
        return;
    }

    if (auto warning_msg = generator->GetWarning(node, m_language); warning_msg)
    {
        m_warnings.emplace(warning_msg.value());
    }

    if (auto [is_supported, support_msg] = generator->isLanguageVersionSupported(m_language);
        !is_supported)
    {
        Code gen_code(node, m_language);
        gen_code.AddComment(support_msg, true);
        m_source->writeLine(gen_code);
        return;
    }

    bool need_closing_brace = false;
    Code gen_code(node, m_language);

    bool has_platform_limit =
        node->HasValue(prop_platforms) && node->as_string(prop_platforms) != "Windows|Unix|Mac";
    bool has_conditional =
        node->HasValue(prop_conditional) && !node->as_string(prop_conditional).empty();

    if (has_platform_limit || has_conditional)
    {
        BeginPlatformCode(gen_code, node->as_string(prop_platforms),
                          node->as_string(prop_conditional));
        if (m_language != GenLang::python)
        {
            gen_code.Eol();
        }
        m_source->writeLine(gen_code);
        gen_code.clear();
        if (m_language == GenLang::python || m_language == GenLang::ruby)
        {
            m_source->Indent();
            m_source->SetLastLineBlank();
        }
    }

    if (generator->ConstructionCode(gen_code))
    {
        // Don't add blank lines when adding tools to a toolbar, or creating menu items
        if (!gen_code.empty() && gen_code[0] != '{' && type != type_aui_tool && type != type_tool &&
            type != type_menuitem)
        {
            m_source->writeLine();
        }

        m_source->writeLine(gen_code);

        if (gen_code.starts_with("{") && !gen_code.ends_with("}\n"))
        {
            need_closing_brace = true;
        }
    }

    GenSettings(node, need_closing_brace);

    if (type == type_ribbontoolbar || type == type_ribbonbuttonbar)
    {
        BeginBrace();
        // A wxRibbonToolBar can only have abstract children that consist of the tools.
        for (const auto& child: node->get_ChildNodePtrs())
        {
            Code child_code(child.get(), m_language);
            if (child->get_Generator()->ConstructionCode(child_code))
            {
                m_source->writeLine(child_code);
            }
        }
        EndBrace();
        gen_code.clear();
        gen_code.NodeName().Function("Realize(").EndFunction();
        m_source->writeLine(gen_code);
        return;
    }

    if (type == type_ribbongallery)
    {
        RibbonGalleryGenerator::GenerateGalleryItems(node, m_source, m_language);
        gen_code.clear();
        gen_code.NodeName().Function("Realize(").EndFunction();
        m_source->writeLine(gen_code);
        return;
    }

    if (type == type_tool_dropdown)
    {
        return;
    }

    const Node* parent = node->get_Parent();

    if (GenAfterChildren(node, need_closing_brace))
    {
        return;
    }

    if (parent->is_Sizer())
    {
        if (node->is_Gen(gen_wxFileCtrl) && m_language == GenLang::ruby &&
            Project.get_ProjectNode()->as_string(prop_wxRuby_version) == "0.9.0")
        {
        }
        else
        {
            GenParentSizer(node, need_closing_brace);
        }
    }
    else if (parent->is_ToolBar() && !node->is_Type(type_tool) && !node->is_Type(type_aui_tool) &&
             !node->is_Type(type_tool_separator) && !node->is_Type(type_tool_dropdown))
    {
        gen_code.clear();
        if (parent->is_Type(type_toolbar_form) || parent->is_Type(type_aui_toolbar_form))
        {
            gen_code.Str("AddControl(").as_string(prop_var_name).EndFunction();
        }
        else
        {
            gen_code.ParentName().Function("AddControl(").NodeName().EndFunction();
        }
        m_source->writeLine(gen_code);
    }
    else if (node->get_GenType() == type_widget && parent->is_Gen(gen_wxChoicebook))
    {
        gen_code.clear();
        if (gen_code.is_python())
        {
            gen_code << "# wxPython 4.2.0 does not support wx.Choicebook.GetControlSizer()";
            gen_code.Eol().Str("# so ").NodeName().Str(" cannot be added to the Choicebook.");
        }
        else
        {
            gen_code.ParentName()
                .Function("GetControlSizer")
                .AddIfCpp("()")
                .Function("Add(")
                .NodeName()
                .Comma();
            gen_code.CheckLineLength(sizeof("wxSizerFlags().Expand().Border(wxALL));"))
                .Add("wxSizerFlags");
            if (gen_code.is_ruby())
            {
                gen_code.Str(".new.expand.border(Wx::ALL)");
            }
            else if (gen_code.is_cpp())
            {
                gen_code.Str("().Expand().Border(").Add("wxALL)");
            }
            else
                FAIL_MSG("Unknown language!");
            gen_code.EndFunction();
        }
        m_source->writeLine(gen_code);
    }

    if (node->is_Gen(gen_PageCtrl) && node->get_ChildCount())
    {
        // type_page will have already constructed the code for the child. However, we still need to
        // generate settings and process any grandchildren.

        Node* page_child = node->get_Child(0);
        if (page_child)
        {
            GenSettings(page_child);

            for (const auto& child: page_child->get_ChildNodePtrs())
            {
                GenConstruction(child.get());
            }
        }
    }
    else
    {
        for (const auto& child: node->get_ChildNodePtrs())
        {
            GenConstruction(child.get());
        }
    }

    if (node->is_Sizer())
    {
        if (!parent->is_Sizer() && !parent->is_Gen(gen_wxDialog) &&
            !parent->is_Gen(gen_PanelForm) && !parent->is_Gen(gen_wxPopupTransientWindow))
        {
            // The parent node is not a sizer -- which is expected if this is the parent sizer
            // underneath a form or wxPanel.

            gen_code.clear();

            if (m_language == GenLang::luajit)
            {
                // kwxLuaJIT attaches a form's sizer with Window:SetSizer(sizer, deleteOld) or
                // Window:SetSizerAndFit(sizer, deleteOld) (wxwindow_gen.lua:1207/1211). The frame
                // is the generated local, not a receiver-less call.
                gen_code.Str(GetLuaJITFormVar(node->get_Form()));
                if (parent->is_Type(type_frame_form) && parent->HasProp(prop_set_sizer_and_fit) &&
                    !parent->as_bool(prop_set_sizer_and_fit))
                {
                    gen_code.Function("SetSizer(");
                }
                else
                {
                    gen_code.Function("SetSizerAndFit(");
                }
                gen_code.NodeName().Str(", true").EndFunction();
                m_source->writeLine();
                m_source->writeLine(gen_code.GetCode());
            }
            else if (parent->is_Gen(gen_wxRibbonPanel))
            {
                gen_code.ParentName().Function("SetSizerAndFit(").NodeName().EndFunction();
            }
            else
            {
                if (get_ParentName(node, m_language) != "this")
                {
                    gen_code.ParentName();
                }
                else if (gen_code.is_python())
                {
                    gen_code.Str("self");
                }
                if (parent->is_Type(type_frame_form) && parent->HasProp(prop_set_sizer_and_fit) &&
                    !parent->as_bool(prop_set_sizer_and_fit))
                {
                    gen_code.Function("SetSizer(");
                }
                else
                {
                    gen_code.Function("SetSizerAndFit(");
                }
                gen_code.NodeName().EndFunction();
            }

            m_source->writeLine();
            m_source->writeLine(gen_code.GetCode());
        }
    }
    else if (type == type_splitter)
    {
        gen_code.clear();

        if (node->get_ChildCount() == 1)
        {
            gen_code.NodeName();
            gen_code.Function("Initialize(").NodeName(node->get_Child(0)).EndFunction();
        }
        else if (node->get_ChildCount() > 1)
        {
            gen_code.NodeName();
            if (node->as_string(prop_splitmode) == "wxSPLIT_VERTICAL")
            {
                gen_code.Function("SplitVertically(");
            }
            else
            {
                gen_code.Function("SplitHorizontally(");
            }

            gen_code.NodeName(node->get_Child(0))
                .Comma()
                .NodeName(node->get_Child(1))
                .EndFunction();

            if (const auto* sash_prop = node->get_PropPtr(prop_sashpos); sash_prop)
            {
                if (auto sash_pos = sash_prop->as_int(); sash_pos != 0 && sash_pos != -1)
                {
                    gen_code.Eol()
                        .NodeName()
                        .Function("SetSashPosition(")
                        .Add(prop_sashpos)
                        .EndFunction();
                }
            }
        }
        m_source->writeLine(gen_code);
    }

    else
    {
        for (size_t idx = 0; aftercode_types[idx] != gen_type_unknown; ++idx)
        {
            if (type == aftercode_types[idx])
            {
                gen_code.clear();
                if (generator->AfterChildrenCode(gen_code))
                {
                    if (!gen_code.empty())
                    {
                        m_source->writeLine(gen_code);
                    }
                }
                m_source->writeLine();
                break;
            }
        }
    }

    if (has_platform_limit || has_conditional)
    {
        EndPlatformCode();
    }
}

void BaseCodeGenerator::BeginPlatformCode(Code& code, const wxue::string& platforms,
                                          std::string_view conditional)
{
    if (m_strategy)
    {
        if (!conditional.empty() && platforms == "Windows|Unix|Mac")
        {
            m_strategy->EmitConditionalOnly(code, conditional);
        }
        else
        {
            m_strategy->EmitPlatformBegin(code, std::string_view(platforms), conditional);
        }
        return;
    }

    FAIL_MSG("No language strategy available for BeginPlatformCode");
}

void BaseCodeGenerator::EndPlatformCode()
{
    if (m_strategy)
    {
        m_strategy->EmitPlatformEnd(m_source);
        return;
    }

    FAIL_MSG("No language strategy available for EndPlatformCode");
}

void BaseCodeGenerator::BeginBrace()
{
    if (m_language == GenLang::cplusplus)
    {
        m_source->writeLine("{");
        m_source->Indent();
    }
}

void BaseCodeGenerator::EndBrace()
{
    if (m_language == GenLang::cplusplus)
    {
        m_source->Unindent();
        m_source->writeLine("}");
    }
}

void BaseCodeGenerator::GenSettings(Node* node, bool within_brace)
{
    BaseGenerator* generator = node->get_Generator();

    Code code(node, m_language);
    if (generator->SettingsCode(code))
    {
        if (!code.empty())
        {
            if ((m_language == GenLang::cplusplus) && within_brace)
            {
                m_source->Indent();
                m_source->writeLine(code);
                m_source->Unindent();
            }
            else
            {
                m_source->writeLine(code);
            }

            code.clear();
        }
    }

    // kwxFFI diagnostics. The per-generator gate (BaseGenerator::isLanguagePropSupported) owns
    // which properties are supported; this loop only surfaces the gate's verdict at the point
    // where the property would have been emitted, so quick.log names every dropped setting with
    // its class, language and property instead of losing it silently.
    if (m_language == GenLang::fortran || m_language == GenLang::go ||
        m_language == GenLang::julia || m_language == GenLang::luajit ||
        m_language == GenLang::rust || m_language == GenLang::typescript)
    {
        ReportUnsupportedFfiProperties(node, generator);
    }

    if (node->get_PropPtr(prop_window_extra_style))
    {
        GenValidatorSettings(code);
        if (!code.empty())
        {
            m_source->writeLine(code);
            code.clear();
        }

        code.GenWindowSettings();
        if (!code.empty())
        {
            m_source->writeLine(code);
        }
    }
}

void BaseCodeGenerator::ReportUnsupportedFfiProperties(Node* node, BaseGenerator* generator)
{
    for (const NodeProperty& prop: node->get_PropsVector())
    {
        if (!prop.HasValue())
        {
            continue;
        }

        const std::optional<wxue::string> message =
            generator->isLanguagePropSupported(node, m_language, prop.get_name());
        if (!message.has_value())
        {
            continue;
        }

        // Write the gate's message as a comment beside the code that was emitted, then count it so
        // the end-of-run summary states how many properties were dropped.
        Code comment(node, m_language);
        comment.AddComment(message.value(), true);
        m_source->writeLine(comment);

        wxue::string full_message;
        full_message << node->get_DeclName() << "." << prop.get_DeclName() << ": "
                     << message.value();

        // Record it in the command-line log as well, so the .log a headless run writes names
        // every dropped property with its class and language.
        if (wxGetApp().is_Generating())
        {
            wxue::string& log_msg = wxGetApp().get_CmdLineLog().emplace_back();
            log_msg << full_message;
        }

        ReportKwxEvidenceDiagnostic(full_message);
    }
}

bool BaseCodeGenerator::GenAfterChildren(Node* node, bool need_closing_brace)
{
    BaseGenerator* generator = node->get_Generator();

    if (auto& disable_langs = node->as_string(prop_disable_language); !disable_langs.empty())
    {
        if (m_language == GenLang::cplusplus && disable_langs.contains("C++"))
        {
            return false;
        }

        if (m_language == GenLang::python && disable_langs.contains("wxPython"))
        {
            return false;
        }
        if (m_language == GenLang::ruby && disable_langs.contains("wxRuby"))
        {
            return false;
        }
    }

    Code gen_code(node, m_language);
    if (generator->AfterChildrenCode(gen_code))
    {
        // If the node needs to write code after all children are constructed, then create the
        // children first, then write the post-child code.

        for (const auto& child: node->get_ChildNodePtrs())
        {
            GenConstruction(child.get());
        }

        m_source->writeLine(gen_code);
        const Node* parent = node->get_Parent();

        // Code for spacer's is handled by the component's GenConstruction() call
        if (parent->is_Sizer() && !node->is_Gen(gen_spacer))
        {
            if (m_language == GenLang::go && !parent->is_Gen(gen_wxGridBagSizer))
            {
                GenGoSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
                return true;
            }

            if (m_language == GenLang::typescript && !parent->is_Gen(gen_wxGridBagSizer) &&
                !node->is_Gen(gen_spacer))
            {
                GenTypeScriptSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
                return true;
            }

            if (m_language == GenLang::rust && !parent->is_Gen(gen_wxGridBagSizer) &&
                !node->is_Gen(gen_spacer))
            {
                GenRustSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
                return true;
            }

            if (m_language == GenLang::julia && !parent->is_Gen(gen_wxGridBagSizer) &&
                !node->is_Gen(gen_spacer))
            {
                GenJuliaSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
                return true;
            }

            if (m_language == GenLang::fortran && !parent->is_Gen(gen_wxGridBagSizer) &&
                !node->is_Gen(gen_spacer))
            {
                GenFortranSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
                return true;
            }

            if (m_language == GenLang::luajit && !parent->is_Gen(gen_wxGridBagSizer) &&
                !node->is_Gen(gen_spacer))
            {
                GenLuaJITSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
                return true;
            }

            gen_code.clear();

            if (need_closing_brace)
            {
                gen_code.Tab();
            }
            gen_code.Tab().ParentName().Function("Add(").NodeName().Comma();

            if (parent->is_Gen(gen_wxGridBagSizer))
            {
                gen_code.Object("wxGBPosition").as_string(prop_row).Comma().as_string(prop_column)
                    << "), ";
                gen_code.Object("wxGBSpan").as_string(prop_rowspan).Comma().as_string(prop_colspan)
                    << "), ";

                if (node->HasValue(prop_borders))
                {
                    gen_code.as_string(prop_borders);
                }
                if (!node->as_string(prop_flags).empty())
                {
                    if (node->HasValue(prop_borders))
                    {
                        gen_code.GetCode() += '|';
                    }
                    gen_code.as_string(prop_flags);
                }

                if (!node->HasValue(prop_borders) && !node->HasValue(prop_flags))
                {
                    gen_code.GetCode() += '0';
                }

                gen_code.Comma().BorderSize().EndFunction();
                gen_code.GetCode().Replace(", 0, 0)", ")");
            }
            else
            {
                gen_code.GenSizerFlags().EndFunction();
            }

            if (need_closing_brace)
            {
                m_source->writeLine(gen_code.GetCode(), indent::auto_keep_whitespace);
                if (m_language == GenLang::cplusplus)
                {
                    m_source->writeLine("}");
                }
            }
            else
            {
                m_source->writeLine(gen_code.GetCode());
            }
        }

        return true;
    }
    return false;
}

void BaseCodeGenerator::GenParentSizer(Node* node, bool need_closing_brace)
{
    const NodeDeclaration* declaration = node->get_NodeDeclaration();
    BaseGenerator* generator = declaration->get_Generator();

    if (m_language == GenLang::go && !node->get_Parent()->is_Gen(gen_wxGridBagSizer))
    {
        if (!node->is_Gen(gen_spacer))
        {
            Code after(node, m_language);
            if (generator->AfterChildrenCode(after))
            {
                m_source->writeLine(after);
            }
            GenGoSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
        }
        return;
    }

    if (m_language == GenLang::typescript && !node->get_Parent()->is_Gen(gen_wxGridBagSizer))
    {
        if (!node->is_Gen(gen_spacer))
        {
            Code after(node, m_language);
            if (generator->AfterChildrenCode(after))
            {
                m_source->writeLine(after);
            }
            GenTypeScriptSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
        }
        return;
    }

    if (m_language == GenLang::rust && !node->get_Parent()->is_Gen(gen_wxGridBagSizer))
    {
        if (!node->is_Gen(gen_spacer))
        {
            Code after(node, m_language);
            if (generator->AfterChildrenCode(after))
            {
                m_source->writeLine(after);
            }
            GenRustSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
        }
        return;
    }

    if (m_language == GenLang::julia && !node->get_Parent()->is_Gen(gen_wxGridBagSizer))
    {
        if (!node->is_Gen(gen_spacer))
        {
            Code after(node, m_language);
            if (generator->AfterChildrenCode(after))
            {
                m_source->writeLine(after);
            }
            GenJuliaSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
        }
        return;
    }

    if (m_language == GenLang::fortran && !node->get_Parent()->is_Gen(gen_wxGridBagSizer))
    {
        if (!node->is_Gen(gen_spacer))
        {
            Code after(node, m_language);
            if (generator->AfterChildrenCode(after))
            {
                m_source->writeLine(after);
            }
            GenFortranSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
        }
        return;
    }

    if (m_language == GenLang::luajit && !node->get_Parent()->is_Gen(gen_wxGridBagSizer))
    {
        if (!node->is_Gen(gen_spacer))
        {
            Code after(node, m_language);
            if (generator->AfterChildrenCode(after))
            {
                m_source->writeLine(after);
            }
            GenLuaJITSizerItem(m_source, node->get_Parent(), node, node->is_Sizer());
        }
        return;
    }

    Code code(node, m_language);
    if (generator->AfterChildrenCode(code))
    {
        m_source->writeLine(code);
    }
    code.clear();

    // Code for spacer's is handled by the component's GenConstruction() call
    if (!node->is_Gen(gen_spacer))
    {
        if (node->is_Gen(gen_wxStdDialogButtonSizer))
        {
            if (node->get_Form()->is_Gen(gen_wxDialog) && node->as_bool(prop_static_line))
            {
                if (code.is_cpp())
                {
                    code.ParentName().Function("Add(CreateSeparatedSizer(").NodeName() << "), ";
                }
                else if (code.is_ruby())
                {
                    code.ParentName()
                            .Function("Add(")
                            .Str(ConvertToSnakeCase("CreateSeparatedSizer("))
                            .NodeName()
                        << "), ";
                }
                else if (code.is_python())
                {
                    code.ParentName().Function("Add(").Str("self.CreateSeparatedSizer(").NodeName()
                        << "), ";
                }

                else
                {
                    code.ParentName().Function("Add(").NodeName() << ", ";
                }
            }
            else
            {
                code.ParentName().Function("Add(").NodeName() << ", ";
            }
        }
        else
        {
            if (need_closing_brace && code.is_cpp())
            {
                code << "\t";
            }
            code.ParentName().Function("Add(").NodeName() << ", ";
        }

        if (node->get_Parent()->is_Gen(gen_wxGridBagSizer))
        {
            code.Object("wxGBPosition").as_string(prop_row).Comma().as_string(prop_column) << "), ";
            code.Object("wxGBSpan").as_string(prop_rowspan).Comma().as_string(prop_colspan)
                << "), ";
            wxue::string flags(node->as_string(prop_borders));
            if (!node->as_string(prop_flags).empty())
            {
                if (!flags.empty())
                {
                    flags << '|';
                }
                flags << node->as_string(prop_flags);
            }

            if (flags.empty())
            {
                flags << '0';
            }

            code.Add(flags).Comma().BorderSize().EndFunction();
            if (code.is_cpp())
            {
                std::ignore = code.Replace(", 0, 0);", ");");
            }
            else
            {
                std::ignore = code.Replace(", 0, 0)", ")");
            }
        }
        else
        {
            code.GenSizerFlags();
            code.EndFunction();
        }
    }

    if (need_closing_brace)
    {
        m_source->writeLine(code.GetCode(), indent::auto_keep_whitespace);
        if (m_language == GenLang::cplusplus)
        {
            m_source->writeLine("}");
        }
    }
    else
    {
        m_source->writeLine(code.GetCode(), indent::auto_keep_whitespace);
    }
}
