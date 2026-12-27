/////////////////////////////////////////////////////////////////////////////
// Purpose:   Menu Item Generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [12-11-2026]

#include <array>  // std::to_array
#include <cctype>
#include <unordered_map>
#include <unordered_set>

#include <wx/artprov.h>            // wxArtProvider class
#include <wx/menu.h>               // wxMenu and wxMenuBar classes
#include <wx/propgrid/manager.h>   // wxPropertyGridManager
#include <wx/propgrid/propgrid.h>  // wxPropertyGrid
#include <wx/stockitem.h>          // wxIsStockID

#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "image_gen.h"      // CommonArtHeaderBundleName()
#include "image_handler.h"  // ImageHandler class
#include "mainframe.h"      // MainFrame -- Main window frame
#include "node.h"           // Node class
#include "node_creator.h"   // NodeCreator -- NodeCreator class
#include "undo_cmds.h"      // InsertNodeAction -- Undoable command classes derived from UndoAction
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

#include "gen_menuitem.h"

// clang-format off

static const std::unordered_map<std::string, std::string> map_id_artid = {

    { "wxID_OPEN", "wxART_FILE_OPEN" },
    { "wxID_SAVE", "wxART_FILE_SAVE" },
    { "wxID_SAVEAS", "wxART_FILE_SAVE_AS" },
    { "wxID_PRINT", "wxART_PRINT" },
    { "wxID_NEW", "wxART_NEW" },
    { "wxID_CLOSE", "wxART_CLOSE" },
    { "wxID_EXIT", "wxART_QUIT" },

    { "wxID_EDIT", "wxART_EDIT" },
    { "wxID_COPY", "wxART_COPY" },
    { "wxID_CUT", "wxART_CUT" },
    { "wxID_PASTE", "wxART_PASTE" },
    { "wxID_DELETE", "wxART_DELETE" },

    { "wxID_FIRST", "wxART_GOTO_FIRST" },
    { "wxID_LAST", "wxART_GOTO_LAST" },
    { "wxID_FIND", "wxART_FIND" },
    { "wxID_REPLACE", "wxART_FIND_AND_REPLACE" },
    { "wxID_UNDO", "wxART_UNDO" },
    { "wxID_REDO", "wxART_REDO" },

};

// clang-format on

// Mirrors Node::GenerateUniqueNameFromBase() in src/nodes/node.cpp -- strip any trailing digits and
// one trailing '_', then append 2, 3, ... until the candidate is unused.
static std::string MakeUniqueLocalName(std::string_view base,
                                       const std::unordered_set<std::string>& used)
{
    const std::string base_name(base);
    if (!used.contains(base_name))
    {
        return base_name;
    }

    std::string stem(base_name);
    while (!stem.empty() && std::isdigit(static_cast<unsigned char>(stem.back())) != 0)
    {
        stem.erase(stem.size() - 1, 1);
    }
    if (stem.empty())
    {
        return base_name;
    }
    if (stem.back() == '_')
    {
        stem.erase(stem.size() - 1, 1);
    }
    if (stem.empty())
    {
        return base_name;
    }

    std::string candidate(stem);
    for (int suffix = 2; used.contains(candidate); ++suffix)
    {
        candidate = stem + std::to_string(suffix);
    }
    return candidate;
}

// Every wxMenuItem shares the default var_name ("menu_item"), and each one is emitted as a
// block-scoped local in the same function scope, so an unqualified second declaration is a C++
// redefinition -- and in Python/Ruby a silently rebound variable. Disambiguate by walking the form
// in the same pre-order that GenConstruction emits nodes (a menu bar's menus, then each menu's
// items, and likewise inside a submenu) and reserving the local name of every earlier menu item.
static wxue::string GetLocalName(Node* node, GenLang language)
{
    const std::string base_name(node->get_NodeName(language));

    Node* form = node->get_Form();
    if (!form)
    {
        return wxue::string(base_name);
    }

    std::unordered_set<std::string> used;
    wxue::string local_name;
    bool found_target = false;

    auto walk = [&](Node* current, auto&& walk_fn) -> void
    {
        if (found_target)
        {
            return;
        }

        if (current == node)
        {
            local_name = wxue::string(MakeUniqueLocalName(base_name, used));
            found_target = true;
            return;
        }

        if (current->is_Gen(gen_wxMenuItem) && current->is_Local())
        {
            const std::string child_name =
                MakeUniqueLocalName(current->get_NodeName(language), used);
            used.insert(child_name);
        }

        for (const auto& child: current->get_ChildNodePtrs())
        {
            walk_fn(child.get(), walk_fn);
        }
    };

    walk(form, walk);

    if (!found_target)
    {
        return wxue::string(base_name);
    }
    return local_name;
}

Code& MenuItemGenerator::ItemName(Code& code, Node* node)
{
    if (!node)
    {
        node = code.node();
    }

    if (!node->is_Local())
    {
        return code.NodeName(node);
    }
    return code.Str(GetLocalName(node, code.get_language()));
}

bool MenuItemGenerator::ConstructionCode(Code& code)
{
    const Node* node =
        code.node();  // This is just for code readability -- could just use code.node() everywhere

    if (code.is_fortran())
    {
        // kwxFortran has no wxMenuItem wrapper object in the generated form. A stock id with an
        // empty label uses `call wx_menu_append_by_id(menu, wxID_EXIT())` (wx_menu.f90:241);
        // a radio item uses `call wx_menu_append_radio_item(menu, id, "label", "help")`
        // (wx_menu.f90:602), a check item `call wx_menu_append_check_item(...)`
        // (wx_menu.f90:588), and any other item
        // `call wx_menu_append(menu, id, "label", "help", .false.)` (wx_menu.f90:226). All of them
        // attach on the call, so nothing is emitted in SettingsCode() for that attach.
        const bool is_stock_id = wxIsStockID(static_cast<wxWindowID>(node->as_id(prop_id)));
        const bool has_label = !node->as_string(prop_label).empty();
        const std::string kind = node->as_string(prop_kind);
        const bool is_check = kind == "wxITEM_CHECK";
        const bool is_radio = kind == "wxITEM_RADIO";
        if (!has_label && is_stock_id && !is_check && !is_radio)
        {
            code.Str("call wx_menu_append_by_id(").ParentName().Comma();
            if (node->as_string(prop_stock_id) != "none")
            {
                std::string stock_name(node->as_string(prop_stock_id));
                if (stock_name.starts_with("wx"))
                {
                    stock_name.erase(0, 2);
                }
                code.Str(code.FfiConstant(stock_name));
            }
            else if (node->HasValue(prop_id))
            {
                code.Str(GetFortranIdExpression(code.node()));
            }
            else
            {
                code.Str(code.FfiConstant("ID_ANY"));
            }
            code.EndFunction();
            return true;
        }

        if (is_check)
        {
            code.Str("call wx_menu_append_check_item(");
        }
        else if (is_radio)
        {
            code.Str("call wx_menu_append_radio_item(");
        }
        else
        {
            code.Str("call wx_menu_append(");
        }
        code.ParentName().Comma().Str(GetFortranIdExpression(code.node())).Comma();
        if (has_label)
        {
            if (node->HasValue(prop_shortcut))
            {
                code.QuotedString(wxue::string() << node->as_string(prop_label) << '\t'
                                                 << node->as_string(prop_shortcut));
            }
            else
            {
                code.QuotedString(prop_label);
            }
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma();
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        if (!is_check && !is_radio)
        {
            code.Comma().Str(".false.");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // kwxJulia has no wxMenuItem wrapper object in the generated form. A stock id with an empty
        // label uses append_by_id!(menu, id) (wxmenu_gen.jl:141); anything else uses
        // append!(menu, id, "label", "", false) (wxmenu_gen.jl:126). Both attach on the call, so
        // nothing is emitted in SettingsCode() for that attach.
        const bool is_stock_id = wxIsStockID(static_cast<wxWindowID>(node->as_id(prop_id)));
        const bool has_label = !node->as_string(prop_label).empty();
        const std::string kind = node->as_string(prop_kind);
        const bool is_check = kind == "wxITEM_CHECK";
        const bool is_radio = kind == "wxITEM_RADIO";
        if (!has_label && is_stock_id && !is_check && !is_radio)
        {
            // append_by_id!(menu, KwxFFI.ID_EXIT())
            std::string stock_name;
            if (node->as_string(prop_stock_id) != "none")
            {
                stock_name = node->as_string(prop_stock_id);
            }
            else if (node->HasValue(prop_id))
            {
                stock_name = node->as_string(prop_id);
            }
            else
            {
                stock_name = "wxID_ANY";
            }
            if (stock_name.starts_with("wx"))
            {
                stock_name.erase(0, 2);
            }
            code.Str("append_by_id!(")
                .ParentName()
                .Comma()
                .Str(code.FfiConstant(stock_name))
                .EndFunction();
            return true;
        }

        // append_check_item!(menu, id, "label", "") (wxmenu_gen.jl:453),
        // append_radio_item!(menu, id, "label", "") (wxmenu_gen.jl:466) or
        // append!(menu, id, "label", "", false) (wxmenu_gen.jl:126). The check/radio helpers
        // take no bool argument.
        if (is_check)
        {
            code.Str("append_check_item!(");
        }
        else if (is_radio)
        {
            code.Str("append_radio_item!(");
        }
        else
        {
            code.Str("append!(");
        }
        code.ParentName().Comma().Str(GetJuliaIdExpression(code.node())).Comma();
        if (has_label)
        {
            if (node->HasValue(prop_shortcut))
            {
                code.QuotedString(wxue::string() << node->as_string(prop_label) << '\t'
                                                 << node->as_string(prop_shortcut));
            }
            else
            {
                code.QuotedString(prop_label);
            }
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma();
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        if (!is_check && !is_radio)
        {
            code.Comma().False();
        }
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // kwxGO has no wxMenuItem wrapper object in the generated form. A stock id with an empty
        // label uses menu.AppendById(wx.ID_EXIT); a check item uses AppendCheckItem(id, "label",
        // "") (menu_gen.go:323), a radio item AppendRadioItem(id, "label", "") (menu_gen.go:331),
        // and any other item Append(id, "label", "", false) (menu_gen.go:102). Both attach on the
        // call, so nothing is emitted in SettingsCode() for that attach. The id is the literal
        // number for an explicit numeric assignment (id="NAME=number").
        const bool is_stock_id = wxIsStockID(static_cast<wxWindowID>(node->as_id(prop_id)));
        const bool has_label = !node->as_string(prop_label).empty();
        const std::string kind = node->as_string(prop_kind);
        const bool is_check = kind == "wxITEM_CHECK";
        const bool is_radio = kind == "wxITEM_RADIO";
        code.ParentName();
        if (!has_label && is_stock_id && !is_check && !is_radio)
        {
            code.Function("AppendById(");
            if (node->as_string(prop_stock_id) != "none")
            {
                code.Add(prop_stock_id);
            }
            else if (node->HasValue(prop_id))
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

        code.Function(is_check ? "AppendCheckItem(" : is_radio ? "AppendRadioItem(" : "Append(");
        if (node->HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Comma();
        if (has_label)
        {
            if (node->HasValue(prop_shortcut))
            {
                code.QuotedString(wxue::string() << node->as_string(prop_label) << '\t'
                                                 << node->as_string(prop_shortcut));
            }
            else
            {
                code.QuotedString(prop_label);
            }
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma();
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        if (!is_check && !is_radio)
        {
            code.Comma().False();
        }
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // kwxLuaJIT has no wxMenuItem wrapper object in the generated form. A stock id with an
        // empty label and a normal kind uses menu:AppendById(wx.ID_EXIT) (wxmenu_gen.lua:123); a
        // check item uses AppendCheckItem(id, "label", "") (wxmenu_gen.lua:320), a radio item
        // AppendRadioItem(id, "label", "") (wxmenu_gen.lua:328), and any other item
        // menu:Append(id, "label", "", false) (wxmenu_gen.lua:115). The id is the literal number
        // for an explicit numeric assignment (id="NAME=number").
        const bool is_stock_id = wxIsStockID(static_cast<wxWindowID>(node->as_id(prop_id)));
        const bool has_label = !node->as_string(prop_label).empty();
        const std::string kind = node->as_string(prop_kind);
        const bool is_check = kind == "wxITEM_CHECK";
        const bool is_radio = kind == "wxITEM_RADIO";
        if (!has_label && is_stock_id && !is_check && !is_radio)
        {
            std::string stock_name;
            if (node->as_string(prop_stock_id) != "none")
            {
                stock_name = node->as_string(prop_stock_id);
            }
            else if (node->HasValue(prop_id))
            {
                stock_name = node->as_string(prop_id);
            }
            else
            {
                stock_name = "wxID_ANY";
            }
            if (stock_name.starts_with("wx") && stock_name.size() > 2)
            {
                stock_name.erase(0, 2);
            }
            code.ParentName()
                .Function("AppendById(")
                .Str(code.FfiConstant(stock_name))
                .EndFunction();
            return true;
        }

        code.ParentName().Function(is_check ? "AppendCheckItem(" :
                                              (is_radio ? "AppendRadioItem(" : "Append("));
        code.Str(GetLuaJITIdExpression(code.node()));
        code.Comma();
        if (has_label)
        {
            if (node->HasValue(prop_shortcut))
            {
                code.QuotedString(wxue::string() << node->as_string(prop_label) << '\t'
                                                 << node->as_string(prop_shortcut));
            }
            else
            {
                code.QuotedString(prop_label);
            }
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma();
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        if (!is_check && !is_radio)
        {
            code.Comma().False();
        }
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // kwxRust has no wxMenuItem wrapper in the generated form. A stock id with an empty label
        // uses menu.append_by_id(constants::ID_EXIT()) (menu.rs:160); a check or radio item uses
        // the kind-specific overload (menu.rs:382/388); anything else uses
        // menu.append(id, "label", "", false) (menu.rs:154). Every call attaches on the call, so
        // nothing is emitted in SettingsCode() for that attach.
        const bool is_stock_id = wxIsStockID(static_cast<wxWindowID>(node->as_id(prop_id)));
        const bool has_label = !node->as_string(prop_label).empty();
        code.ParentName();
        if (!has_label && is_stock_id)
        {
            code.Function("AppendById(");
            std::string stock_name;
            if (node->as_string(prop_stock_id) != "none")
            {
                stock_name = node->as_string(prop_stock_id);
            }
            else if (node->HasValue(prop_id))
            {
                stock_name = node->as_string(prop_id);
            }
            else
            {
                stock_name = "wxID_ANY";
            }
            if (stock_name.starts_with("wx"))
            {
                stock_name.erase(0, 2);
            }
            code.Str(code.FfiConstant(stock_name)).Str(")").Str(code.get_traits().stmt_end);
            return true;
        }

        const bool is_check_kind = node->as_string(prop_kind) == "wxITEM_CHECK";
        const bool is_radio_kind = node->as_string(prop_kind) == "wxITEM_RADIO";
        code.Function(is_check_kind ? "AppendCheckItem(" :
                                      (is_radio_kind ? "AppendRadioItem(" : "Append("));
        code.Str(GetRustIdExpression(code.node()));
        code.Comma();
        if (has_label)
        {
            if (node->HasValue(prop_shortcut))
            {
                code.QuotedString(wxue::string() << node->as_string(prop_label) << '\t'
                                                 << node->as_string(prop_shortcut));
            }
            else
            {
                code.QuotedString(prop_label);
            }
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma();
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        if (!is_check_kind && !is_radio_kind)
        {
            code.Comma().Str("false");
        }
        code.Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // kwxTypeScript has no wxMenuItem wrapper in the generated form. A stock id with an empty
        // label uses menu.AppendById(ID_EXIT); anything else uses
        // menu.Append(ID_ANY, createWxString("label").ptr, createWxString("").ptr, false).
        // Both attach on the call, so nothing is emitted in SettingsCode() for that attach.
        const bool is_stock_id = wxIsStockID(static_cast<wxWindowID>(node->as_id(prop_id)));
        const bool has_label = !node->as_string(prop_label).empty();
        code.ParentName();
        if (!has_label && is_stock_id)
        {
            // menu.AppendById(ID_EXIT)
            code.Function("AppendById(");
            if (node->as_string(prop_stock_id) != "none")
            {
                code.Add(prop_stock_id);
            }
            else if (node->HasValue(prop_id))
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

        // menu.Append(ID_ANY, createWxString("label").ptr, createWxString("").ptr, false)
        // Radio and check items use the dedicated AppendRadioItem/AppendCheckItem overloads
        // (wxMenu_gen.ts:365/378) so the item carries the right kind.
        const bool is_check_kind = node->as_string(prop_kind) == "wxITEM_CHECK" ||
                                   node->as_string(prop_kind) == "wxITEM_RADIO";
        code.Function(node->as_string(prop_kind) == "wxITEM_CHECK" ? "AppendCheckItem(" :
                      node->as_string(prop_kind) == "wxITEM_RADIO" ? "AppendRadioItem(" :
                                                                     "Append(");
        if (node->HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Str(", createWxString(");
        if (has_label)
        {
            if (node->HasValue(prop_shortcut))
            {
                code.QuotedString(wxue::string() << node->as_string(prop_label) << '\t'
                                                 << node->as_string(prop_shortcut));
            }
            else
            {
                code.QuotedString(prop_label);
            }
        }
        else
        {
            code.Str("\"\"");
        }
        code.Str(").ptr, createWxString(");
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Str(").ptr");
        if (!is_check_kind)
        {
            code.Str(", false");
        }
        code.EndFunction();
        return true;
    }

    code.AddAuto();

    // MenuItem nodes always have a parent (menu, menu bar, or popup menu).
    if (node->get_Parent()->is_Gen(gen_PopupMenu))
    {
        ItemName(code);
        code.AddIfCpp(" = Append(");
        code.AddIfPython(" = self.Append(");
        // wxRuby has no Append(); the equivalent is the snake_case append().
        code.AddIfRuby(" = append(");
        code.as_string(prop_id).Comma();
    }
    else
    {
        ItemName(code).CreateClass().ParentName().Comma();
        if (node->as_string(prop_stock_id) != "none")
        {
            // Code::Add(prop_stock_id) translates the wxID_* constant to each target language.
            code.Add(prop_stock_id).EndFunction();
            return true;
        }
        code.as_string(prop_id).Comma();
    }

    const wxue::string& label = node->as_string(prop_label);
    if (!label.empty())
    {
        if (node->HasValue(prop_shortcut))
        {
            code.QuotedString(wxue::string() << label << '\t' << node->as_string(prop_shortcut));
        }
        else
        {
            code.QuotedString(label);
        }
    }
    else
    {
        // Code::Add() translates "wxEmptyString" per target language ("''" for Ruby,
        // "wx.EmptyString" for Python), so this literal is valid for every language.
        code.Add("wxEmptyString");
    }

    if (code.HasValue(prop_help) || node->as_string(prop_kind) != "wxITEM_NORMAL")
    {
        // Code::Add(prop_kind) routes through Code::as_string() -> Code::Add(), which converts
        // the wx-prefixed constant (e.g. wxITEM_CHECK) to each target language's prefix.
        code.Comma().CheckLineLength().QuotedString(prop_help).Comma().Add(prop_kind);
    }
    code.EndFunction();

    return true;
}

bool MenuItemGenerator::SettingsCode(Code& code)
{
    const Node* node = code.node();
    if (code.HasValue(prop_extra_accels))
    {
        wxue::StringVector accel_list;
        accel_list.SetString(std::string_view(node->as_string(prop_extra_accels)), '"',
                             wxue::TRIM::both);

        if (code.is_cpp())
        {
            // auto_indent = indent::auto_keep_whitespace;
            code.OpenBrace().Add("wxAcceleratorEntry entry;").Eol();

            for (auto& accel: accel_list)
            {
                if (!accel.empty())
                {
                    code.Eol(eol_if_needed)
                        << "if (entry.FromString(" << GenerateQuotedString(accel) << "))";
                    ItemName(code.Eol().Tab()).Function("AddExtraAccel(entry").EndFunction();
                }
            }
            code.CloseBrace();
            code.UpdateBreakAt();
        }
        else if (code.is_python())  // python
        {
            code.Str("entry = ").Add("wxAcceleratorEntry()").Eol();
            for (auto& accel: accel_list)
            {
                if (!accel.empty())
                {
                    code.Str("if entry.FromString(").QuotedString(accel).Str(") :").Eol();
                    ItemName(code.Tab()).Str(".AddExtraAccel(entry)").Eol();
                }
            }
        }
        else if (code.is_ruby())
        {
            // TODO: [Randalphwa - 08-02-2023] Fill in once we have figured out how to handle
            // wxAcceleratorEntry in Ruby
            code.AddComment("Extra accelerators are not supported in wxRuby", true);
        }
        else
        {
            ASSERT_MSG(false, "Unknown language in MenuItemGenerator::SettingsCode()");
        }
    }

    if (code.HasValue(prop_bitmap))
    {
        code.Eol(eol_if_empty);
        if (code.is_cpp())
        {
            const wxue::string& description = node->as_string(prop_bitmap);
            const wxue::StringVector description_parts(description, BMP_PROP_SEPARATOR,
                                                       wxue::TRIM::both);
            wxue::string function_name = ProjectImages.GetBundleFuncName(description);
            if (function_name.empty())
            {
                function_name = CommonArtHeaderBundleName(&description_parts);
            }
            if (!function_name.empty())
            {
                // We get here if there is an Image List that contains the function to retrieve this
                // bundle.
                ItemName(code).Function("SetBitmap(");
                code << function_name;
                code.EndFunction();
            }

            else
            {
                wxue::string bundle_code;
                const bool is_vector_code = GenerateBundleCode(description, bundle_code);

                if (!is_vector_code)
                {
                    ItemName(code).Function("SetBitmap(");
                    code += bundle_code;
                    code.EndFunction();
                    code.Eol();
                }
                else  // bundle_code contains a vector
                {
                    code += bundle_code;
                    ItemName(code.Tab()).Function("SetBitmap(");
                    code += "wxBitmapBundle::FromBitmaps(bitmaps)";
                    code.EndFunction().CloseBrace();
                }
            }
        }
        else if (code.is_python())
        {
            const bool is_list_created = PythonBitmapList(code, prop_bitmap);
            ItemName(code).Function("SetBitmap(");
            if (is_list_created)
            {
                code += "wx.BitmapBundle.FromBitmaps(bitmaps)";
            }
            else
            {
                code.Bundle(prop_bitmap);
            }
            code.EndFunction();
        }
        else if (code.is_ruby())
        {
            ItemName(code).Function("SetBitmap(");
            code.Bundle(prop_bitmap).EndFunction();
        }
        else
        {
            ASSERT_MSG(false, "Unknown language in MenuItemGenerator::SettingsCode()");
        }
    }

    if (code.HasValue(prop_unchecked_bitmap))
    {
        code.AddComment("Set the unchecked bitmap");
        if (code.is_cpp())
        {
            const wxue::string& description = node->as_string(prop_unchecked_bitmap);
            const wxue::StringVector description_parts(description, BMP_PROP_SEPARATOR,
                                                       wxue::TRIM::both);
            wxue::string function_name = ProjectImages.GetBundleFuncName(description);
            if (function_name.empty())
            {
                function_name = CommonArtHeaderBundleName(&description_parts);
            }
            if (!function_name.empty())
            {
                // We get here if there is an Image List that contains the function to retrieve this
                // bundle.
                ItemName(code).Function("SetBitmap(");
                code << function_name << ", false";
                code.EndFunction();
            }
            else
            {
                wxue::string bundle_code;
                const bool is_vector_code = GenerateBundleCode(description, bundle_code);
                code.UpdateBreakAt();

                if (!is_vector_code)
                {
                    ItemName(code).Function("SetBitmap(");
                    code += bundle_code;
                    code.UpdateBreakAt();
                    code.Comma() += "false";
                    code.EndFunction();
                    code.UpdateBreakAt();
                }
                else  // bundle_code contains a vector
                {
                    code += bundle_code;
                    ItemName(code.Tab()).Function("SetBitmap(");
                    code += "wxBitmapBundle::FromBitmaps(bitmaps)";
                    code.UpdateBreakAt();
                    code.Comma() += "false";
                    code.EndFunction().CloseBrace();
                }
            }
        }

        else if (code.is_python())
        {
            code.Eol(eol_if_needed);
            const bool is_list_created = PythonBitmapList(code, prop_unchecked_bitmap);
            ItemName(code).Function("SetBitmap(");
            if (is_list_created)
            {
                code += "wx.BitmapBundle.FromBitmaps(bitmaps)";
            }
            else
            {
                code.Bundle(prop_unchecked_bitmap);
            }
            code.Comma().False().EndFunction();
        }
        else if (code.is_ruby())
        {
            ItemName(code.Eol(eol_if_needed)).Function("SetBitmap(");
            code.Bundle(prop_unchecked_bitmap).Comma().False().EndFunction();
        }
    }

    // MenuItem nodes always have a parent (menu, menu bar, or popup menu).
    if (!node->get_Parent()->is_Gen(gen_PopupMenu))
    {
        // Go, TypeScript, Rust, Julia, Fortran and LuaJIT attach the item in ConstructionCode()
        // itself (AppendById / append_by_id! / append! / wx_menu_append_by_id / AppendById) or
        // produce no wxMenuItem wrapper at all, so there is no separate Append here.
        if (!code.is_go() && !code.is_typescript() && !code.is_rust() && !code.is_julia() &&
            !code.is_fortran() && !code.is_luajit())
        {
            code.Eol(eol_if_empty).ParentName().Function("Append(");
            ItemName(code).EndFunction();
        }
    }

    if ((node->as_string(prop_kind) == "wxITEM_CHECK" ||
         node->as_string(prop_kind) == "wxITEM_RADIO") &&
        code.IsTrue(prop_checked))
    {
        if (code.is_typescript())
        {
            // No wxMenuItem wrapper exists; checked state is applied through the owning menu's
            // Check(id, check) member (wxMenu_gen.ts:147).
            code.Eol(eol_if_empty)
                .ParentName()
                .Function("Check(")
                .Add(prop_id)
                .Comma()
                .True()
                .EndFunction();
        }
        else if (code.is_rust())
        {
            // No wxMenuItem wrapper exists; checked state is applied through the owning menu's
            // check(id, check) member (menu.rs:186).
            code.Eol(eol_if_empty)
                .ParentName()
                .Function("Check(")
                .Str(GetRustIdExpression(code.node()))
                .Comma()
                .True()
                .Str(")")
                .Str(code.get_traits().stmt_end);
        }
        else if (code.is_go())
        {
            // No wxMenuItem wrapper exists; checked state is applied through the owning menu's
            // Check(id, true) member (menu_gen.go:138).
            code.Eol(eol_if_empty)
                .ParentName()
                .Function("Check(")
                .Add(prop_id)
                .Comma()
                .True()
                .EndFunction();
        }
        else if (code.is_julia())
        {
            // No wxMenuItem wrapper exists; checked state is applied through the owning menu's
            // check!(menu, id, true) (wxmenu_gen.jl:185).
            code.Eol(eol_if_empty)
                .Str("check!(")
                .ParentName()
                .Comma()
                .Str(GetJuliaIdExpression(code.node()))
                .Comma()
                .True()
                .EndFunction();
        }
        else if (code.is_luajit())
        {
            // No wxMenuItem wrapper exists; checked state is applied through the owning menu's
            // Check(id, check) member (wxmenu_gen.lua:151).
            code.Eol(eol_if_empty)
                .ParentName()
                .Function("Check(")
                .Str(GetLuaJITIdExpression(code.node()))
                .Comma()
                .True()
                .EndFunction();
        }
        else if (code.is_fortran())
        {
            // No wxMenuItem wrapper exists; checked state is applied through the owning menu's
            // wx_menu_check(menu, id, .true.) subroutine (wx_menu.f90:285).
            code.Eol(eol_if_empty)
                .Str("call wx_menu_check(")
                .ParentName()
                .Comma()
                .Str(GetFortranIdExpression(code.node()))
                .Str(", .true.)");
        }
        else
        {
            ItemName(code.Eol(eol_if_empty)).Function("Check(").EndFunction();
        }
    }

    return true;
}

// ConstructionCode() reads the stock id, id, label, shortcut, help and kind (a stock id
// short-circuits the rest); SettingsCode() emits the checked state. The bitmap and
// extra-accelerator branches are C++/Python/Ruby only, so those properties are deliberately absent.
auto MenuItemGenerator::GetFfiHandledProps() const -> std::span<const GenEnum::PropName>
{
    static constexpr auto handled = std::to_array<GenEnum::PropName>({
        prop_stock_id,
        prop_id,
        prop_label,
        prop_shortcut,
        prop_help,
        prop_kind,
        prop_checked,
    });
    return handled;
}

bool MenuItemGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/menu.h>", set_src, set_hdr);
    if (node->HasValue(prop_extra_accels))
    {
        InsertGeneratorInclude(node, "#include <wx/accel.h>", set_src, set_hdr);
    }

    return true;
}

int MenuItemGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    // MenuItem nodes always have a parent; a MenuItem whose parent is a sizer is a menu item
    // inside a popup menu.
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxMenuItem");

    if (node->as_string(prop_stock_id) != "none")
    {
        GenXrcBitmap(node, item, xrc_flags);

        if (xrc_flags & xrc::add_comments)
        {
            GenXrcComments(node, item);
        }

        return result;
    }

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_PROP(prop_shortcut, "accel")
    if (node->HasValue(prop_extra_accels))
    {
        pugi::xml_node child = item.append_child("extra-accels");
        wxue::StringVector accel_list;
        accel_list.SetString(std::string_view(node->as_string(prop_extra_accels)), '"',
                             wxue::TRIM::both);
        for (auto& accel: accel_list)
        {
            if (!accel.empty())
            {
                child.append_child("accel").text().set(accel);
            }
        }
    }
    ADD_ITEM_PROP(prop_help, "help")
    ADD_ITEM_BOOL(prop_checked, "checked")
    if (node->as_bool(prop_disabled))
    {
        item.append_child("enabled").text().set("0");
    }

    if (node->as_string(prop_kind) == "wxITEM_RADIO")
    {
        item.append_child("radio").text().set("1");
    }
    else if (node->as_string(prop_kind) == "wxITEM_CHECK")
    {
        item.append_child("checkable").text().set("1");
    }

    GenXrcBitmap(node, item, xrc_flags);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void MenuItemGenerator::ChangeEnableState(wxPropertyGridManager* prop_grid,
                                          NodeProperty* changed_prop)
{
    // map_PropNames is a compile-time table containing every PropName, so the .at() lookups
    // below (prop_label, prop_help, prop_id) cannot throw.
    if (changed_prop->isProp(prop_stock_id))
    {
        if (auto* pg_setting = prop_grid->GetProperty(wxString(map_PropNames.at(prop_label)));
            pg_setting)
        {
            pg_setting->Enable(changed_prop->value() == "none");
        }
        if (auto* pg_setting = prop_grid->GetProperty(wxString(map_PropNames.at(prop_help)));
            pg_setting)
        {
            pg_setting->Enable(changed_prop->value() == "none");
        }
        if (auto* pg_setting = prop_grid->GetProperty(wxString(map_PropNames.at(prop_id)));
            pg_setting)
        {
            pg_setting->Enable(changed_prop->value() == "none");
        }
    }
}

bool MenuItemGenerator::ModifyProperty(NodeProperty* prop, wxue::string_view value)
{
    if (prop->isProp(prop_stock_id))
    {
        if (value != "none")
        {
            auto undo_stock_id = std::make_shared<ModifyProperties>("Stock ID");
            undo_stock_id->addProperty(prop, value);
            // A MenuItem node always has prop_label, prop_help, prop_id, and prop_bitmap, so
            // get_PropPtr() here is guaranteed to be non-null.
            undo_stock_id->addProperty(
                prop->getNode()->get_PropPtr(prop_label),
                wxGetStockLabel(NodeCreation.get_ConstantAsInt(value.as_str())).utf8_string());
            undo_stock_id->addProperty(
                prop->getNode()->get_PropPtr(prop_help),
                wxGetStockHelpString(NodeCreation.get_ConstantAsInt(value.as_str())).utf8_string());
            undo_stock_id->addProperty(prop->getNode()->get_PropPtr(prop_id), value);

            if (auto result = map_id_artid.find(value.as_str()); result != map_id_artid.end())
            {
                undo_stock_id->addProperty(prop->getNode()->get_PropPtr(prop_bitmap),
                                           wxue::string("Art;") << result->second << "|wxART_MENU");
            }
            wxGetFrame().PushUndoAction(undo_stock_id);
            return true;
        }
    }
    return false;
}
