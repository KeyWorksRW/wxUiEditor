//////////////////////////////////////////////////////////////////////////
// Purpose:   wxStatusBar generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [09-22-2026]

#include <wx/statusbr.h>  // wxStatusBar class interface

#include <array>  // std::to_array

#include "code.h"             // Code -- Helper class for generating code
#include "ffi_names.h"        // GetGoFormReceiver
#include "gen_common.h"       // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"    // Common XRC generating functions
#include "mockup_parent.h"    // Top-level MockUp Parent window
#include "node.h"             // Node class
#include "node_creator.h"     // Class used to create nodes
#include "project_handler.h"  // ProjectHandler class
#include "pugixml.hpp"        // xml read/write/create/process
#include "utils.h"            // Utility functions that work with properties
#include "version.h"          // Version numbers and other constants
#include "write_code.h"       // WriteCode -- Write code to Scintilla or file

#include "wxue_namespace/wxue_string.h"  // wxue:: helpers

#include "gen_status_bar.h"

wxObject* StatusBarGenerator::CreateMockup(Node* node, wxObject* parent)
{
    int org_style = GetStyleInt(node);
    // Don't display the gripper as it can resize our main window rather than just the mockup window
    auto* widget =
        new wxStatusBar(wxStaticCast(parent, wxWindow), wxID_ANY, org_style & ~wxSTB_SIZEGRIP);

    const std::vector<NODEPROP_STATUSBAR_FIELD> fields = node->as_statusbar_fields(prop_fields);
    if (!fields.empty())
    {
        bool set_width = false;
        bool set_style = false;
        for (auto& iter: fields)
        {
            if (!iter.width.empty() && iter.width.atoi() != -1)
            {
                set_width = true;
            }
            if (!iter.style.empty() && iter.style != "wxSB_NORMAL")
            {
                set_style = true;
            }
        }

        if (set_width)
        {
            std::vector<int> widths;
            for (auto& iter: fields)
            {
                widths.push_back(iter.width.atoi());
            }
            widget->SetFieldsCount(static_cast<int>(widths.size()), widths.data());
        }
        else
        {
            widget->SetFieldsCount(to_int(fields.size()));
        }
        if (set_style)
        {
            std::vector<int> styles;
            for (auto& iter: fields)
            {
                styles.push_back(NodeCreation.get_ConstantAsInt(iter.style));
            }
            widget->SetStatusStyles(to_int(styles.size()), styles.data());
        }
    }
    else
    {
        // The default is to have one field
        widget->SetFieldsCount(1);
    }

    if (org_style & wxSTB_SIZEGRIP)
    {
        widget->SetStatusText("gripper not displayed in Mock Up");
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool StatusBarGenerator::ConstructionCode(Code& code)
{
    Node* node = code.node();  // This is just for convenience
    int num_fields = 0;
    const std::vector<NODEPROP_STATUSBAR_FIELD> fields = node->as_statusbar_fields(prop_fields);

    // GetRequiredVersion() checks see if the value starts with a digit -- if so, it's the
    // old style. If it isn't a digit, then it's a style which returns minRequiredVer+1.
    if (GetRequiredVersion(node) > minRequiredVer)
    {
        num_fields = to_int(fields.size());
    }
    else
    {
        num_fields = node->as_int(prop_fields);
    }

    if (node->HasValue(prop_subclass))
    {
        code.AddAuto().NodeName();
        code.CreateClass(false, "", true);
        code.ValidParentName().Comma().as_string(prop_id).Comma().Style();
        if (node->HasValue(prop_window_name))
        {
            code.Comma().QuotedString(prop_window_name);
        }
        code.EndFunction();
        if (num_fields > 0)
        {
            code.Eol().NodeName().Function("SetFieldsCount(").itoa(num_fields).EndFunction();
        }
        code.Eol().FormFunction("SetStatusBar(").NodeName().EndFunction();
        return true;
    }

    if (code.is_fortran())
    {
        // statusBar = wx_frame_create_status_bar(form_window, 1, wxSTB_DEFAULT_STYLE(),
        //     wxID_ANY()) -- kwxFortran attaches a status bar through the frame (wx_frame.f90:251);
        // a pre-built wxStatusBar cannot be handed to the frame. The default style is spelled out
        // because the wrapper has no optional parameters.
        code.Eol(eol_if_needed)
            .NodeName()
            .Str(" = wx_frame_create_status_bar(")
            .Str(GetFortranFormVar(node->get_Form()))
            .Comma()
            .itoa(num_fields)
            .Comma();
        if (node->HasValue(prop_style))
        {
            code.Str(GetFortranFlagExpression(code, node->as_string(prop_style)));
        }
        else
        {
            code.Str(code.FfiConstant("STB_DEFAULT_STYLE"));
        }
        code.Comma();
        if (node->HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            std::string id_name(node->as_string(prop_id));
            if (id_name.starts_with("wx"))
            {
                id_name.erase(0, 2);
            }
            code.Str(code.FfiConstant(id_name));
        }
        else
        {
            code.Str(code.FfiConstant("ID_ANY"));
        }
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // kwxJulia attaches a status bar through create_status_bar(frame, number, style, id)
        // (wxframe_gen.jl:157) -- a pre-built wxStatusBar cannot be handed to the frame. The
        // default style is spelled out because the wrapper has no optional parameters.
        code.Eol(eol_if_needed)
            .Str("create_status_bar(")
            .Str(GetJuliaFormVar(node->get_Form()))
            .Comma();
        code.itoa(num_fields).Comma();
        if (node->HasValue(prop_style))
        {
            code.Str(GetJuliaFlagExpression(node, node->as_string(prop_style)));
        }
        else
        {
            code.Str(code.FfiConstant("STB_DEFAULT_STYLE"));
        }
        code.Comma();
        if (node->HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            std::string id_name(node->as_string(prop_id));
            if (id_name.starts_with("wx"))
            {
                id_name.erase(0, 2);
            }
            code.Str(code.FfiConstant(id_name));
        }
        else
        {
            code.Str(code.FfiConstant("ID_ANY"));
        }
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // kwxGO attaches a status bar through Frame.CreateStatusBar(number, style, id) -- a
        // pre-built wxStatusBar cannot be handed to the frame. The default style is spelled out
        // because the wrapper has no optional parameters.
        code.Eol(eol_if_needed)
            .Str(GetGoFormReceiver(node->get_Form()))
            .Str(".CreateStatusBar(")
            .itoa(num_fields)
            .Comma();
        if (node->HasValue(prop_style))
        {
            code.Add(prop_style);
        }
        else
        {
            code.Add("wxSTB_DEFAULT_STYLE");
        }
        code.Comma();
        if (node->HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // kwxRust attaches a status bar through Frame::create_status_bar(number, style, id)
        // (frame.rs:188) -- a pre-built wxStatusBar cannot be handed to the frame. The default
        // style is spelled out because the wrapper has no optional parameters.
        code.Eol(eol_if_needed)
            .Str(GetRustFormVar(node->get_Form()))
            .Str(".create_status_bar(")
            .itoa(num_fields)
            .Comma();
        if (node->HasValue(prop_style))
        {
            code.Str(GetRustFlagExpression(node, node->as_string(prop_style)));
        }
        else
        {
            code.Str(code.FfiConstant("STB_DEFAULT_STYLE"));
        }
        code.Comma();
        if (node->HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            std::string id_name(node->as_string(prop_id));
            if (id_name.starts_with("wx"))
            {
                id_name.erase(0, 2);
            }
            code.Str(code.FfiConstant(id_name));
        }
        else
        {
            code.Str(code.FfiConstant("ID_ANY"));
        }
        code.Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // kwxTypeScript attaches a status bar through frame.CreateStatusBar(number, style, id) -- a
        // pre-built wxStatusBar cannot be handed to the frame. The default style is spelled out
        // because the wrapper has no optional parameters.
        code.Eol(eol_if_needed)
            .Str(GetTypeScriptFormVar(node->get_Form()))
            .Str(".CreateStatusBar(")
            .itoa(num_fields)
            .Str(", ");
        if (node->HasValue(prop_style))
        {
            code.Add(prop_style);
        }
        else
        {
            code.Add("wxSTB_DEFAULT_STYLE");
        }
        code.Str(", ");
        if (node->HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // kwxLuaJIT attaches a status bar through frame:CreateStatusBar(number, style, id)
        // (wxframe_gen.lua:129) -- a pre-built wxStatusBar cannot be handed to the frame. The
        // default style is spelled out because the wrapper has no optional parameters.
        code.Eol(eol_if_needed)
            .Str("local ")
            .NodeName()
            .Str(" = ")
            .Str(GetLuaJITFormVar(node->get_Form()))
            .Function("CreateStatusBar(")
            .itoa(num_fields)
            .Comma();
        if (node->HasValue(prop_style))
        {
            code.Str(GetLuaJITFlagExpression(node, node->as_string(prop_style)));
        }
        else
        {
            code.Str(code.FfiConstant("STB_DEFAULT_STYLE"));
        }
        code.Comma().Str(GetLuaJITIdExpression(node)).EndFunction();
        return true;
    }

    code.Eol(eol_if_needed).AddAuto().NodeName().Str(" = ").FormFunction("CreateStatusBar(");

    // Note that CreateStatusBar() takes the style before the id -- the opposite order from the
    // wxStatusBar constructor used by the prop_subclass branch above. Because the arguments are
    // positional, the style must be emitted to reach a non-default id.
    if (node->HasValue(prop_window_name))
    {
        code.itoa(num_fields).Comma().Style().Comma().as_string(prop_id);
        code.Comma().QuotedString(prop_window_name);
    }
    else if (node->as_int(prop_style) != wxSTB_DEFAULT_STYLE || node->as_int(prop_window_style) > 0)
    {
        code.itoa(num_fields).Comma().Style();
        if (node->as_string(prop_id) != "wxID_ANY")
        {
            code.Comma().as_string(prop_id);
        }
    }
    else if (node->as_string(prop_id) != "wxID_ANY")
    {
        code.itoa(num_fields).Comma().Style().Comma().as_string(prop_id);
    }
    else if (num_fields > 1)
    {
        code.itoa(num_fields);
    }

    code.EndFunction();

    return true;
}

void StatusBarGenerator::AfterCreation(wxObject* wxobject, wxWindow* /* wxparent */, Node* node,
                                       bool is_preview)
{
    wxStatusBar* status_bar = wxDynamicCast(wxobject, wxStatusBar);
    if (!status_bar)
    {
        return;
    }

    const int num_fields = status_bar->GetFieldsCount();
    std::set<int> used_fields;

    for (size_t i = 0; i < node->get_ChildCount(); ++i)
    {
        Node* child = node->get_Child(i);
        const int field_index = child->as_int(prop_field_index);
        // AddFieldControl() uses wxCHECK_MSG, so an out-of-range or duplicate field index would
        // display an assert dialog in the Mockup.
        if (field_index < 0 || field_index >= num_fields || used_fields.contains(field_index))
        {
            continue;
        }

        const wxObject* child_object =
            is_preview ? child->get_MockupObject() : getMockup()->get_Child(wxobject, i);
        wxWindow* window = wxDynamicCast(child_object, wxWindow);
        if (window)
        {
            status_bar->AddFieldControl(field_index, window);
            used_fields.insert(field_index);
        }
    }
}

bool StatusBarGenerator::AfterChildrenCode(Code& code)
{
    Node* node = code.node();
    if (node->get_ChildCount() == 0 || !code.is_cpp())
    {
        // AddFieldControl() is C++ only, so no other language generates anything here.
        return false;
    }

    int num_fields = 0;
    if (GetRequiredVersion(node) > minRequiredVer)
    {
        num_fields = to_int(node->as_statusbar_fields(prop_fields).size());
    }
    else
    {
        num_fields = node->as_int(prop_fields);
    }

    std::vector<Node*> field_children;
    std::vector<int> field_indices;
    std::vector<Node*> skipped_children;
    std::set<int> used_fields;

    for (size_t i = 0; i < node->get_ChildCount(); ++i)
    {
        Node* child = node->get_Child(i);
        const int field_index = child->as_int(prop_field_index);
        if (field_index < 0 || field_index >= num_fields || used_fields.contains(field_index))
        {
            skipped_children.push_back(child);
            continue;
        }
        field_children.push_back(child);
        field_indices.push_back(field_index);
        used_fields.insert(field_index);
    }

    if (field_children.empty())
    {
        return false;
    }

    const bool use_conditional =
        Project.get_LangVersion(GenLang::cplusplus) < CPP_WIDGETS_VERSION_3_3_0;
    if (use_conditional)
    {
        code.Str("#if wxCHECK_VERSION(3, 3, 0)");
    }

    for (size_t child_index = 0; child_index < field_children.size(); ++child_index)
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("AddFieldControl(")
            .itoa(field_indices[child_index])
            .Comma()
            .NodeName(field_children[child_index])
            .EndFunction();
    }

    if (use_conditional)
    {
        code.Eol().Str("#endif");
    }

    // Emitted after the conditional block so the comment is never guarded out.
    for (Node* child: skipped_children)
    {
        code.Eol(eol_if_needed)
            .Str("// ")
            .NodeName(child)
            .Str(" was not added: field_index is out of range or already used.");
    }

    return true;
}

bool StatusBarGenerator::SettingsCode(Code& code)
{
    // A single field can be represented by 1 which uses the older style of setting.
    if (GetRequiredVersion(code.node()) <= minRequiredVer)
    {
        return true;
    }

    const std::vector<NODEPROP_STATUSBAR_FIELD> fields =
        code.node()->as_statusbar_fields(prop_fields);
    if (fields.empty())
    {
        // A zero-length field list would generate an invalid zero-size array (sb_field_widths[0]).
        // The GetRequiredVersion() gate above means this cannot normally happen -- this is
        // defensive only.
        return true;
    }

    wxue::string widths, styles;
    for (auto& iter: fields)
    {
        if (!widths.empty())
        {
            widths += ", ";
        }
        // Substitute a default for an empty entry so the emitted list is never malformed
        // (e.g. `{100, , 50}` or `[100, , 50]`).
        if (iter.width.empty())
        {
            widths += "-1";
        }
        else
        {
            widths += iter.width;
        }

        if (!styles.empty())
        {
            styles += ", ";
        }
        if (iter.style.empty())
        {
            styles += "wxSB_NORMAL";
        }
        else
        {
            styles += iter.style;
        }
    }

    if (code.is_cpp())
    {
        code.OpenBrace();
        code << "const int sb_field_widths[" << fields.size() << "] = {" << widths << "};";
        code.Eol()
            .NodeName()
            .Function("SetStatusWidths(")
            .itoa(fields.size())
            .Comma()
            .Str("sb_field_widths);");
        code.Eol()
            .Str("const int sb_field_styles[")
            .itoa(fields.size())
            .Str("] = {")
            .Str(styles)
            .Str("};");
        code.Eol()
            .NodeName()
            .Function("SetStatusStyles(")
            .itoa(fields.size())
            .Comma()
            .Str("sb_field_styles);");
        code.CloseBrace();
    }
    else
    {
        code.Eol(eol_if_empty)
            .NodeName()
            .Function("SetStatusWidths([")
            .Str(widths)
            .Str("]")
            .EndFunction();

        code.Eol(eol_if_empty).NodeName().Function("SetStatusStyles([");
        bool is_first_style_set = false;
        for (auto& iter: fields)
        {
            if (is_first_style_set)
            {
                code.Comma();
            }
            else
            {
                is_first_style_set = true;
            }
            // Add() translates the wx identifier for Python (wx.SB_NORMAL) and Ruby
            // (Wx::SB_NORMAL); Str() would emit the raw C++ constant.
            if (iter.style.empty())
            {
                code.Add("wxSB_NORMAL");
            }
            else
            {
                code.Add(iter.style);
            }
        }
        code.Str("]").EndFunction();
    }
    return true;
}

int StatusBarGenerator::GetRequiredVersion(Node* node)
{
    if (!node->HasValue(prop_fields))
    {
        return BaseGenerator::GetRequiredVersion(node);
    }
    // HasValue() doesn't guarantee a non-empty string, and indexing an empty string would be
    // out of bounds.
    const auto value = node->as_string(prop_fields);
    if (value.empty() || wxue::is_digit(value[0]))
    {
        return BaseGenerator::GetRequiredVersion(node);
    }
    return std::max(minRequiredVer + 1, BaseGenerator::GetRequiredVersion(node));
}

// ConstructionCode()/SettingsCode() branch on the field list, the id, the style and the window
// name; AfterChildrenCode() is C++ only and emits nothing for the kwx languages. prop_subclass is
// a C++ class-selection property, so it is deliberately absent.
auto StatusBarGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_fields,
        prop_id,
        prop_style,
        prop_window_style,
        prop_window_name,
    });
    return handled;
}

bool StatusBarGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/statusbr.h>", set_src, set_hdr);
    return true;
}

int StatusBarGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxStatusBar");

    if (GetRequiredVersion(node) > minRequiredVer)
    {
        const std::vector<NODEPROP_STATUSBAR_FIELD> fields = node->as_statusbar_fields(prop_fields);
        if (!fields.empty())
        {
            wxue::string widths, styles;
            for (auto& iter: fields)
            {
                if (!widths.empty())
                {
                    widths += ",";
                }
                widths += iter.width;
                if (!styles.empty())
                {
                    styles += ",";
                }
                styles += iter.style;
            }
            item.append_child("fields").text().set(std::to_string(fields.size()));
            item.append_child("widths").text().set(widths);
            item.append_child("styles").text().set(styles);
        }
    }
    else
    {
        ADD_ITEM_PROP(prop_fields, "fields")
    }

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void StatusBarGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxStatusBarXmlHandler");
}
