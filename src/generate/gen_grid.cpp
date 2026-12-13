/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxGrid generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/grid.h>  // wxGrid base header

#include <string>
#include <string_view>

#include "code.h"           // Code -- Helper class for generating code
#include "ffi_names.h"      // FfiLocalName
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "pugixml.hpp"      // xml read/write/create/process
#include "utils.h"          // Utility functions that work with properties

#include "gen_grid.h"

wxObject* GridGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* grid = new wxGrid(wxStaticCast(parent, wxWindow), wxID_ANY, DlgPoint(node, prop_pos),
                            DlgSize(node, prop_size), GetStyleInt(node));

    wxGridUpdateLocker prevent_updates(grid);

    if (node->as_int(prop_default_row_size) > 0)
    {
        grid->SetDefaultRowSize(node->as_int(prop_default_row_size));
    }
    if (node->as_int(prop_default_col_size) > 0)
    {
        grid->SetDefaultColSize(node->as_int(prop_default_col_size));
    }

    grid->CreateGrid(node->as_int(prop_rows), node->as_int(prop_cols));

    // Grid category
    grid->EnableGridLines(node->as_bool(prop_grid_lines));
    if (node->HasValue(prop_grid_line_color))
    {
        grid->SetGridLineColour(node->as_wxColour(prop_grid_line_color));
    }
    grid->EnableDragGridSize(node->as_bool(prop_drag_grid_size));
    grid->SetMargins(node->as_int(prop_margin_width), node->as_int(prop_margin_height));
    if (node->as_string(prop_cell_fit) != "overflow")
    {
        if (node->as_string(prop_cell_fit) == "clip")
        {
            grid->SetDefaultCellFitMode(wxGridFitMode::Clip());
        }
        else if (node->as_string(prop_cell_fit) == "ellipsize")
        {
            grid->SetDefaultCellFitMode(wxGridFitMode::Ellipsize());
        }
    }

    if (node->as_int(prop_selection_mode) != 0)
    {
        grid->SetSelectionMode(
            static_cast<wxGrid::wxGridSelectionModes>(node->as_int(prop_selection_mode)));
    }

    // Label category
    if (node->as_bool(prop_native_col_header))
    {
        grid->UseNativeColHeader();
    }
    else if (node->as_bool(prop_native_col_labels))
    {
        grid->SetUseNativeColLabels();
    }

    grid->SetColLabelAlignment(node->as_int(prop_col_label_horiz_alignment),
                               node->as_int(prop_col_label_vert_alignment));
    grid->SetColLabelSize(node->as_int(prop_col_label_size));

    if (node->HasValue(prop_label_bg))
    {
        grid->SetLabelBackgroundColour(node->as_wxColour(prop_label_bg));
    }
    if (node->HasValue(prop_label_text))
    {
        grid->SetLabelTextColour(node->as_wxColour(prop_label_text));
    }
    if (node->HasValue(prop_label_font))
    {
        grid->SetLabelFont(node->as_wxFont(prop_label_font));
    }
    // Columns category

    grid->EnableDragColMove(node->as_bool(prop_drag_col_move));
    grid->EnableDragColSize(node->as_bool(prop_drag_col_size));

    if (node->HasValue(prop_column_sizes))
    {
        int index = 0;
        for (auto& iter: node->as_wxArrayString(prop_column_sizes))
        {
            grid->SetColSize(index++, wxAtoi(iter));
        }
    }

    if (node->HasValue(prop_col_label_values))
    {
        int index = 0;
        for (auto& iter: node->as_wxArrayString(prop_col_label_values))
        {
            grid->SetColLabelValue(index++, iter);
        }
    }

    // Rows category

    if (!node->as_string(prop_tab_behaviour).is_sameas("Tab_Stop"))
    {
        grid->SetTabBehaviour(static_cast<wxGrid::TabBehaviour>(node->as_int(prop_tab_behaviour)));
    }

    grid->SetRowLabelAlignment(node->as_int(prop_row_label_horiz_alignment),
                               node->as_int(prop_row_label_vert_alignment));
    grid->SetRowLabelSize(node->as_int(prop_row_label_size));

    grid->EnableDragRowSize(node->as_bool(prop_drag_row_size));

    if (node->HasValue(prop_row_sizes))
    {
        int index = 0;
        for (auto& iter: node->as_wxArrayString(prop_row_sizes))
        {
            grid->SetRowSize(index++, wxAtoi(iter));
        }
    }

    if (node->HasValue(prop_row_label_values))
    {
        int index = 0;
        for (auto& iter: node->as_wxArrayString(prop_row_label_values))
        {
            grid->SetRowLabelValue(index++, iter);
        }
    }

    // Cell Properties
    grid->SetDefaultCellAlignment(node->as_int(prop_cell_horiz_alignment),
                                  node->as_int(prop_cell_vert_alignment));

    if (node->HasValue(prop_cell_bg))
    {
        grid->SetDefaultCellBackgroundColour(node->as_wxColour(prop_cell_bg));
    }
    if (node->HasValue(prop_cell_text))
    {
        grid->SetDefaultCellTextColour(node->as_wxColour(prop_cell_text));
    }
    if (node->HasValue(prop_cell_font))
    {
        grid->SetDefaultCellFont(node->as_wxFont(prop_cell_font));
    }

    if (node->as_int(prop_default_row_size) > 0)
    {
        grid->SetDefaultRowSize(node->as_int(prop_default_row_size));
    }
    else if (node->as_bool(prop_autosize_rows))
    {
        grid->AutoSizeRows();
    }

    if (node->as_int(prop_default_col_size) > 0)
    {
        grid->SetDefaultColSize(node->as_int(prop_default_col_size));
    }
    else if (node->as_int(prop_autosize_cols))
    {
        grid->AutoSizeColumns();
    }

    grid->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return grid;
}

// A wx constant property expressed in the language's spelling. The XML declares an explicit default
// for each of these, but a project saved before that default existed can still hold an empty value;
// `fallback` keeps the call well-formed instead of emitting a bare `wx.`.
[[nodiscard]] static std::string GridConstant(const Code& code, const wxue::string& value,
                                              std::string_view fallback)
{
    std::string name(value);
    if (name.empty())
    {
        name = fallback;
    }
    if (name.starts_with("wx"))
    {
        name.erase(0, 2);
    }
    return code.FfiConstant(name);
}

// kwxFortran renames wxGRID_AUTOSIZE to wxGRID_AUTOSIZE_FLAG (kwxffi_global.f90:7971); every
// other lane exports the plain name.
[[nodiscard]] static std::string GridAutoSizeConstant(const Code& code)
{
    if (code.is_fortran())
    {
        return "wxGRID_AUTOSIZE_FLAG()";
    }
    return code.FfiConstant("GRID_AUTOSIZE");
}

// The second argument of the default-size/autosize setters is an int in Go, Fortran and LuaJIT and
// a bool in Julia, Rust and TypeScript (grid_gen.go:1007, wx_grid.f90:1964, wxgrid_gen.lua:944,
// wxgrid_gen.jl:1328, src/grid.rs:1163, wxGrid_gen.ts:1055).
[[nodiscard]] static std::string GridSizeFlagArgument(const Code& code, bool value)
{
    if (code.is_go() || code.is_fortran() || code.is_luajit())
    {
        return value ? "1" : "0";
    }
    return value ? "true" : "false";
}

// A no-argument member cannot go through GenFfiCall(): Fortran and Julia place the receiver inside
// the parenthesis and GenFfiCall always writes `, ` after it, which would leave a trailing comma.
// wx_grid_hide_col_labels / hide_col_labels! / :HideColLabels / .HideColLabels all take only the
// receiver (wx_grid.f90:787, wxgrid_gen.jl:315, wxgrid_gen.lua:260, grid_gen.go:290,
// src/grid.rs:398, wxGrid_gen.ts:299).
static void GenFfiGridNoArgCall(Code& code, std::string_view method, std::string_view julia_method)
{
    const std::string receiver(FfiLocalName(code.node(), code.get_language()));
    if (code.is_fortran())
    {
        code.Str("call wx_grid_").Str(ConvertToSnakeCase(method)).Str("(").Str(receiver).Str(")");
    }
    else if (code.is_julia())
    {
        code.Str(julia_method).Str("(").Str(receiver).Str(")");
    }
    else if (code.is_luajit())
    {
        code.Str(receiver).Str(":").Str(method).Str("()");
    }
    else if (code.is_rust())
    {
        code.Str(receiver)
            .Str(".")
            .Str(ConvertToSnakeCase(method))
            .Str("()")
            .Str(code.get_traits().stmt_end);
    }
    else
    {
        // Go and TypeScript: receiver.Method()
        code.Str(receiver).Str(".").Str(method).Str("()").Str(code.get_traits().stmt_end);
    }
}

static void GenFfiGridSettings(Code& code)
{
    const Node* node = code.node();
    bool has_statement = false;
    const auto begin_statement = [&]()
    {
        if (has_statement)
        {
            code.Eol(eol_if_needed);
        }
        has_statement = true;
    };

    // CreateGrid(rows, cols, selmode) -- the wrapper declares the selection mode as a required
    // third argument (grid_gen.go:512, wx_grid.f90:1108).
    begin_statement();
    const std::string selmode_constant =
        GridConstant(code, node->as_string(prop_selection_mode), "wxGridSelectCells");
    GenFfiCall(code, { "wxGrid", "CreateGrid", "create_grid!" },
               [&](Code& call)
               {
                   call.as_string(prop_rows).Comma().as_string(prop_cols).Comma().Str(
                       selmode_constant);
               });

    // EnableEditing's dummy is integer(c_int) in Go and Fortran (grid_gen.go:598,
    // wx_grid.f90:1255) but bool elsewhere.
    if (code.IsFalse(prop_editing))
    {
        begin_statement();
        const std::string edit_argument = GridSizeFlagArgument(code, false);
        GenFfiCall(code, { "wxGrid", "EnableEditing", "enable_editing!" },
                   [&](Code& call)
                   {
                       call.Str(edit_argument);
                   });
    }

    if (code.IsFalse(prop_grid_lines))
    {
        begin_statement();
        GenFfiCall(code, { "wxGrid", "EnableGridLines", "enable_grid_lines!" },
                   [&](Code& call)
                   {
                       call.False();
                   });
    }

    begin_statement();
    GenFfiCall(code, { "wxGrid", "EnableDragGridSize", "enable_drag_grid_size!" },
               [&](Code& call)
               {
                   call.TrueFalseIf(prop_drag_grid_size);
               });

    begin_statement();
    GenFfiCall(code, { "wxGrid", "SetMargins", "set_margins!" },
               [&](Code& call)
               {
                   call.itoa(prop_margin_width, prop_margin_height);
               });

    if (code.IntValue(prop_selection_mode) != 0)
    {
        begin_statement();
        GenFfiCall(code, { "wxGrid", "SetSelectionMode", "set_selection_mode!" },
                   [&](Code& call)
                   {
                       call.Str(selmode_constant);
                   });
    }

    if (code.IsTrue(prop_native_col_header))
    {
        // UseNativeColHeader returns logical in Fortran (wx_grid.f90:2238).
        begin_statement();
        GenFfiCall(code,
                   { "wxGrid", "UseNativeColHeader", "use_native_col_header", "",
                     FfiFortranResult::logical },
                   [&](Code& call)
                   {
                       call.True();
                   });
    }
    else if (code.IsTrue(prop_native_col_labels))
    {
        begin_statement();
        GenFfiCall(code, { "wxGrid", "SetUseNativeColLabels", "set_use_native_col_labels!" },
                   [&](Code& call)
                   {
                       call.True();
                   });
    }

    if (code.HasValue(prop_label_font))
    {
        begin_statement();
        code.GenFont(prop_label_font, "SetLabelFont(");
    }

    if (code.HasValue(prop_cell_font))
    {
        begin_statement();
        code.GenFont(prop_cell_font, "SetDefaultCellFont(");
    }

    // The two alignment pairs are wx flag values, so they go through the constant spelling rather
    // than the bare property text (Rust needs constants::ALIGN_LEFT()).
    begin_statement();
    const std::string cell_horiz =
        GridConstant(code, node->as_string(prop_cell_horiz_alignment), "wxALIGN_LEFT");
    const std::string cell_vert =
        GridConstant(code, node->as_string(prop_cell_vert_alignment), "wxALIGN_TOP");
    GenFfiCall(code, { "wxGrid", "SetDefaultCellAlignment", "set_default_cell_alignment!" },
               [&](Code& call)
               {
                   call.Str(cell_horiz).Comma().Str(cell_vert);
               });

    if (code.IntValue(prop_default_col_size) > 0)
    {
        begin_statement();
        const std::string resize_argument = GridSizeFlagArgument(code, false);
        GenFfiCall(code, { "wxGrid", "SetDefaultColSize", "set_default_col_size!" },
                   [&](Code& call)
                   {
                       call.as_string(prop_default_col_size).Comma().Str(resize_argument);
                   });
    }
    else if (code.IsTrue(prop_autosize_cols))
    {
        begin_statement();
        const std::string set_as_min = GridSizeFlagArgument(code, false);
        GenFfiCall(code, { "wxGrid", "AutoSizeColumns", "auto_size_columns!" },
                   [&](Code& call)
                   {
                       call.Str(set_as_min);
                   });
    }

    if (code.IsTrue(prop_drag_col_move))
    {
        // EnableDragColMove returns logical in Fortran (wx_grid.f90:2271).
        begin_statement();
        GenFfiCall(code,
                   { "wxGrid", "EnableDragColMove", "enable_drag_col_move", "",
                     FfiFortranResult::logical },
                   [&](Code& call)
                   {
                       call.True();
                   });
    }

    if (code.IsFalse(prop_drag_col_size))
    {
        begin_statement();
        GenFfiCall(code, { "wxGrid", "EnableDragColSize", "enable_drag_col_size!" },
                   [&](Code& call)
                   {
                       call.False();
                   });
    }

    begin_statement();
    const std::string col_horiz =
        GridConstant(code, node->as_string(prop_col_label_horiz_alignment), "wxALIGN_CENTER");
    const std::string col_vert =
        GridConstant(code, node->as_string(prop_col_label_vert_alignment), "wxALIGN_CENTER");
    GenFfiCall(code, { "wxGrid", "SetColLabelAlignment", "set_col_label_alignment!" },
               [&](Code& call)
               {
                   call.Str(col_horiz).Comma().Str(col_vert);
               });

    if (code.IntValue(prop_col_label_size) == -1)
    {
        begin_statement();
        const std::string autosize = GridAutoSizeConstant(code);
        GenFfiCall(code, { "wxGrid", "SetColLabelSize", "set_col_label_size!" },
                   [&](Code& call)
                   {
                       call.Str(autosize);
                   });
    }
    else if (code.IntValue(prop_col_label_size) == 0)
    {
        begin_statement();
        GenFfiGridNoArgCall(code, "HideColLabels", "hide_col_labels!");
    }
    else
    {
        begin_statement();
        GenFfiCall(code, { "wxGrid", "SetColLabelSize", "set_col_label_size!" },
                   [&](Code& call)
                   {
                       call.as_string(prop_col_label_size);
                   });
    }

    if (code.HasValue(prop_column_sizes))
    {
        int index = 0;
        for (const auto& column_size: node->as_ArrayString(prop_column_sizes))
        {
            begin_statement();
            GenFfiCall(code, { "wxGrid", "SetColSize", "set_col_size!" },
                       [&](Code& call)
                       {
                           call.itoa(index).Comma().Str(column_size);
                       });
            ++index;
        }
    }

    if (code.HasValue(prop_col_label_values))
    {
        int index = 0;
        for (const auto& label: node->as_ArrayString(prop_col_label_values))
        {
            begin_statement();
            GenFfiCall(code, { "wxGrid", "SetColLabelValue", "set_col_label_value!" },
                       [&](Code& call)
                       {
                           call.itoa(index).Comma().QuotedString(label);
                       });
            ++index;
        }
    }

    if (code.IntValue(prop_default_row_size) > 0)
    {
        begin_statement();
        const std::string resize_argument = GridSizeFlagArgument(code, false);
        GenFfiCall(code, { "wxGrid", "SetDefaultRowSize", "set_default_row_size!" },
                   [&](Code& call)
                   {
                       call.as_string(prop_default_row_size).Comma().Str(resize_argument);
                   });
    }
    else if (code.IsTrue(prop_autosize_rows))
    {
        begin_statement();
        const std::string set_as_min = GridSizeFlagArgument(code, false);
        GenFfiCall(code, { "wxGrid", "AutoSizeRows", "auto_size_rows!" },
                   [&](Code& call)
                   {
                       call.Str(set_as_min);
                   });
    }

    if (code.IsFalse(prop_drag_row_size))
    {
        begin_statement();
        GenFfiCall(code, { "wxGrid", "EnableDragRowSize", "enable_drag_row_size!" },
                   [&](Code& call)
                   {
                       call.False();
                   });
    }

    begin_statement();
    const std::string row_horiz =
        GridConstant(code, node->as_string(prop_row_label_horiz_alignment), "wxALIGN_CENTER");
    const std::string row_vert =
        GridConstant(code, node->as_string(prop_row_label_vert_alignment), "wxALIGN_CENTER");
    GenFfiCall(code, { "wxGrid", "SetRowLabelAlignment", "set_row_label_alignment!" },
               [&](Code& call)
               {
                   call.Str(row_horiz).Comma().Str(row_vert);
               });

    if (code.IntValue(prop_row_label_size) == -1)
    {
        begin_statement();
        const std::string autosize = GridAutoSizeConstant(code);
        GenFfiCall(code, { "wxGrid", "SetRowLabelSize", "set_row_label_size!" },
                   [&](Code& call)
                   {
                       call.Str(autosize);
                   });
    }
    else if (code.IntValue(prop_row_label_size) == 0)
    {
        begin_statement();
        GenFfiGridNoArgCall(code, "HideRowLabels", "hide_row_labels!");
    }
    else
    {
        begin_statement();
        GenFfiCall(code, { "wxGrid", "SetRowLabelSize", "set_row_label_size!" },
                   [&](Code& call)
                   {
                       call.as_string(prop_row_label_size);
                   });
    }

    if (code.HasValue(prop_row_sizes))
    {
        int index = 0;
        for (const auto& row_size: node->as_ArrayString(prop_row_sizes))
        {
            begin_statement();
            GenFfiCall(code, { "wxGrid", "SetRowSize", "set_row_size!" },
                       [&](Code& call)
                       {
                           call.itoa(index).Comma().Str(row_size);
                       });
            ++index;
        }
    }

    if (code.HasValue(prop_row_label_values))
    {
        int index = 0;
        for (const auto& label: node->as_ArrayString(prop_row_label_values))
        {
            begin_statement();
            GenFfiCall(code, { "wxGrid", "SetRowLabelValue", "set_row_label_value!" },
                       [&](Code& call)
                       {
                           call.itoa(index).Comma().QuotedString(label);
                       });
            ++index;
        }
    }
}

bool GridGenerator::ConstructionCode(Code& code)
{
    // wxGrid constructs through the plain-window factory shape every lane declares:
    // wx_grid_create (wx_grid.f90:1095), wxGrid (wxgrid_gen.jl:3), wx_classes.wxGrid.Create
    // (wxgrid_gen.lua:22), wx.NewGrid (grid_gen.go:502), Grid::new_full (src/grid.rs:629) and
    // createWxGrid (wxGrid_gen.ts:1417). The C++ emitter always passes wxWANTS_CHARS, so it is the
    // factory's default style here too.
    if (code.is_ffi())
    {
        // wxGrid declares no `style` bitlist of its own (src/xml/data_ctrls.xml:308), so the C++
        // emitter's unconditional wxWANTS_CHARS is the factory's default style too.
        GenFfiWindowCtor(code, "wxGrid", FfiCtorKind::plain_window, "wxWANTS_CHARS");
        return true;
    }

    code.AddAuto().NodeName().CreateClass().ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags(code::allow_scaling, false, "wxWANTS_CHARS");

    return true;
}

bool GridGenerator::SettingsCode(Code& code)
{
    if (code.is_ffi())
    {
        GenFfiGridSettings(code);
        return true;
    }

    code.OpenBrace()
        .NodeName()
        .Function("CreateGrid(")
        .as_string(prop_rows)
        .Comma()
        .as_string(prop_cols)
        .EndFunction();

    if (code.IsFalse(prop_editing))
    {
        code.Eol().NodeName().Function("EnableEditing(").False().EndFunction();
    }
    if (code.IsFalse(prop_grid_lines))
    {
        code.Eol().NodeName().Function("EnableGridLines(").False().EndFunction();
    }
    if (code.HasValue(prop_grid_line_color))
    {
        code.Eol()
            .NodeName()
            .Function("SetGridLineColour(")
            .ColourCode(prop_grid_line_color)
            .EndFunction();
    }

    code.Eol()
        .NodeName()
        .Function("EnableDragGridSize(")
        .TrueFalseIf(prop_drag_grid_size)
        .EndFunction();
    code.Eol()
        .NodeName()
        .Function("SetMargins(")
        .itoa(prop_margin_width, prop_margin_height)
        .EndFunction();

    if (!code.is_PropValue(prop_cell_fit, "overflow"))
    {
        if (code.is_PropValue(prop_cell_fit, "clip"))
        {
            code.Eol().NodeName().Function("SetDefaultCellFitMode(");
            code.Add("wxGridFitMode").ClassMethod("Clip()").EndFunction();
        }
        else if (code.is_PropValue(prop_cell_fit, "ellipsize"))
        {
            code.Eol().NodeName().Function("SetDefaultCellFitMode(");
            code.Add("wxGridFitMode").ClassMethod("Ellipsize()").EndFunction();
        }
    }

    if (code.IntValue(prop_selection_mode) != 0)
    {
        code.Eol().NodeName().Function("SetSelectionMode(");
        code.Add("wxGrid").ClassMethod(code.view(prop_selection_mode)).EndFunction();
    }

    // Label category

    if (code.IsTrue(prop_native_col_header))
    {
        code.Eol().NodeName().Function("UseNativeColHeader(").EndFunction();
    }
    else if (code.IsTrue(prop_native_col_labels))
    {
        code.Eol().NodeName().Function("SetUseNativeColLabels(").EndFunction();
    }

    if (code.HasValue(prop_label_bg))
    {
        code.Eol()
            .NodeName()
            .Function("SetLabelBackgroundColour(")
            .ColourCode(prop_label_bg)
            .EndFunction();
    }

    // TODO: [KeyWorks - 02-27-2021] GenerateFontCode() was removed because it was obsolete and
    // broken. It needs to be replaced, but it should be part of an entire wxGrid overhaul.

    if (code.HasValue(prop_label_font))
    {
        code.GenFont(prop_label_font, "SetLabelFont(");
    }
    if (code.HasValue(prop_label_text))
    {
        code.Eol()
            .NodeName()
            .Function("SetLabelTextColour(")
            .ColourCode(prop_label_text)
            .EndFunction();
    }

    // Cell category

    if (code.HasValue(prop_cell_bg))
    {
        code.Eol()
            .NodeName()
            .Function("SetDefaultCellBackgroundColour(")
            .ColourCode(prop_cell_bg)
            .EndFunction();
    }
    if (code.HasValue(prop_cell_text))
    {
        code.Eol()
            .NodeName()
            .Function("SetDefaultCellTextColour(")
            .ColourCode(prop_cell_text)
            .EndFunction();
    }

    if (code.HasValue(prop_cell_font))
    {
        code.GenFont(prop_label_font, "SetDefaultCellFont");
    }

    code.Eol().NodeName().Function("SetDefaultCellAlignment(");
    code.itoa(prop_cell_horiz_alignment, prop_cell_vert_alignment).EndFunction();

    // Columns category

    if (code.IntValue(prop_default_col_size) > 0)
    {
        code.Eol()
            .NodeName()
            .Function("SetDefaultColSize(")
            .as_string(prop_default_col_size)
            .EndFunction();
    }
    else if (code.IsTrue(prop_autosize_cols))
    {
        code.Eol().NodeName().Function("AutoSizeColumns(").EndFunction();
    }

    if (code.IsTrue(prop_drag_col_move))
    {
        code.Eol().NodeName().Function("EnableDragColMove(").True().EndFunction();
    }

    if (code.IsFalse(prop_drag_col_size))
    {
        code.Eol().NodeName().Function("EnableDragColSize(").False().EndFunction();
    }

    code.Eol().NodeName().Function("SetColLabelAlignment(");
    code.itoa(prop_col_label_horiz_alignment, prop_col_label_vert_alignment).EndFunction();

    if (code.IntValue(prop_col_label_size) == -1)
    {
        code.Eol().NodeName().Function("SetColLabelSize(").Add("wxGRID_AUTOSIZE").EndFunction();
    }
    else if (code.IntValue(prop_col_label_size) == 0)
    {
        code.Eol().NodeName().Function("HideColLabels(").EndFunction();
    }
    else
    {
        code.Eol()
            .NodeName()
            .Function("SetColLabelSize(")
            .as_string(prop_col_label_size)
            .EndFunction();
    }

    if (code.HasValue(prop_column_sizes))
    {
        int index = 0;
        for (auto& iter: code.node()->as_ArrayString(prop_column_sizes))
        {
            code.Eol().NodeName().Function("SetColSize(").itoa(index++);
            code.Comma().Str(iter).EndFunction();
        }
    }

    if (code.HasValue(prop_col_label_values))
    {
        int index = 0;
        for (auto& iter: code.node()->as_ArrayString(prop_col_label_values))
        {
            code.Eol().NodeName().Function("SetColLabelValue(").itoa(index++);
            code.Comma().QuotedString(iter).EndFunction();
        }
    }

    // Rows category

    code.Str("\n\n");  // Force a break between column and row settings

    if (code.IntValue(prop_default_row_size) > 0)
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetDefaultRowSize(")
            .as_string(prop_default_row_size)
            .EndFunction();
    }
    else if (code.IsTrue(prop_autosize_rows))
    {
        code.Eol(eol_if_needed).NodeName().Function("AutoSizeRows(").EndFunction();
    }

    if (code.IsFalse(prop_drag_row_size))
    {
        code.Eol(eol_if_needed).NodeName().Function("EnableDragRowSize(").False().EndFunction();
    }

    code.Eol(eol_if_needed).NodeName().Function("SetRowLabelAlignment(");
    ;
    code.itoa(prop_row_label_horiz_alignment, prop_row_label_vert_alignment).EndFunction();

    if (code.IntValue(prop_row_label_size) == -1)
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetRowLabelSize(")
            .Add("wxGRID_AUTOSIZE")
            .EndFunction();
    }
    else if (code.IntValue(prop_row_label_size) == 0)
    {
        code.Eol(eol_if_needed).NodeName().Function("HideRowLabels(").EndFunction();
    }
    else
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetRowLabelSize(")
            .as_string(prop_row_label_size)
            .EndFunction();
    }

    if (code.HasValue(prop_row_sizes))
    {
        int index = 0;
        for (auto& iter: code.node()->as_ArrayString(prop_row_sizes))
        {
            code.Eol().NodeName().Function("SetRowSize(").itoa(index++);
            code.Comma().Str(iter).EndFunction();
        }
    }

    if (code.HasValue(prop_row_label_values))
    {
        int index = 0;
        for (auto& iter: code.node()->as_ArrayString(prop_row_label_values))
        {
            code.Eol().NodeName().Function("SetRowLabelValue(").itoa(index++);
            code.Comma().QuotedString(iter).EndFunction();
        }
    }

    code.CloseBrace();

    return true;
}

int GridGenerator::GetRequiredVersion(Node* node)
{
    // Code generation was invalid in minRequiredVer, so a newer version is required if this
    // property is set.
    if (node->as_int(prop_selection_mode) != 0)
    {
        return std::max(minRequiredVer + 1, BaseGenerator::GetRequiredVersion(node));
    }
    // There was no code generation for a non-default setting in minRequiredVer
    if (node->as_int(prop_row_label_size) != -1)
    {
        return std::max(minRequiredVer + 1, BaseGenerator::GetRequiredVersion(node));
    }
    return BaseGenerator::GetRequiredVersion(node);
}

bool GridGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/grid.h>", set_src, set_hdr);

    return true;
}

// ../../wxSnapShot/src/xrc/xh_wizrd.cpp
// ../../../wxWidgets/src/xrc/xh_wizrd.cpp

int GridGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxGrid");

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        ADD_ITEM_COMMENT(" XRC doesn't support any properties for wxGrid. ")
        GenXrcComments(node, item);
    }

    return result;
}

void GridGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxGridXmlHandler");
}

bool GridGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                               GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/grid'");
        return true;
    }
    return false;
}
