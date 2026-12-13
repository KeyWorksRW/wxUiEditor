/////////////////////////////////////////////////////////////////////////////
// Purpose:   Generate C++ code header content
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [09-30-2026]

#include <algorithm>

#include "gen_cpp.h"

#include "base_generator.h"  // BaseGenerator -- Base widget generator class
#include "code.h"            // Code -- Helper class for generating code
#include "write_code.h"      // Write code to Scintilla or file

#include "wxue_namespace/wxue_string.h"         // wxue::string
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector
#include "wxue_namespace/wxue_view_vector.h"    // wxue::ViewVector

#include "../customprops/eventhandler_dlg.h"  // EventHandlerDlg static functions

using namespace code;

// REVIEW: [Randalphwa - 11-15-2025] Refactoring this function to reduce complexity broke header
// file generation for headers that don't have a closing brace. Handle refactoring with care...

void CppCodeGenerator::GenerateCppClassHeader(bool class_namespace)
{
    ASSERT(m_language == GenLang::cplusplus);

    if (m_form_node->is_Gen(gen_Images) || m_form_node->is_Gen(gen_Data))
    {
        // There is a header for this, but it's not a class header
        return;
    }

    if (!m_form_node->HasValue(prop_class_name))
    {
        FAIL_MSG(wxue::string("Missing \"name\" property in ") << m_form_node->get_DeclName());
        return;
    }

    BaseGenerator* generator = m_form_node->get_NodeDeclaration()->get_Generator();
    Code code(m_form_node, GenLang::cplusplus);

    // This may result in two blank lines, but without it there may be a case where there is no
    // blank line at all.
    m_header->writeLine();

    if (generator->PreClassHeaderCode(code))
    {
        m_header->writeLine(code);
        code.clear();
    }

    // If the class has a namespace, then this was already written
    if (!class_namespace && !m_embedded_images.empty())
    {
        WriteImagePostHeader();
        m_header->writeLine();
    }

    WriteClassDeclaration(code, generator);
    code.clear();

    m_header->writeLine("{");
    m_header->writeLine("public:");
    m_header->Indent();
    m_header->SetLastLineBlank();

    WritePublicSection(code, generator);

    WriteProtectedAndPrivateSections(code, generator);

    m_header->Unindent();

    if (not m_form_node->as_bool(prop_no_closing_brace))
    {
        m_header->writeLine("};");
    }
}

void CppCodeGenerator::GenHdrEvents()
{
    ASSERT(m_language == GenLang::cplusplus);

    bool wrote_event_handler_header = false;

    if (!m_events.empty() || !m_ctx_menu_events.empty())
    {
        std::set<wxue::string> code_lines;

        for (auto& event: m_events)
        {
            ProcessSingleEvent(event, code_lines);
        }

        // Unlike the above code, there shouldn't be any wxEVT_CONTEXT_MENU events since
        // m_ctx_menu_events should only contain menu items events.

        for (const auto& event: m_ctx_menu_events)
        {
            ProcessSingleEvent(event, code_lines);
        }

        if (!code_lines.empty())
        {
            WriteEventHandlerHeader();
            wrote_event_handler_header = true;
            for (const auto& iter: code_lines)
            {
                m_header->writeLine(iter.subview());
            }
        }
    }

    if (!m_map_conditional_events.empty())
    {
        // Only emit the banner if the first block above didn't already write one. Checking the
        // event vectors is not sufficient: every entry may have been skipped by
        // ShouldSkipEvent(), in which case no banner was written even though they are non-empty.
        if (!wrote_event_handler_header)
        {
            WriteEventHandlerHeader();
        }

        Code code(nullptr, GenLang::cplusplus);
        ProcessConditionalEvents(code);
    }
}

bool CppCodeGenerator::ShouldSkipEvent(const wxue::string& event_code)
{
    // Ignore lambda's and functions in another class
    return event_code.find('[') != std::string::npos || event_code.find("::") != std::string::npos;
}

bool CppCodeGenerator::HasContextMenuHandler(NodeEvent* event)
{
    if (!event->getNode()->is_Form() || event->get_name() != "wxEVT_CONTEXT_MENU")
    {
        return false;
    }

    return std::ranges::any_of(event->getNode()->get_ChildNodePtrs(),
                               [](const auto& child)
                               {
                                   return child->is_Gen(gen_wxContextMenuEvent);
                               });
}

void CppCodeGenerator::ProcessSingleEvent(NodeEvent* event, std::set<wxue::string>& code_lines)
{
    const std::string event_code = EventHandlerDlg::GetCppValue(event->get_value());
    if (ShouldSkipEvent(event_code))
    {
        return;
    }

    wxue::string code;

    // If the form has a wxContextMenuEvent node, then the handler for the form's
    // wxEVT_CONTEXT_MENU is a method of the base class and is not virtual.

    if (HasContextMenuHandler(event))
    {
        code << "void " << event_code << "(" << event->get_EventInfo()->get_event_class()
             << "& event);";
        code_lines.insert(code);
        return;
    }

    BuildEventHandlerDeclaration(code, event_code, event->get_EventInfo()->get_event_class());
    code_lines.insert(code);
}

void CppCodeGenerator::BuildEventHandlerDeclaration(wxue::string& code,
                                                    const wxue::string& event_code,
                                                    const wxue::string& event_class) const
{
    if (m_form_node->as_bool(prop_use_derived_class))
    {
        if (!m_form_node->as_bool(GenEnum::prop_pure_virtual_functions))
        {
            code << "virtual void " << event_code << "(" << event_class
                 << "& event) { event.Skip(); }";
        }
        else
        {
            code << "virtual void " << event_code << "(" << event_class << "& event) = 0;";
        }
    }
    else
    {
        code << "void " << event_code << "(" << event_class << "& event);";
    }
}

void CppCodeGenerator::WriteEventHandlerHeader() const
{
    m_header->writeLine();
    if (m_form_node->as_bool(prop_use_derived_class))
    {
        m_header->writeLine("// Virtual event handlers -- override them in your derived class");
        m_header->writeLine();
    }
    else
    {
        m_header->writeLine("// Event handlers");
        m_header->writeLine();
    }
}

void CppCodeGenerator::ProcessConditionalEvents(Code& code)
{
    auto sort_events_by_handler = [](NodeEvent* event_a, NodeEvent* event_b)
    {
        return (event_a->get_value() < event_b->get_value());
    };

    for (auto& iter: m_map_conditional_events)
    {
        std::vector<NodeEvent*>& events = iter.second;
        std::sort(events.begin(), events.end(), sort_events_by_handler);
        code.clear();
        // BeginPlatformCode() only emits an opening #if when a language strategy is available,
        // so the matching #endif must be conditional too.
        const bool has_platform_block = (m_strategy != nullptr);
        {
            wxue::string cond_platforms;
            wxue::string cond_conditional;
            SplitCondKey(std::string_view(iter.first), cond_platforms, cond_conditional);
            BeginPlatformCode(code, cond_platforms, cond_conditional);
            code.Eol();
        }

        for (auto& event: events)
        {
            const std::string event_code = EventHandlerDlg::GetCppValue(event->get_value());
            if (ShouldSkipEvent(event_code))
            {
                continue;
            }

            wxue::string handler_code;
            BuildEventHandlerDeclaration(handler_code, event_code,
                                         event->get_EventInfo()->get_event_class());
            code << handler_code;
            code.Eol();
        }

        if (has_platform_block)
        {
            code << "#endif  // limited to specific platforms";
            code.Eol();
        }
        m_header->writeLine(code);
    }
}

void CppCodeGenerator::GenHdrNameSpace(wxue::string& namespace_prop, wxue::StringVector& names,
                                       size_t& indent)
{
    // namespace_prop can be a single or multiple namespaces separated by either :: or ;.
    // Replace both separator types with a single ':' character.
    std::ignore = namespace_prop.Replace("::", ":", wxue::REPLACE::all);
    std::ignore = namespace_prop.Replace(";", ":", wxue::REPLACE::all);
    names.SetString(std::string_view(namespace_prop), ':');

    wxue::string using_name;
    m_header->writeLine();  // start with a blank line
    for (auto& iter: names)
    {
        m_header->writeLine(wxue::string() << "namespace " << iter);
        m_header->writeLine("{");
        m_header->Indent();
        // This lets the caller know how much to indent the code inside the namespace
        ++indent;

        if (using_name.empty())
        {
            using_name = "using namespace ";
        }
        else
        {
            using_name += "::";
        }
        using_name += iter;
    }
    m_header->SetLastLineBlank();

    if (!using_name.empty())
    {
        using_name << ';';
        m_source->writeLine(using_name);
    }
}

void CppCodeGenerator::GenInitHeaderFile(std::set<std::string>& hdr_includes)
{
    std::vector<std::string> ordered_includes;
    ProcessOrderDependentHeaderIncludes(hdr_includes, ordered_includes);

    if (!ordered_includes.empty())
    {
        for (auto& iter: ordered_includes)
        {
            m_header->writeLine(iter);
        }
        m_header->writeLine();
    }

    // Namespace declarations are not #include lines, so they must be removed before the
    // remaining entries are classified into include groups.
    const std::vector<std::string> namespaces = ExtractNamespaces(hdr_includes);

    std::set<std::string> all_includes = hdr_includes;
    if (m_form_node->HasValue(prop_system_hdr_includes))
    {
        wxue::ViewVector list;
        list.SetString(m_form_node->as_view(prop_system_hdr_includes), ';', wxue::TRIM::both);
        for (const auto& iter: list)
        {
            if (iter.empty())
            {
                continue;
            }
            wxue::string include_line("#include <");
            include_line << iter << '>';
            all_includes.insert(include_line);
        }
    }

    const bool has_std_lib =
        std::ranges::any_of(all_includes,
                            [](const std::string& include)
                            {
                                return GetIncludeGroup(include) == IncludeGroup::std_lib;
                            });
    const bool has_other_system =
        std::ranges::any_of(all_includes,
                            [](const std::string& include)
                            {
                                return GetIncludeGroup(include) == IncludeGroup::other_system;
                            });

    WriteIncludeGroup(m_header, all_includes, IncludeGroup::wx);
    m_header->writeLine();

    WriteIncludeGroup(m_header, all_includes, IncludeGroup::std_lib);
    if (has_std_lib)
    {
        m_header->writeLine();
    }

    WriteIncludeGroup(m_header, all_includes, IncludeGroup::other_system);
    if (has_other_system)
    {
        m_header->writeLine();
    }

    WriteIncludeGroup(m_header, all_includes, IncludeGroup::local);
    m_header->writeLine();

    WritePreambleAndCustomIncludes();
    WriteNamespaceDeclarations(namespaces);
}

void CppCodeGenerator::ProcessOrderDependentHeaderIncludes(
    std::set<std::string>& hdr_includes, std::vector<std::string>& ordered_includes)
{
    if (auto pos = hdr_includes.find("#include <wx/generic/stattextg.h>");
        pos != hdr_includes.end())
    {
        hdr_includes.erase(pos);
        if (pos = hdr_includes.find("#include <wx/stattext.h>"); pos != hdr_includes.end())
        {
            hdr_includes.erase(pos);
        }

        if (ordered_includes.empty())
        {
            ordered_includes.emplace_back("// Order dependent includes");
        }

        ordered_includes.emplace_back("#include <wx/stattext.h>");
        ordered_includes.emplace_back("#include <wx/generic/stattextg.h>");
    }

    if (auto pos = hdr_includes.find("#include <wx/generic/treectlg.h>"); pos != hdr_includes.end())
    {
        hdr_includes.erase(pos);
        if (pos = hdr_includes.find("#include <wx/treectrl.h>"); pos != hdr_includes.end())
        {
            hdr_includes.erase(pos);
        }

        if (ordered_includes.empty())
        {
            ordered_includes.emplace_back("// Order dependent includes");
        }

        ordered_includes.emplace_back("#include <wx/treectrl.h>");
        ordered_includes.emplace_back("#include <wx/generic/treectlg.h>");
    }
}

std::vector<std::string> CppCodeGenerator::ExtractNamespaces(std::set<std::string>& hdr_includes)
{
    std::vector<std::string> namespaces;
    for (std::set<std::string>::iterator iter = hdr_includes.begin(); iter != hdr_includes.end();)
    {
        if (iter->starts_with("namespace "))
        {
            namespaces.emplace_back(*iter);
            iter = hdr_includes.erase(iter);
        }
        else
        {
            ++iter;
        }
    }
    return namespaces;
}

void CppCodeGenerator::WritePreambleAndCustomIncludes()
{
    if (m_form_node->HasValue(prop_header_preamble))
    {
        WritePropHdrCode(m_form_node, prop_header_preamble);
    }

    if (m_form_node->HasValue(prop_local_hdr_includes))
    {
        m_header->writeLine();
        wxue::ViewVector list;
        // The include dialog stores this list with ';' separators. A newline is also accepted so
        // that project files written when a newline was used still generate one #include per
        // entry instead of a single unterminated one.
        list.SetString(m_form_node->as_view(prop_local_hdr_includes),
                       std::vector<std::string_view> { ";", "\n" }, wxue::TRIM::both);
        for (auto& iter: list)
        {
            m_header->writeLine(wxue::string("#include \"") << iter << '"');
        }
    }
}

void CppCodeGenerator::WriteNamespaceDeclarations(const std::vector<std::string>& namespaces)
{
    if (!namespaces.empty())
    {
        m_header->writeLine();
        for (const auto& iter: namespaces)
        {
            wxue::ViewVector list(iter, '\n');

            // See gen_custom_ctrl.cpp -- GetIncludes(). Format is namespace name\n{\nclass
            // name;\n}
            //
            // ExtractNamespaces() accepts any entry beginning with "namespace ", not only that
            // 3-line form, so a single-line entry such as "namespace foo;" would make list[1]
            // an out-of-bounds read.
            if (list.size() < 2)
            {
                m_header->writeLine(wxue::string_view(iter));
                continue;
            }
            m_header->writeLine(list[0]);
            m_header->writeLine(list[1]);
            m_header->Indent();

            for (size_t idx = 2; idx < list.size(); ++idx)
            {
                if (list[idx].starts_with("}"))
                {
                    m_header->Unindent();
                    m_header->writeLine(list[idx]);
                    break;
                }
                m_header->writeLine(list[idx]);
            }
        }
    }
}

void CppCodeGenerator::WritePropHdrCode(Node* node, GenEnum::PropName prop)
{
    wxue::string convert(node->as_view(prop));
    std::ignore = convert.Replace("@@", "\n", wxue::REPLACE::all);
    wxue::StringVector lines(convert, '\n', wxue::TRIM::right);
    bool initial_bracket = false;

    for (auto& code: lines)
    {
        // Handle unindentation before writing the line
        if (code.contains("}") && !code.contains("{"))
        {
            m_header->Unindent();
        }
        else if (!initial_bracket && code.contains("["))
        {
            initial_bracket = true;
            m_header->Indent();
        }

        // Write the line with appropriate indentation handling
        if (IsAccessSpecifier(code))
        {
            m_header->Unindent();
            m_header->writeLine(code, indent::auto_no_whitespace);
            m_header->Indent();
        }
        else
        {
            m_header->writeLine(code, indent::auto_no_whitespace);
        }

        // Handle indentation after writing the line
        if (ShouldIndentAfter(code))
        {
            m_header->Indent();
        }
    }
    m_header->writeLine();
}

void CppCodeGenerator::WriteClassDeclaration(Code& code, BaseGenerator* generator)
{
    code.Str("class ");
    if (m_form_node->HasValue(prop_class_decoration))
    {
        code.as_string(prop_class_decoration) += " ";
    }
    code.as_string(prop_class_name) += " : public ";
    if (generator->BaseClassNameCode(code))
    {
        if (m_form_node->HasValue(prop_additional_inheritance))
        {
            const wxue::StringVector class_list(m_form_node->as_view(prop_additional_inheritance),
                                                '"', wxue::TRIM::both);
            for (auto& iter: class_list)
            {
                code.Str(", public ").Str(iter);
            }
        }
        m_header->writeLine(code);
    }
    else
    {
        if (!m_form_node->is_Type(type_DocViewApp) && !m_form_node->is_Type(type_wx_document))
        {
            FAIL_MSG("All form generators need to support BaseClassNameCode() to provide the class "
                     "name to derive from.");

            // FAIL_MSG is diagnostic only -- it does not abort, and the caller unconditionally
            // emits the class body. Write a fallback declaration so the generated header does not
            // end up with a body and no declaration line.
            m_header->writeLine(wxue::string()
                                << "class " << m_form_node->as_view(prop_class_name));
        }
        else
        {
            // The only way this would be valid is if the base class didn't derive from anything.
            m_header->writeLine(wxue::string()
                                << "class " << m_form_node->as_view(prop_class_name));
        }
    }
}

void CppCodeGenerator::WritePublicSection(Code& code, BaseGenerator* generator)
{
    WritePublicMemberVariables(code);
    GenCppEnumIds(m_form_node);
    WriteConstValues(code);
    WriteGeneratorHeaderCode(code, generator);
    GenCppValidatorFunctions(m_form_node);
    m_header->writeLine();

    if (m_form_node->HasValue(prop_inserted_hdr_code))
    {
        WritePropHdrCode(m_form_node, prop_inserted_hdr_code);
    }

    WritePublicClassMethods();
}

void CppCodeGenerator::WriteProtectedAndPrivateSections(Code& code, BaseGenerator* generator)
{
    // TODO: There are a lot of function calls and section below that expect a protected
    // section.

    m_header->Unindent();
    m_header->writeLine("protected:");
    m_header->Indent();

    GenHdrEvents();

    // The set is used to prevent duplicates and to write the lines sorted. Call WriteSetLines()
    // to write the lines and clear the set.
    std::set<std::string> code_lines;

    WriteProtectedClassMethods();

    if (!m_form_node->as_bool(prop_use_derived_class) && m_form_node->as_bool(prop_private_members))
    {
        m_header->Unindent();
        m_header->writeLine();
        m_header->writeLine("private:");
        m_header->Indent();
    }

    WriteValidatorVariables(code, code_lines);
    WriteProtectedMemberVariables(code, generator, code_lines);

    if (m_form_node->HasValue(prop_class_members))
    {
        wxue::StringVector class_list(m_form_node->as_view(prop_class_members), '"',
                                      wxue::TRIM::both);
        m_header->writeLine();
        for (auto& iter: class_list)
        {
            m_header->writeLine(iter);
        }
    }
}

void CppCodeGenerator::WritePublicMemberVariables(Code& code)
{
    // The set is used to prevent duplicates and to write the lines sorted. Call WriteSetLines()
    // to write the lines and clear the set.
    std::set<std::string> code_lines;
    CollectMemberVariables(m_form_node, Permission::Public, code_lines);
    if (!code_lines.empty())
    {
        WriteSetLines(m_header, code_lines);
        m_header->writeLine();
    }

    for (auto& member: m_map_public_members)
    {
        code.clear();
        // BeginPlatformCode() only emits an opening #if when a language strategy is available,
        // so the matching #endif must be conditional too.
        const bool has_platform_block = (m_strategy != nullptr);
        {
            wxue::string cond_platforms;
            wxue::string cond_conditional;
            SplitCondKey(std::string_view(member.first), cond_platforms, cond_conditional);
            BeginPlatformCode(code, cond_platforms, cond_conditional);
        }
        m_header->writeLine(code);
        for (const auto& member_code: member.second)
        {
            m_header->writeLine(member_code);
        }
        if (has_platform_block)
        {
            m_header->writeLine("#endif  // limited to specific platforms");
        }
    }

    // Correctness currently relies on a fresh generator per form; clear the map so reusing this
    // instance cannot emit stale platform-specific members a second time.
    m_map_public_members.clear();
}

void CppCodeGenerator::WriteConstValues(Code& code)
{
    if (!m_form_node->as_bool(prop_const_values))
    {
        return;
    }

    code.clear();
    WriteFormIdConst(code, m_form_node);
    WriteFormStyleConst(code, m_form_node);
    WriteFormPosConst(code, m_form_node);
    WriteFormSizeConst(code, m_form_node);
    WriteFormTitleConst(code, m_form_node);

    if (!code.empty())
    {
        m_header->writeLine(code);
        m_header->writeLine();
        m_header->writeLine();
    }
}

void CppCodeGenerator::WriteGeneratorHeaderCode(Code& code, BaseGenerator* generator)
{
    code.clear();
    if (generator->HeaderCode(code))
    {
        // MDI View classes need to have most of the code start with 4 spaces so that they can add a
        // non-indented "private:" section followed by wxDECLARE_DYNAMIC_CLASS().
        if (m_form_node->is_Type(type_wx_view))
        {
            if (auto save_indentation = m_header->get_Indentation(); save_indentation > 0)
            {
                m_header->Unindent();
                m_header->writeLine(code);
                m_header->Indent();
            }
            else
            {
                // Nothing has been written yet, so the pending header code still needs to be
                // emitted -- otherwise the MDI view code would be silently dropped. Write it at
                // the current indentation, then indent so the following members line up with the
                // branch above.
                m_header->writeLine(code);
                m_header->Indent();
            }
        }
        else
        {
            m_header->writeLine(code);
        }
    }
    else
    {
        m_header->SetLastLineBlank();
    }
}

void CppCodeGenerator::WritePublicClassMethods()
{
    if (m_form_node->HasValue(prop_class_methods))
    {
        wxue::StringVector class_list(m_form_node->as_view(prop_class_methods), '"',
                                      wxue::TRIM::both);
        if (!class_list.empty())
        {
            m_header->writeLine();
            for (auto& iter: class_list)
            {
                m_header->writeLine(iter);
            }
            m_header->writeLine();
        }
    }
}

void CppCodeGenerator::WriteProtectedClassMethods()
{
    if (m_form_node->HasValue(prop_protected_class_methods))
    {
        wxue::StringVector class_list(m_form_node->as_view(prop_protected_class_methods), '"',
                                      wxue::TRIM::both);
        if (!class_list.empty())
        {
            m_header->writeLine();
            for (auto& iter: class_list)
            {
                m_header->writeLine(iter);
            }
            m_header->writeLine();
        }
    }
}

void CppCodeGenerator::WriteValidatorVariables(Code& code, std::set<std::string>& code_lines)
{
    CollectValidatorVariables(m_form_node, code_lines);
    if (!code_lines.empty() || !m_map_protected.empty())
    {
        m_header->writeLine();
        m_header->writeLine("// Validator variables");
        if (!code_lines.empty())
        {
            m_header->writeLine();
            WriteSetLines(m_header, code_lines);
        }
    }

    if (!m_map_protected.empty())
    {
        for (auto& member: m_map_protected)
        {
            code.clear();
            // BeginPlatformCode() only emits an opening #if when a language strategy is
            // available, so the matching #endif must be conditional too.
            const bool has_platform_block = (m_strategy != nullptr);
            {
                wxue::string cond_platforms;
                wxue::string cond_conditional;
                SplitCondKey(std::string_view(member.first), cond_platforms, cond_conditional);
                BeginPlatformCode(code, cond_platforms, cond_conditional);
            }
            m_header->writeLine(code);
            for (const auto& code_line: member.second)
            {
                m_header->writeLine(code_line);
            }
            if (has_platform_block)
            {
                m_header->writeLine("#endif  // limited to specific platforms");
            }
        }
        m_map_protected.clear();
    }
}

void CppCodeGenerator::WriteProtectedMemberVariables(Code& code, BaseGenerator* generator,
                                                     std::set<std::string>& code_lines)
{
    CollectMemberVariables(m_form_node, Permission::Protected, code_lines);
    generator->AddProtectedHdrMembers(code_lines);

    if (!code_lines.empty() || !m_map_protected.empty())
    {
        m_header->writeLine();
        m_header->writeLine("// Class member variables");
        if (!code_lines.empty())
        {
            m_header->writeLine();
            WriteSetLines(m_header, code_lines);
        }
    }

    for (auto& member: m_map_protected)
    {
        code.clear();
        // BeginPlatformCode() only emits an opening #if when a language strategy is available,
        // so the matching #endif must be conditional too.
        const bool has_platform_block = (m_strategy != nullptr);
        {
            wxue::string cond_platforms;
            wxue::string cond_conditional;
            SplitCondKey(std::string_view(member.first), cond_platforms, cond_conditional);
            BeginPlatformCode(code, cond_platforms, cond_conditional);
        }
        m_header->writeLine(code);
        for (const auto& code_line: member.second)
        {
            m_header->writeLine(code_line);
        }
        if (has_platform_block)
        {
            m_header->writeLine("#endif  // limited to specific platforms");
        }
    }

    // Correctness currently relies on a fresh generator per form; clear the map so reusing this
    // instance cannot emit stale platform-specific members a second time.
    m_map_protected.clear();
}

void CppCodeGenerator::WriteFormIdConst(Code& code, Node* node)
{
    if (node->HasProp(prop_id))
    {
        code.Eol(eol_if_needed).Str("static const int form_id = ");
        if (!node->as_view(prop_id).empty())
        {
            code.as_string(prop_id) += ";";
        }
        else
        {
            code.Str("wxID_ANY;");
        }
    }
}

void CppCodeGenerator::WriteFormStyleConst(Code& code, Node* node)
{
    if (node->HasProp(prop_style))
    {
        code.Eol(eol_if_needed).Str("static const int form_style = ");
        if (!node->as_view(prop_style).empty())
        {
            code.as_string(prop_style) += ";";
        }
        else
        {
            code.Str("0;");
        }
    }
    else if (node->HasProp(prop_window_style))
    {
        code.Eol(eol_if_needed).Str("static const int form_style = ");
        if (!node->as_view(prop_window_style).empty())
        {
            code.as_string(prop_window_style) += ";";
        }
        else
        {
            code.Str("0;");
        }
    }
}

void CppCodeGenerator::WriteFormPosConst(Code& code, Node* node)
{
    if (node->HasProp(prop_pos))
    {
        code.Eol(eol_if_needed)
            .Str("static const wxPoint form_pos() { return ")
            .Pos(prop_pos, no_dpi_scaling) += "; }";
    }
}

void CppCodeGenerator::WriteFormSizeConst(Code& code, Node* node)
{
    if (node->HasProp(prop_size))
    {
        code.Eol(eol_if_needed)
            .Str("static const wxSize form_size() { return ")
            .WxSize(prop_size, no_dpi_scaling) += "; }";
    }
}

void CppCodeGenerator::WriteFormTitleConst(Code& code, Node* node)
{
    if (node->HasProp(prop_title))
    {
        code.Eol(eol_if_needed).Str("static const wxString form_title() { return ");
        if (node->HasValue(prop_title))
        {
            // Emit the title through the quoting helper so that ", \ and control characters are
            // escaped instead of producing an invalid string literal. The helper already wraps the
            // result in wxString::FromUTF8() (and a translation call) when needed, so it must not
            // be wrapped again here -- a second wxString::FromUTF8() would round-trip the string
            // through the locale charset, mangling any non-ASCII characters.
            code.Str(GenerateQuotedString(
                         ApplyDebugTitlePrefix(GenLang::cplusplus, node->as_string(prop_title)))
                         .ToStdView()) += "; }";
        }
        else
        {
            code.Str("wxEmptyString; }");
        }
    }
}

bool CppCodeGenerator::IsAccessSpecifier(const wxue::string& code)
{
    return code.is_sameas("public:") || code.is_sameas("protected:") || code.is_sameas("private:");
}

bool CppCodeGenerator::ShouldIndentAfter(const wxue::string& code)
{
    return code.contains("{") && !code.contains("}");
}
