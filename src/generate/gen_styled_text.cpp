/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxStyledText (scintilla) generate
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

// See https://docs.wxwidgets.org/trunk/classwx_styled_text_ctrl.html for wxWidgets documentation
// See https://www.scintilla.org/ScintillaDoc.html for Scintilla documentation

#include <wx/propgrid/manager.h>   // wxPropertyGridManager
#include <wx/propgrid/propgrid.h>  // wxPropertyGrid
#include <wx/sizer.h>              // provide wxSizer class for layout
#include <wx/stc/stc.h>            // A wxWidgets implementation of Scintilla.

#include <array>

#include "gen_styled_text.h"

#include "ffi_names.h"      // Get<Lang>ParentRef / Get<Lang>IdExpression
#include "gen_common.h"     // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"  // Common XRC generating functions
#include "node.h"           // Node class
#include "utils.h"          // Utility functions that work with properties

#include "wxue_namespace/wxue_string.h"  // wxue::string

// Call g_NodeCreator->get_ConstantAsInt("wx_define") to get the #defined integer value -- see
// node_creator.h

// To get the constant, prefix the name with "wxSTC_LEX_"
std::map<std::string, int> g_stc_lexers = {

    { "A68K", 100 },
    { "ABAQUS", 84 },
    { "ADA", 20 },
    { "APDL", 61 },
    { "AS", 113 },
    { "ASCIIDOC", 134 },
    { "ASM", 34 },
    { "ASN1", 63 },
    { "ASYMPTOTE", 85 },
    { "AU3", 60 },
    { "AVE", 19 },
    { "AVS", 104 },
    { "BAAN", 31 },
    { "BASH", 62 },
    { "BATCH", 12 },
    { "BIBTEX", 116 },
    { "BLITZBASIC", 66 },
    { "BULLANT", 27 },
    { "CAML", 65 },
    { "CIL", 127 },
    { "CLW", 45 },
    { "CLWNOCASE", 46 },
    { "CMAKE", 80 },
    { "COBOL", 92 },
    { "COFFEESCRIPT", 102 },
    { "CONF", 17 },
    { "CPP", 3 },
    { "CPPNOCASE", 35 },
    { "CSOUND", 74 },
    { "CSS", 38 },
    { "D", 79 },
    { "DART", 138 },
    { "DATAFLEX", 129 },
    { "DIFF", 16 },
    { "DMAP", 112 },
    { "DMIS", 114 },
    { "ECL", 105 },
    { "EDIFACT", 121 },
    { "EIFFEL", 23 },
    { "EIFFELKW", 24 },
    { "ERLANG", 53 },
    { "ERRORLIST", 10 },
    { "ESCRIPT", 41 },
    { "F77", 37 },
    { "FLAGSHIP", 73 },
    { "FORTH", 52 },
    { "FORTRAN", 36 },
    { "FREEBASIC", 75 },
    { "FSHARP", 132 },
    { "GAP", 81 },
    { "GDSCRIPT", 135 },
    { "GUI4CLI", 58 },
    { "HASKELL", 68 },
    { "HOLLYWOOD", 130 },
    { "HTML", 4 },
    { "IHEX", 118 },
    { "INDENT", 122 },
    { "INNOSETUP", 76 },
    { "JSON", 120 },
    { "JULIA", 133 },
    { "KIX", 57 },
    { "KVIRC", 110 },
    { "LATEX", 14 },
    { "LISP", 21 },
    { "LITERATEHASKELL", 108 },
    { "LOT", 47 },
    { "LOUT", 40 },
    { "LUA", 15 },
    { "MAGIK", 87 },
    { "MAKEFILE", 11 },
    { "MARKDOWN", 98 },
    { "MATLAB", 32 },
    { "MAXIMA", 123 },
    { "METAPOST", 50 },
    { "MMIXAL", 44 },
    { "MODULA", 101 },
    { "MSSQL", 55 },
    { "MYSQL", 89 },
    { "NIM", 126 },
    { "NIMROD", 96 },
    { "NIX", 140 },
    { "NNCRONTAB", 26 },
    { "NSIS", 43 },
    { "OCTAVE", 54 },
    { "OPAL", 77 },
    { "OSCRIPT", 106 },
    { "PASCAL", 18 },
    { "PERL", 6 },
    { "PHPSCRIPT", 69 },
    { "PLM", 82 },
    { "PO", 90 },
    { "POV", 39 },
    { "POWERBASIC", 51 },
    { "POWERPRO", 95 },
    { "POWERSHELL", 88 },
    { "PROGRESS", 83 },
    { "PROPERTIES", 9 },
    { "PS", 42 },
    { "PUREBASIC", 67 },
    { "PYTHON", 2 },
    { "R", 86 },
    { "RAKU", 131 },
    { "REBOL", 71 },
    { "REGISTRY", 115 },
    { "RUBY", 22 },
    { "RUST", 111 },
    { "SAS", 125 },
    { "SCRIPTOL", 33 },
    { "SINEX", 141 },
    { "SMALLTALK", 72 },
    { "SML", 97 },
    { "SORCUS", 94 },
    { "SPECMAN", 59 },
    { "SPICE", 78 },
    { "SQL", 7 },
    { "SREC", 117 },
    { "STATA", 124 },
    { "STTXT", 109 },
    { "TACL", 93 },
    { "TADS3", 70 },
    { "TAL", 91 },
    { "TCL", 25 },
    { "TCMD", 103 },
    { "TEHEX", 119 },
    { "TEX", 49 },
    { "TOML", 136 },
    { "TROFF", 137 },
    { "TXT2TAGS", 99 },
    { "VB", 8 },
    { "VBSCRIPT", 28 },
    { "VERILOG", 56 },
    { "VHDL", 64 },
    { "VISUALPROLOG", 107 },
    { "X12", 128 },
    { "XCODE", 13 },
    { "XML", 5 },
    { "YAML", 48 },
    { "ZIG", 139 }

};

// clang-format off

constexpr const char* txt_styled_sample = R"===(
// Sample text so that you can view effects of various settings

inline wxImage wxueImage(const unsigned char* long_parameter_name,size_t another_long_parameter_size_data)
{
    wxMemoryInputStream strm(another_long_parameter_size_data,size_data);
    {
        wxImage image;
        image.LoadFile(strm);
        return image;
    }
};
)===";

// clang-format on

wxObject* StyledTextGenerator::CreateMockup(Node* node, wxObject* parent)
{
    auto* scintilla = new wxStyledTextCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                           DlgPoint(node, prop_pos), DlgSize(node, prop_size),
                                           GetStyleInt(node), node->as_wxString(prop_var_name));

    // By default, scintilla sets this margin width to 16. We want to shut off all margins unless
    // the user specifically requests one.
    scintilla->SetMarginWidth(1, 0);

    if (node->HasValue(prop_stc_lexer) && node->as_string(prop_stc_lexer) != "NULL")
    {
        if (auto it = g_stc_lexers.find(node->as_string(prop_stc_lexer)); it != g_stc_lexers.end())
        {
            scintilla->SetLexer(it->second);
        }
    }

    //////////// Wrap category settings ////////////

    if (!node->as_string(prop_stc_wrap_mode).is_sameas("no wrapping"))
    {
        scintilla->SetWrapMode(node->as_mockup(prop_stc_wrap_mode, "stc_"));
    }
    if (node->HasValue(prop_stc_wrap_visual_flag))
    {
        scintilla->SetWrapVisualFlags(node->as_mockup(prop_stc_wrap_visual_flag, "stc_"));
    }
    if (node->HasValue(prop_stc_wrap_visual_location))
    {
        scintilla->SetWrapVisualFlagsLocation(
            node->as_mockup(prop_stc_wrap_visual_location, "stc_"));
    }
    if (!node->as_string(prop_stc_wrap_indent_mode).is_sameas("fixed"))
    {
        scintilla->SetWrapIndentMode(node->as_mockup(prop_stc_wrap_indent_mode, "stc_"));
    }
    if (node->HasValue(prop_stc_wrap_start_indent))
    {
        scintilla->SetWrapStartIndent(node->as_int(prop_stc_wrap_start_indent));
    }

    //////////// Margin category settings ////////////

    if (!node->as_bool(prop_stc_select_wrapped_line))
    {
        scintilla->SetMarginOptions(wxSTC_MARGINOPTION_SUBLINESELECT);
    }

    if (node->as_string(prop_line_margin) != "none")
    {
        const int margin = node->as_string(prop_line_margin).atoi();

        scintilla->SetMarginType(margin, wxSTC_MARGIN_NUMBER);

        int width = node->as_string(prop_line_digits).atoi();
        wxString numbers("_");
        while (width > 0)
        {
            numbers << '9';
            --width;
        }
        width = scintilla->TextWidth(wxSTC_STYLE_LINENUMBER, numbers);
        scintilla->SetMarginWidth(margin, width);
    }

    if (node->as_string(prop_fold_margin) != "none" && node->as_int(prop_fold_width))
    {
        const int margin = node->as_string(prop_fold_margin).atoi();

        scintilla->SetProperty("fold", "1");

        if (node->as_string(prop_fold_marker_style) == "arrow" ||
            node->as_string(prop_fold_marker_style) == "plus/minus")
        {
            int symbol_folder {};
            int symbol_open {};

            if (node->as_string(prop_fold_marker_style) == "plus/minus")
            {
                symbol_folder = wxSTC_MARK_PLUS;
                symbol_open = wxSTC_MARK_MINUS;
            }
            else
            {
                symbol_folder = wxSTC_MARK_ARROW;
                symbol_open = wxSTC_MARK_ARROWDOWN;
            }

            scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDER, symbol_folder);
            scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEROPEN, symbol_open);
            scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEROPENMID, symbol_open);
            scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEREND, symbol_folder);

            scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERMIDTAIL, wxSTC_MARK_BACKGROUND);
            scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERSUB, wxSTC_MARK_BACKGROUND);
            scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERTAIL, wxSTC_MARK_BACKGROUND);

            if (node->HasValue(prop_fold_marker_colour))
            {
                scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDER,
                                               node->as_wxColour(prop_fold_marker_colour));
                scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDEROPEN,
                                               node->as_wxColour(prop_fold_marker_colour));
                scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDEROPENMID,
                                               node->as_wxColour(prop_fold_marker_colour));
                scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDEREND,
                                               node->as_wxColour(prop_fold_marker_colour));
            }
        }
        else if (node->as_string(prop_fold_marker_style) == "circle tree" ||
                 node->as_string(prop_fold_marker_style) == "box tree")
        {
            // Not sure if this is a bug or by design, but the symbols for circle tree and box tree
            // are drawn with the background color -- which is the exact opposite of the arrow and
            // plus/minus symbols. Note that the joining lines won't show up at all unless we set
            // their background to the default style foreground color.

            const wxColour clr_foreground = scintilla->StyleGetForeground(wxSTC_STYLE_DEFAULT);
            scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDER, clr_foreground);
            scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDEROPEN, clr_foreground);
            scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDEROPENMID, clr_foreground);
            scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDEREND, clr_foreground);

            scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDERMIDTAIL, clr_foreground);
            scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDERSUB, clr_foreground);
            scintilla->MarkerSetBackground(wxSTC_MARKNUM_FOLDERTAIL, clr_foreground);

            const wxColour clr_background = node->HasValue(prop_fold_marker_colour) ?
                                                node->as_wxColour(prop_fold_marker_colour) :
                                                scintilla->StyleGetBackground(wxSTC_STYLE_DEFAULT);
            scintilla->MarkerSetForeground(wxSTC_MARKNUM_FOLDER, clr_background);
            scintilla->MarkerSetForeground(wxSTC_MARKNUM_FOLDEROPEN, clr_background);
            scintilla->MarkerSetForeground(wxSTC_MARKNUM_FOLDEROPENMID, clr_background);
            scintilla->MarkerSetForeground(wxSTC_MARKNUM_FOLDEREND, clr_background);

            if (node->as_string(prop_fold_marker_style) == "circle tree")
            {
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDER, wxSTC_MARK_CIRCLEPLUS);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEROPEN, wxSTC_MARK_CIRCLEMINUS);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEROPENMID,
                                        wxSTC_MARK_CIRCLEMINUSCONNECTED);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEREND, wxSTC_MARK_CIRCLEPLUSCONNECTED);

                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERMIDTAIL, wxSTC_MARK_TCORNERCURVE);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERSUB, wxSTC_MARK_VLINE);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERTAIL, wxSTC_MARK_LCORNERCURVE);
            }
            else
            {
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDER, wxSTC_MARK_BOXMINUS);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEROPEN, wxSTC_MARK_BOXPLUS);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEROPENMID, wxSTC_MARK_BOXMINUSCONNECTED);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDEREND, wxSTC_MARK_BOXPLUSCONNECTED);

                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERMIDTAIL, wxSTC_MARK_TCORNER);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERSUB, wxSTC_MARK_VLINE);
                scintilla->MarkerDefine(wxSTC_MARKNUM_FOLDERTAIL, wxSTC_MARK_LCORNER);
            }
        }

        scintilla->SetMarginWidth(margin, node->as_int(prop_fold_width));
        scintilla->SetMarginType(margin, wxSTC_MARGIN_SYMBOL);
        scintilla->SetMarginMask(margin, wxSTC_MASK_FOLDERS);
        scintilla->SetMarginSensitive(margin, true);
        if (node->HasValue(prop_automatic_folding))
        {
            scintilla->SetAutomaticFold(node->as_mockup(prop_automatic_folding, "stc_"));
        }
        if (node->HasValue(prop_fold_flags))
        {
            scintilla->SetFoldFlags(node->as_mockup(prop_fold_flags, "stc_"));
        }
    }

    if (node->as_string(prop_symbol_margin) != "none")
    {
        const int margin = node->as_string(prop_symbol_margin).atoi();

        scintilla->SetMarginWidth(margin, 16);
        scintilla->SetMarginType(margin, wxSTC_MARGIN_SYMBOL);
        scintilla->SetMarginMask(margin, ~wxSTC_MASK_FOLDERS);
        scintilla->SetMarginSensitive(margin, node->as_bool(prop_symbol_mouse_sensitive));
    }
    if (node->as_string(prop_separator_margin) != "none")
    {
        const int margin = node->as_string(prop_separator_margin).atoi();

        scintilla->SetMarginWidth(margin, 1);
        scintilla->SetMarginType(margin, wxSTC_MARGIN_FORE);
    }

    if (node->as_string(prop_custom_margin) != "none")
    {
        const int margin = node->as_string(prop_custom_margin).atoi();
        scintilla->SetMarginWidth(margin, node->as_int(prop_custom_width));

        scintilla->SetMarginType(margin, node->as_mockup(prop_custom_type, "stc_"));

        if (node->as_string(prop_custom_type) == "colour" && node->HasValue(prop_custom_colour))
        {
            scintilla->SetMarginBackground(margin, node->as_wxColour(prop_custom_colour));
        }

        if (node->as_string(prop_custom_type) == "symbol" ||
            node->as_string(prop_custom_type) == "number")
        {
            scintilla->SetMarginMask(margin, node->as_bool(prop_custom_mask_folders) ?
                                                 wxSTC_MASK_FOLDERS :
                                                 ~wxSTC_MASK_FOLDERS);
        }
        scintilla->SetMarginSensitive(margin, node->as_bool(prop_custom_mouse_sensitive));
    }

    //////////// Selection category settings ////////////

    scintilla->SetMouseSelectionRectangularSwitch(node->as_bool(prop_allow_mouse_rectangle));
    scintilla->SetMultipleSelection(node->as_bool(prop_multiple_selections));
    scintilla->SetMultiPaste(node->as_bool(prop_paste_multiple) ? wxSTC_MULTIPASTE_EACH :
                                                                  wxSTC_MULTIPASTE_ONCE);
    scintilla->SetAdditionalCaretsVisible(node->as_bool(prop_additional_carets_visible));
    scintilla->SetAdditionalCaretsBlink(node->as_bool(prop_additional_carets_blink));
    scintilla->SetAdditionalSelectionTyping(node->as_bool(prop_multiple_selection_typing));

    //////////// Tabs and Indentation settings ////////////

    if (node->HasValue(prop_indentation_guides))
    {
        scintilla->SetIndentationGuides(node->as_mockup(prop_indentation_guides, "stc_"));
    }
    scintilla->SetIndent(node->as_int(prop_stc_indentation_size));
    scintilla->SetUseTabs((node->as_int(prop_use_tabs)));
    scintilla->SetTabWidth(node->as_int(prop_tab_width));
    scintilla->SetTabIndents((node->as_int(prop_tab_indents)));
    scintilla->SetBackSpaceUnIndents((node->as_int(prop_backspace_unindents)));

    //////////// General settings ////////////

    if (node->as_int(prop_stc_left_margin_width) == 5)
    {
        scintilla->SetMarginLeft(wxSizerFlags::GetDefaultBorder());
    }
    else
    {
        scintilla->SetMarginLeft(node->as_int(prop_stc_left_margin_width));
    }

    if (node->as_int(prop_stc_right_margin_width) == 5)
    {
        scintilla->SetMarginRight(wxSizerFlags::GetDefaultBorder());
    }
    else
    {
        scintilla->SetMarginRight(node->as_int(prop_stc_right_margin_width));
    }

    if (node->HasValue(prop_eol_mode))
    {
        scintilla->SetEOLMode(node->as_mockup(prop_eol_mode, "stc_"));
    }

    scintilla->SetViewEOL(node->as_bool(prop_view_eol));
    if (!node->is_PropValue(prop_view_whitespace, "invisible"))
    {
        scintilla->SetViewWhiteSpace(node->as_mockup(prop_view_whitespace, "stc_"));
    }
    if (node->as_bool(prop_view_tab_strikeout))
    {
        scintilla->SetTabDrawMode(wxSTC_TD_STRIKEOUT);
    }

    if (node->HasValue(prop_font))
    {
        scintilla->StyleSetFont(wxSTC_STYLE_DEFAULT, node->as_wxFont(prop_font));
    }

    // Now that all settings have been called, add some sample text.

    wxue::string sample(txt_styled_sample);
    if (node->as_string(prop_stc_lexer) == "CPP")
    {
        scintilla->StyleSetForeground(wxSTC_C_COMMENTLINE, wxColour(0, 128, 0));
    }
    else if (node->as_string(prop_stc_lexer) == "Rust")
    {
        scintilla->StyleSetForeground(wxSTC_HPHP_COMMENT, wxColour(0, 128, 0));
    }
    else if (node->as_string(prop_stc_lexer) == "PYTHON" ||
             node->as_string(prop_stc_lexer) == "CMAKE")
    {
        std::ignore = sample.Replace("//", "#");
        scintilla->StyleSetForeground(wxSTC_P_COMMENTLINE, wxColour(0, 128, 0));
    }
    else if (node->as_string(prop_stc_lexer) == "RUBY")
    {
        std::ignore = sample.Replace("//", "#");
        scintilla->StyleSetForeground(wxSTC_RB_COMMENTLINE, wxColour(0, 128, 0));
    }
    else if (node->as_string(prop_stc_lexer) == "LUA")
    {
        std::ignore = sample.Replace("//", "--");
        scintilla->StyleSetForeground(wxSTC_LUA_COMMENTLINE, wxColour(0, 128, 0));
    }
    else if (node->as_string(prop_stc_lexer) == "BATCH")
    {
        std::ignore = sample.Replace("//", "REM");
        scintilla->StyleSetForeground(wxSTC_BAT_COMMENT, wxColour(0, 128, 0));
    }
    else if (node->as_string(prop_stc_lexer) == "HTML" || node->as_string(prop_stc_lexer) == "XML")
    {
        std::ignore = sample.Replace("//", "<!--");
        sample << " -->";
        scintilla->StyleSetForeground(wxSTC_H_COMMENT, wxColour(0, 128, 0));
    }

    scintilla->AddTextRaw(sample.c_str());

    scintilla->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return scintilla;
}

bool StyledTextGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through the per-language factory, never the C++ `new` form.
    // Each factory takes a text argument the C++ constructor does not, so an empty string is
    // passed: wx.NewStyledTextCtrl (styledtextctrl_gen.go:352), wxStyledTextCtrl
    // (wxstyledtextctrl_gen.jl:3), wx_classes.wxStyledTextCtrl.Create
    // (wxstyledtextctrl_gen.lua:27), wx_styled_text_ctrl_create (wx_styled_text_ctrl.f90:1749),
    // StyledTextCtrl::new_full (src/styled_text_ctrl.rs:385) and createWxStyledTextCtrl
    // (wxStyledTextCtrl_gen.ts:3506).
    if (code.is_fortran())
    {
        // wx_styled_text_ctrl_create returns type(c_ptr), while the node's local is declared
        // `type(wxstyledtextctrl_t)` (ClassTypeName). wxstyledtextctrl_from_ptr() wraps the handle
        // -- it is re-exported by the kwx_types umbrella the form already imports. `true` records
        // that the wrapper owns the native object, matching wx_rich_text_ctrl_create's
        // result_object%owned.
        code.NodeName()
            .Str(" = wxstyledtextctrl_from_ptr(wx_styled_text_ctrl_create(")
            .Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Str(", \"\"");
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.Str("), .true.)");
        return true;
    }

    if (code.is_julia())
    {
        code.AddAuto()
            .NodeName()
            .Str(" = wxStyledTextCtrl(")
            .Str(GetJuliaParentRef(code.node()))
            .Comma();
        code.Str(GetJuliaIdExpression(code.node()));
        code.Str(", \"\"");
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxStyledTextCtrl.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node()));
        code.Str(", \"\"");
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxStyledTextCtrl"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        code.Str(", \"\"");
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // Qualified module path: kwxRust has no crate-root re-export and the generated import list
        // does not include styled_text_ctrl. new_full keeps the id and style the short new() drops.
        code.Str("let ")
            .NodeName()
            .Str(" = wx::styled_text_ctrl::StyledTextCtrl::new_full(")
            .Str(GetRustParentRef(code.node()))
            .Comma()
            .Str(GetRustIdExpression(code.node()))
            .Comma()
            .Str("\"\"");
        GenFfiWindowPosSize(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "0"));
        code.Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // createWxStyledTextCtrl returns a bare Pointer, so the wrapper is built around it with the
        // class constructor (constructor(ptr, borrowed = false)). wxStyledTextCtrl is imported by
        // the generated import scanner; wrapWxStyledTextCtrl would not be, because its name has no
        // createWx/wx prefix the scanner recognises.
        code.Str("const ")
            .NodeName()
            .Str(" = new wxStyledTextCtrl(")
            .Str(GetTypeScriptFactoryName("wxStyledTextCtrl"))
            .Str("(")
            .Str(GetTypeScriptParentRef(code.node()))
            .Str(", ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Str(", \"\"");
        GenFfiWindowPosSize(code);
        code.Comma().Str(GetFfiFactoryStyle(code, "0"));
        code.Str(")").Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id);
    code.PosSizeFlags();

    // If the last parameter is wxID_ANY, then remove it. This is the default value, so it's
    // not needed.
    std::ignore = code.Replace(", wxID_ANY)", ")");

    return true;
}

// Helper for generating wrap category settings
// Called by: SettingsCode
static void GenerateWrapSettings(Code& code)
{
    //////////// Wrap category settings ////////////

    if (!code.is_PropValue(prop_stc_wrap_mode, "no wrapping"))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetWrapMode(")
            .AddConstant(prop_stc_wrap_mode, "stc_")
            .EndFunction();
    }

    if (code.HasValue(prop_stc_wrap_visual_flag))
    {
        if (auto result = code.node()->as_constant(prop_stc_wrap_visual_flag, "stc_");
            !result.empty())
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetWrapVisualFlags(")
                .Add(result)
                .EndFunction();
        }
    }

    if (code.HasValue(prop_stc_wrap_visual_location))
    {
        if (auto result = code.node()->as_constant(prop_stc_wrap_visual_location, "stc_");
            !result.empty())
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetWrapVisualFlagsLocation(")
                .Add(result)
                .EndFunction();
        }
    }

    if (!code.is_PropValue(prop_stc_wrap_indent_mode, "fixed"))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetWrapIndentMode(")
            .AddConstant(prop_stc_wrap_indent_mode, "stc_")
            .EndFunction();
    }

    if (code.HasValue(prop_stc_wrap_start_indent))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetWrapStartIndent(")
            .as_string(prop_stc_wrap_start_indent)
            .EndFunction();
    }
}

// Helper for generating fold margin code for a styled text control
// Called by: SettingsCode
static void GenerateFoldMarginCode(Code& code, const wxue::string& margin)
{
    const Node* node = code.node();

    if (!code.is_PropValue(prop_fold_margin, "none") && code.IntValue(prop_fold_width) > 0)
    {
        code.Eol(eol_if_needed).NodeName().Function("SetProperty(\"fold\", \"1\"").EndFunction();
        code.Eol()
            .NodeName()
            .Function("SetMarginWidth(")
            .Str(margin)
            .Comma()
            .Str("16")
            .EndFunction();
        code.Eol()
            .NodeName()
            .Function("SetMarginType(")
            .Str(margin)
            .Comma()
            .Add("wxSTC_MARGIN_SYMBOL")
            .EndFunction();
        code.Eol()
            .NodeName()
            .Function("SetMarginMask(")
            .Str(margin)
            .Comma()
            .Add("wxSTC_MASK_FOLDERS")
            .EndFunction();
        code.Eol()
            .NodeName()
            .Function("SetMarginSensitive(")
            .Str(margin)
            .Comma()
            .True()
            .EndFunction();

        if (node->HasValue(prop_automatic_folding))
        {
            code.Eol()
                .NodeName()
                .Function("SetAutomaticFold(")
                .AddConstant(prop_automatic_folding, "stc_")
                .EndFunction();
        }
        if (node->HasValue(prop_fold_flags))
        {
            code.Eol()
                .NodeName()
                .Function("SetFoldFlags(")
                .AddConstant(prop_fold_flags, "stc_")
                .EndFunction();
        }

        if (node->as_string(prop_fold_marker_style) == "arrow" ||
            node->as_string(prop_fold_marker_style) == "plus/minus")
        {
            std::string symbol_folder;
            std::string symbol_open;

            if (node->as_string(prop_fold_marker_style) == "plus/minus")
            {
                symbol_folder = "wxSTC_MARK_PLUS";
                symbol_open = "wxSTC_MARK_MINUS";
            }
            else
            {
                symbol_folder = "wxSTC_MARK_ARROW";
                symbol_open = "wxSTC_MARK_ARROWDOWN";
            }

            if (node->HasValue(prop_fold_marker_colour))
            {
                auto lambda = [&](std::string_view name, const std::string& symbol)
                {
                    code.Eol().NodeName().Function("MarkerDefine(").Add(name).Comma();
                    code.Add(symbol)
                        .Comma()
                        .Add("wxNullColour, ")
                        .ColourCode(prop_fold_marker_colour)
                        .EndFunction();
                };
                lambda("wxSTC_MARKNUM_FOLDER", symbol_folder);
                lambda("wxSTC_MARKNUM_FOLDEROPEN", symbol_open);
                lambda("wxSTC_MARKNUM_FOLDEROPENMID", symbol_open);
                lambda("wxSTC_MARKNUM_FOLDEREND", symbol_folder);
            }
            else
            {
                auto lambda = [&](std::string_view name, const std::string& symbol)
                {
                    code.Eol().NodeName().Function("MarkerDefine(").Add(name).Comma();
                    code.Add(symbol).EndFunction();
                };
                lambda("wxSTC_MARKNUM_FOLDER", symbol_folder);
                lambda("wxSTC_MARKNUM_FOLDEROPEN", symbol_open);
                lambda("wxSTC_MARKNUM_FOLDEROPENMID", symbol_open);
                lambda("wxSTC_MARKNUM_FOLDEREND", symbol_folder);
            }
            {
                auto lambda = [&](std::string_view name)
                {
                    code.Eol().NodeName().Function("MarkerDefine(").Add(name).Comma();
                    code.Add("wxSTC_MARK_BACKGROUND").EndFunction();
                };
                lambda("wxSTC_MARKNUM_FOLDERMIDTAIL");
                lambda("wxSTC_MARKNUM_FOLDERSUB");
                lambda("wxSTC_MARKNUM_FOLDERTAIL");
            }
        }
        else  // circle tree or box tree
        {
            code.OpenBrace();
            code.AddComment(
                "The outline colour of the circle and box tree symbols is reversed by default.");
            code.AddComment("The code below ensures that the symbol is visible.");
            code.Eol().Str(code.is_cpp() ? "auto clr_foreground" : "_clr_foreground_") += " = ";
            code.NodeName()
                .Function("StyleGetForeground(")
                .Add("wxSTC_STYLE_DEFAULT")
                .EndFunction();
            code.Eol().Str(code.is_cpp() ? "clr_background" : "_clr_background_");
            if (node->HasValue(prop_fold_marker_colour))
            {
                code.ColourCode(prop_fold_marker_colour).EndFunction();
            }
            else
            {
                code.NodeName()
                    .Function("StyleGetForeground(")
                    .Add("wxSTC_STYLE_DEFAULT")
                    .EndFunction();
            }
            {
                auto lambda = [&](std::string_view name)
                {
                    code.Eol().NodeName().Function("MarkerSetBackground(").Add(name).Comma();
                    code.Str(code.is_cpp() ? "clr_foreground" : "_clr_foreground_");
                };
                lambda("wxSTC_MARKNUM_FOLDER");
                lambda("wxSTC_MARKNUM_FOLDEROPEN");
                lambda("wxSTC_MARKNUM_FOLDEROPENMID");
                lambda("wxSTC_MARKNUM_FOLDERMIDTAIL");

                code.Eol()
                    .NodeName()
                    .Function("MarkerSetForeground(")
                    .Add("wxSTC_MARKNUM_FOLDEROPEN")
                    .Comma();
                code.Str(code.is_cpp() ? "clr_background" : "_clr_background_");

                code.Eol()
                    .NodeName()
                    .Function("MarkerSetForeground(")
                    .Add("wxSTC_MARKNUM_FOLDEROPENMID")
                    .Comma();
                code.Str(code.is_cpp() ? "clr_background" : "_clr_background_");
            }

            if (node->as_string(prop_fold_marker_style) == "circle tree")
            {
                auto lambda = [&](std::string_view mark_number, std::string_view mark_symbol)
                {
                    code.Eol().NodeName().Function("MarkerDefine(").Add(mark_number).Comma();
                    code.Add(mark_symbol).EndFunction();
                };
                lambda("wxSTC_MARKNUM_FOLDER", "wxSTC_MARK_CIRCLE");
                lambda("wxSTC_MARKNUM_FOLDEROPEN", "wxSTC_MARK_CIRCLEMINUS");
                lambda("wxSTC_MARKNUM_FOLDEROPENMID", "wxSTC_MARK_CIRCLEMINUSCONNECTED");
                lambda("wxSTC_MARKNUM_FOLDEREND", "wxSTC_MARK_CIRCLEPLUSCONNECTED");
                lambda("wxSTC_MARKNUM_FOLDERMIDTAIL", "wxSTC_MARK_CIRCLEPLUSCONNECTED");
                lambda("wxSTC_MARKNUM_FOLDERSUB", "wxSTC_MARK_VLINE");
                lambda("wxSTC_MARKNUM_FOLDERTAIL", "wxSTC_MARK_LCORNERCURVE");
            }
            else
            {
                auto lambda = [&](std::string_view mark_number, std::string_view mark_symbol)
                {
                    code.Eol().NodeName().Function("MarkerDefine(").Add(mark_number).Comma();
                    code.Add(mark_symbol).EndFunction();
                };
                lambda("wxSTC_MARKNUM_FOLDER", "wxSTC_MARK_BOXMINUS");
                lambda("wxSTC_MARKNUM_FOLDEROPEN", "wxSTC_MARK_BOXPLUS");
                lambda("wxSTC_MARKNUM_FOLDEROPENMID", "wxSTC_MARK_BOXMINUSCONNECTED");
                lambda("wxSTC_MARKNUM_FOLDEREND", "wxSTC_MARK_BOXPLUSCONNECTED");
                lambda("wxSTC_MARKNUM_FOLDERMIDTAIL", "wxSTC_MARK_TCORNER");
                lambda("wxSTC_MARKNUM_FOLDERSUB", "wxSTC_MARK_VLINE");
                lambda("wxSTC_MARKNUM_FOLDERTAIL", "wxSTC_MARK_LCORNER");
            }
        }
    }
}

// wxSizerFlags::GetDefaultBorder() in the spelling each binding declares. Fortran re-exports it
// from module wx_sizer (wx_sizer.f90:37/151), which gen_fortran.cpp imports unconditionally for
// every form (GenConstruction's add_window role owner); kwxJulia exports the top-level function
// (wx_exports_gen.jl:773); kwxGO exposes it as a package function (sizerflags_gen.go:146);
// kwxLuaJIT publishes it as a static on the wxSizerFlags table (wxsizerflags_gen.lua:135) reachable
// through wx_classes; kwxRust has no crate-root re-export, so the qualified module path is used
// (src/sizer_flags.rs:174); kwxTypeScript exports the free function
// (kwx_free_functions_gen.ts:4223).
[[nodiscard]] static std::string GetFfiDefaultBorder(const Code& code)
{
    if (code.is_fortran())
    {
        return "wx_sizer_get_default_border()";
    }
    if (code.is_go())
    {
        return "wx.SizerFlags_GetDefaultBorder()";
    }
    if (code.is_luajit())
    {
        return "wx_classes.wxSizerFlags.GetDefaultBorder()";
    }
    if (code.is_rust())
    {
        return "wx::sizer_flags::SizerFlags::get_default_border()";
    }
    return "wxSizerFlags_GetDefaultBorder()";
}

// One wxStyledTextCtrl setter in the receiver form its binding declares. The kwxFFI wrappers all
// take the native handle as their first argument except LuaJIT and Rust, which make it the method
// receiver (`scintilla:SetLexer(...)` / `scintilla.set_lexer(scintilla.as_ptr(), ...)`), and
// TypeScript, whose class method takes the pointer as an explicit first parameter while Go exposes
// the member as a package function (`wx.StyledTextCtrl_SetLexer(...)`). Fortran's setter dummy is
// `type(c_ptr), intent(in), value`, so the derived type's %ptr is what is passed.
//
// The two name spellings differ for three members and cannot be derived from one another: the
// kwxFortran module procedures lowercase the acronym (SetEOLMode -> set_eol_mode, SetViewEOL ->
// set_view_eol), while the class members keep it (SetEOLMode, SetViewEOL).
struct FfiStcSetterNames
{
    std::string_view pascal_name;  // the binding's class-member spelling
    std::string_view snake_name;   // the kwxFortran / kwxRust spelling
};

static void EmitFfiStcSetter(Code& code, const FfiStcSetterNames& names, std::string_view args)
{
    if (code.is_fortran())
    {
        code.Str("call wx_styled_text_ctrl_").Str(names.snake_name).Str("(").NodeName().Str("%ptr");
    }
    else if (code.is_julia())
    {
        code.Str("wxStyledTextCtrl_").Str(names.pascal_name).Str("(").NodeName().Str(".ptr");
    }
    else if (code.is_go())
    {
        code.Str("wx.StyledTextCtrl_").Str(names.pascal_name).Str("(").NodeName().Str(".Ptr()");
    }
    else if (code.is_luajit())
    {
        // The receiver is the colon target, so the argument list starts empty here.
        code.NodeName().Str(":").Str(names.pascal_name).Str("(");
    }
    else if (code.is_rust())
    {
        code.NodeName().Str(".").Str(names.snake_name).Str("(").NodeName().Str(".as_ptr()");
    }
    else  // GenLang::typescript
    {
        code.NodeName().Str(".").Str(names.pascal_name).Str("(").NodeName().Str(".ptr");
    }

    if (!args.empty())
    {
        // LuaJIT is the only lane whose paren is still empty at this point, so a separator would
        // emit `SetLexer(, arg)`. The other five already wrote their receiver inside the paren.
        if (!code.is_luajit())
        {
            code.Str(", ");
        }
        code.Str(args);
    }
    code.Str(")");
    // stmt_end is ";" for Rust and TypeScript and empty for the other four, so the call is
    // terminated correctly in every lane.
    code.Str(code.get_traits().stmt_end);
}

// A boolean argument in the binding's own literal spelling.
[[nodiscard]] static std::string FfiBoolArg(const Code& code, bool value)
{
    if (code.is_fortran())
    {
        return value ? ".true." : ".false.";
    }
    return value ? "true" : "false";
}

// The wxStyledTextCtrl settings for the six kwxFFI lanes. The C++ path below spells every setter as
// `scintilla->SetXxx(...)`, which no kwxFFI wrapper accepts: Julia and Fortran take the receiver as
// an explicit first argument, LuaJIT and Rust make it the method receiver, Go exposes the members
// as package functions, and TypeScript passes `.ptr` first. Each call form here is the declared
// signature (wx_styled_text_ctrl.f90:2986, wxstyledtextctrl_gen.jl:1607,
// wxstyledtextctrl_gen.lua:1118, styledtextctrl_gen.go:1124, src/styled_text_ctrl.rs:1137,
// wxStyledTextCtrl_gen.ts:1174).
static void GenerateFfiStyledTextSettings(Code& code)
{
    // Node* rather than const Node*: as_constant() memoizes its result, so it is a non-const
    // member.
    Node* node = code.node();

    if (code.HasValue(prop_stc_lexer) && !code.is_PropValue(prop_stc_lexer, "NULL"))
    {
        code.Eol(eol_if_needed);
        const std::string lexer =
            code.FfiConstant("STC_LEX_" + std::string(node->as_string(prop_stc_lexer)));
        EmitFfiStcSetter(code, { "SetLexer", "set_lexer" }, lexer);
    }

    if (code.IsTrue(prop_read_only))
    {
        code.Eol(eol_if_needed);
        EmitFfiStcSetter(code, { "SetReadOnly", "set_read_only" }, FfiBoolArg(code, true));
    }

    if (code.HasValue(prop_eol_mode))
    {
        if (const wxue::string& constant = node->as_constant(prop_eol_mode, "stc_");
            !constant.empty())
        {
            std::string_view name(constant);
            if (name.starts_with("wx"))
            {
                name.remove_prefix(2);
            }
            code.Eol(eol_if_needed);
            EmitFfiStcSetter(code, { "SetEOLMode", "set_eol_mode" }, code.FfiConstant(name));
        }
    }

    if (code.IsTrue(prop_view_eol))
    {
        code.Eol(eol_if_needed);
        EmitFfiStcSetter(code, { "SetViewEOL", "set_view_eol" }, FfiBoolArg(code, true));
    }

    if (!code.is_PropValue(prop_view_whitespace, "invisible"))
    {
        if (const wxue::string& constant = node->as_constant(prop_view_whitespace, "stc_");
            !constant.empty())
        {
            std::string_view name(constant);
            if (name.starts_with("wx"))
            {
                name.remove_prefix(2);
            }
            code.Eol(eol_if_needed);
            EmitFfiStcSetter(code, { "SetViewWhiteSpace", "set_view_white_space" },
                             code.FfiConstant(name));
        }
    }

    // A value of 5 means "scale for the current DPI", which wxWidgets spells
    // wxSizerFlags::GetDefaultBorder().
    const std::string default_border = GetFfiDefaultBorder(code);
    if (!code.is_PropValue(prop_stc_left_margin_width, 1))
    {
        code.Eol(eol_if_needed);
        const bool use_default = code.is_PropValue(prop_stc_left_margin_width, 5);
        const std::string margin = use_default ?
                                       default_border :
                                       std::to_string(code.IntValue(prop_stc_left_margin_width));
        EmitFfiStcSetter(code, { "SetMarginLeft", "set_margin_left" }, margin);
    }

    if (!code.is_PropValue(prop_stc_right_margin_width, 1))
    {
        code.Eol(eol_if_needed);
        const bool use_default = code.is_PropValue(prop_stc_right_margin_width, 5);
        const std::string margin = use_default ?
                                       default_border :
                                       std::to_string(code.IntValue(prop_stc_right_margin_width));
        EmitFfiStcSetter(code, { "SetMarginRight", "set_margin_right" }, margin);
    }

    // Scintilla opens margin 1 at width 16; the form shuts every margin off unless it is used.
    bool is_margin_1_set = false;
    for (const PropName name: { prop_fold_margin, prop_line_margin, prop_separator_margin,
                                prop_symbol_margin, prop_custom_width })
    {
        if (code.is_PropValue(name, "1"))
        {
            is_margin_1_set = true;
        }
    }
    if (!is_margin_1_set)
    {
        code.Eol(eol_if_needed);
        EmitFfiStcSetter(code, { "SetMarginWidth", "set_margin_width" }, "1, 0");
    }

    // The default tab width is 8, so only a different width is emitted.
    if (code.IntValue(prop_tab_width) != 8)
    {
        code.Eol(eol_if_needed);
        EmitFfiStcSetter(code, { "SetTabWidth", "set_tab_width" },
                         std::to_string(code.IntValue(prop_tab_width)));
    }

    if (code.IsFalse(prop_use_tabs))
    {
        code.Eol(eol_if_needed);
        EmitFfiStcSetter(code, { "SetUseTabs", "set_use_tabs" }, FfiBoolArg(code, false));
    }

    if (code.IsFalse(prop_tab_indents))
    {
        code.Eol(eol_if_needed);
        EmitFfiStcSetter(code, { "SetTabIndents", "set_tab_indents" }, FfiBoolArg(code, false));
    }

    if (code.IsTrue(prop_backspace_unindents))
    {
        code.Eol(eol_if_needed);
        EmitFfiStcSetter(code, { "SetBackSpaceUnIndents", "set_back_space_un_indents" },
                         FfiBoolArg(code, true));
    }
}

bool StyledTextGenerator::SettingsCode(Code& code)
{
    const Node* node = code.node();

    // The six kwxFFI lanes emit their setters through the receiver-first / package-function forms
    // their bindings declare; the C++ block below is not expressible in any of them.
    if (code.is_ffi())
    {
        GenerateFfiStyledTextSettings(code);

        if (code.IsTrue(prop_focus))
        {
            // wxDialog and wxFrame set the focus themselves once every control exists.
            // get_Form() is a non-const member, so it is reached through code.node() rather than
            // the const `node` local above.
            const Node* form = code.node()->get_Form();
            if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
            {
                code.Eol(eol_if_needed);
                GenFfiSetFocus(code);
            }
        }
        return true;
    }

    // There are potentially a LOT of settings, so we put them all in a bracket pair to make them
    // easier to identify. This is only done for C++ as Python syntax checkers don't like
    code.OpenBrace();

    if (code.HasValue(prop_stc_lexer) && !code.is_PropValue(prop_stc_lexer, "NULL"))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetLexer(")
            .Add("wxSTC_LEX_")
            .as_string(prop_stc_lexer)
            .EndFunction();
    }

    // Default is false, so only set if true
    if (code.IsTrue(prop_read_only))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetReadOnly(").True().EndFunction();
    }

    if (code.HasValue(prop_eol_mode))
    {
        code.Eol(eol_if_needed).NodeName();
        if (code.is_ruby())
        {
            // code.Function() would convert EOL to e_o_l
            code.Str(".set_eol_mode(");
        }
        else
        {
            code.Function("SetEOLMode(");
        }
        code.AddConstant(prop_eol_mode, "stc_").EndFunction();
    }

    // Default is false, so only set if true
    if (code.IsTrue(prop_view_eol))
    {
        // REVIEW wxPython 3.2.0 does not support SetViewEol
        if (!code.is_python())
        {
            code.Eol(eol_if_needed).NodeName().Function("SetViewEol(").True().EndFunction();
        }
    }

    if (!code.is_PropValue(prop_view_whitespace, "invisible"))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetViewWhiteSpace(")
            .AddConstant(prop_view_whitespace, "stc_")
            .EndFunction();
        if (code.IsTrue(prop_view_tab_strikeout))
        {
            code.Eol()
                .NodeName()
                .Function("SetTabDrawMode(")
                .Add("wxSTC_TD_STRIKEOUT")
                .EndFunction();
        }
    }

    GenerateWrapSettings(code);

    //////////// Selection category settings ////////////
    if (code.IsTrue(prop_multiple_selections))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetMultipleSelection(")
            .Add("wxSTC_MULTIPASTE_EACH")
            .EndFunction();
        if (code.IsTrue(prop_paste_multiple))
        {
            code.Eol()
                .NodeName()
                .Function("SetMultiPaste(")
                .Add("wxSTC_MULTIPASTE_EACH")
                .EndFunction();
        }
        code.Eol().NodeName().Function("SetAdditionalSelectionTyping(");
        code.TrueFalseIf(prop_additional_carets_blink).EndFunction();

        if (!code.IsTrue(prop_additional_carets_visible))
        {
            code.Eol().NodeName().Function("SetAdditionalCaretsVisible(").False().EndFunction();
        }
        else
        {
            code.Eol().NodeName().Function("SetAdditionalCaretsBlink(");
            code.TrueFalseIf(prop_additional_carets_blink).EndFunction();
        }
    }
    //////////// Margin category settings ////////////

    // The default margin is 1, so if that's what it is set to, then don't output any code
    if (!code.is_PropValue(prop_stc_left_margin_width, 1))
    {
        if (code.is_PropValue(prop_stc_left_margin_width, 5))
        {
            code.AddComment(
                "Sets text margin scaled appropriately for the current DPI on Windows,");
            code.AddComment("5 on wxGTK or wxOSX");
            code.Eol()
                .NodeName()
                .Function("SetMarginLeft(")
                .Add("wxSizerFlags")
                .ClassMethod("GetDefaultBorder()")
                .EndFunction();
        }
        else
        {
            code.Eol(eol_if_needed)
                .NodeName()
                .Function("SetMarginLeft(")
                .as_string(prop_stc_left_margin_width)
                .EndFunction();
        }
    }

    if (!code.is_PropValue(prop_stc_right_margin_width, 1))
    {
        if (!code.is_PropValue(prop_stc_left_margin_width, 5) &&
            code.is_PropValue(prop_stc_right_margin_width, 5))
        {
            code.AddComment("Sets text margin scaled appropriately for the current DPI on Windows");
            code.AddComment("5 on wxGTK or wxOSX");
        }
        code.Eol(eol_if_needed).NodeName().Function("SetMarginRight(");
        if (code.is_PropValue(prop_stc_right_margin_width, 5))
        {
            code.Add("wxSizerFlags").ClassMethod("GetDefaultBorder()").EndFunction();
        }
        else
        {
            code.as_string(prop_stc_right_margin_width).EndFunction();
        }
    }

    if (code.IsFalse(prop_stc_select_wrapped_line))
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetMarginOptions(")
            .Add("wxSTC_MARGINOPTION_SUBLINESELECT")
            .EndFunction();
    }

    // By default, scintilla sets margin one to a width to 16. We want to shut off all margins
    // unless the user specifically uses it.
    bool is_margin_1_set { false };

    // These values can be set to "none" so you have to do a string comparison

    {
        auto lambda = [&](PropName name)
        {
            if (code.is_PropValue(name, "1"))
            {
                is_margin_1_set = true;
            }
        };
        lambda(prop_fold_margin);
        lambda(prop_line_margin);
        lambda(prop_separator_margin);
        lambda(prop_symbol_margin);
        lambda(prop_custom_width);
    }

    if (!is_margin_1_set)
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetMarginWidth(1, 0")
            .EndFunction()
            .AddComment("Remove default margin");
    }

    wxue::string margin = node->as_string(prop_fold_margin);
    if (margin.is_sameas("none"))
    {
        margin = "0";
    }

    if (!code.is_PropValue(prop_line_margin, "none"))
    {
        int width = node->as_string(prop_line_digits).atoi();

        wxue::string numbers("_");
        while (width > 0)
        {
            numbers << '9';
            --width;
        }

        code.Eol(eol_if_needed).NodeName().Function("SetMarginWidth(").Str(margin).Comma();
        code.NodeName()
            .Function("TextWidth(")
            .Add("wxSTC_STYLE_LINENUMBER, ")
            .QuotedString(numbers)
            .Str(")")
            .EndFunction();
        code.Eol()
            .NodeName()
            .Function("SetMarginType(")
            .Str(margin)
            .Comma()
            .Add("wxSTC_MARGIN_NUMBER")
            .EndFunction();
    }

    GenerateFoldMarginCode(code, margin);

    if (node->as_string(prop_symbol_margin) != "none")
    {
        code.Eol()
            .NodeName()
            .Function("SetMarginWidth(")
            .Str(margin)
            .Comma()
            .Str("16")
            .EndFunction();
        code.Eol()
            .NodeName()
            .Function("SetMarginType(")
            .Str(margin)
            .Comma()
            .Add("wxSTC_MARGIN_SYMBOL")
            .EndFunction();
        code.Eol().NodeName().Function("SetMarginMask(").Str(margin).Comma();
        code.Str("~").Add("wxSTC_MASK_FOLDERS").EndFunction();
        code.Eol().NodeName().Function("SetMarginSensitive(").Str(margin).Comma();
        code.TrueFalseIf(prop_symbol_mouse_sensitive).EndFunction();
    }

    if (node->as_string(prop_separator_margin) != "none")
    {
        margin = node->as_string(prop_separator_margin);
        if (margin.is_sameas("none"))
        {
            margin = "0";
        }

        code.Eol().NodeName().Function("SetMarginWidth(").Add(margin);
        code.Comma().as_string(prop_separator_width).EndFunction();
        code.Eol()
            .NodeName()
            .Function("SetMarginType(")
            .Str(margin)
            .Comma()
            .Add("wxSTC_MARGIN_FORE")
            .EndFunction();
    }

    if (node->as_string(prop_custom_margin) != "none" && node->as_int(prop_custom_width))
    {
        margin = node->as_string(prop_custom_margin);
        if (margin.is_sameas("none"))
        {
            margin = "0";
        }

        code.Eol()
            .NodeName()
            .Function("SetMarginWidth(")
            .Str(margin)
            .Comma()
            .as_string(prop_custom_width)
            .EndFunction();
        code.Eol().NodeName().Function("SetMarginType(").Str(margin);
        code.Comma().AddConstant(prop_custom_type, "stc_").EndFunction();

        if (code.IsEqualTo(prop_custom_type, "colour") && code.HasValue(prop_custom_colour))
        {
            code.Eol().NodeName().Function("SetMarginBackground(").Str(margin).Comma();
            code.ColourCode(prop_custom_colour).EndFunction();
        }
        else
        {
            code.Eol().NodeName().Function("SetMarginMask").Str(margin).Comma();
            if (code.IsTrue(prop_custom_mask_folders))
            {
                code.Add("wxSTC_MASK_FOLDERS");
            }
            else
            {
                code.Str("~").Add("wxSTC_MASK_FOLDERS");
            }
            code.EndFunction();
        }
        if (code.IsTrue(prop_custom_mouse_sensitive))
        {
            code.Eol()
                .NodeName()
                .Function("SetMarginSensitive(")
                .Str(margin)
                .Comma()
                .True()
                .EndFunction();
        }
    }

    //////////// Tabs and Indentation settings ////////////

    if (node->HasValue(prop_indentation_guides) &&
        !code.is_PropValue(prop_indentation_guides, "no guides") &&
        // false was what was used in previous versions as well as in some imported values
        !code.is_PropValue(prop_indentation_guides, "false"))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetIndentationGuides(");
        code.AddConstant(prop_indentation_guides, "stc_").EndFunction();
    }

    if (!code.is_PropValue(prop_stc_indentation_size, 0))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetIndent(");
        code.AddConstant(prop_stc_indentation_size, "stc_").EndFunction();
    }

    // Default is true, so only set if false
    if (code.IsFalse(prop_use_tabs))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetUseTabs(").False().EndFunction();
    }
    // The default tab width is 8, so only set a different width. This is independent of
    // use_tabs -- a read-only display shows tab-indented code at this width even though it
    // would insert spaces if it were editable.
    if (code.IntValue(prop_tab_width) != 8)
    {
        code.Eol(eol_if_needed)
            .NodeName()
            .Function("SetTabWidth(")
            .as_string(prop_tab_width)
            .EndFunction();
    }

    // Default is true, so only set if false
    if (code.IsFalse(prop_tab_indents))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetTabIndents(").False().EndFunction();
    }

    // Default is false, so only set if true
    if (code.IsTrue(prop_backspace_unindents))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetBackSpaceUnIndents(").True().EndFunction();
    }
    code.CloseBrace();

    if (code.IsTrue(prop_focus))
    {
        const Node* form = code.node()->get_Form();
        // wxDialog and wxFrame will set the focus to this control after all controls are created.
        if (!form->is_Gen(gen_wxDialog) && !form->is_Type(type_frame_form))
        {
            code.Eol(eol_if_needed).NodeName().Function("SetFocus(").EndFunction();
        }
    }

    // REVIEW: [Randalphwa - 12-28-2022] The caller closes the brace -- but it makes more sense
    // for the callee to close it.

    // code.CloseBrace();

    return true;
}

bool StyledTextGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                      std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/stc/stc.h>", set_src, set_hdr);
    return true;
}

static constexpr std::array lst_margins = {

    "custom_width", "custom_type", "custom_colour", "custom_mask_folders", "custom_mouse_sensitive",

};

void StyledTextGenerator::ChangeEnableState(wxPropertyGridManager* prop_grid,
                                            NodeProperty* changed_prop)
{
    BaseGenerator::ChangeEnableState(prop_grid, changed_prop);
    const Node* changed_node = changed_prop->getNode();

    if (changed_prop->isProp(prop_stc_wrap_mode))
    {
        const bool is_wrapped = (changed_prop->as_string() != "no wrapping");

        if (auto* pg_wrap_setting = prop_grid->GetProperty("wrap_visual_flag"); pg_wrap_setting)
        {
            pg_wrap_setting->Enable(is_wrapped);
        }
        if (auto* pg_wrap_setting = prop_grid->GetProperty("wrap_indent_mode"); pg_wrap_setting)
        {
            pg_wrap_setting->Enable(is_wrapped);
        }
        if (auto* pg_wrap_setting = prop_grid->GetProperty("wrap_visual_location"); pg_wrap_setting)
        {
            pg_wrap_setting->Enable(is_wrapped);
        }
        if (auto* pg_wrap_setting = prop_grid->GetProperty("wrap_start_indent"); pg_wrap_setting)
        {
            if (is_wrapped)
            {
                pg_wrap_setting->Enable(changed_node->as_string(prop_stc_wrap_indent_mode) ==
                                        "fixed");
            }
            else
            {
                pg_wrap_setting->Enable(false);
            }
        }
    }
    else if (changed_prop->isProp(prop_stc_wrap_indent_mode))
    {
        const bool is_wrapped = (changed_node->as_string(prop_stc_wrap_mode) != "no wrapping");
        if (auto* pg_wrap_setting = prop_grid->GetProperty("wrap_start_indent"); pg_wrap_setting)
        {
            if (is_wrapped)
            {
                pg_wrap_setting->Enable(changed_prop->as_string() == "fixed");
            }
            else
            {
                pg_wrap_setting->Enable(false);
            }
        }
    }
    else if (changed_prop->isProp(prop_multiple_selections))
    {
        const bool is_multiple = changed_prop->as_bool();
        if (auto* pg_property = prop_grid->GetProperty("multiple_selection_typing"); pg_property)
        {
            pg_property->Enable(is_multiple);
        }
        if (auto* pg_property = prop_grid->GetProperty("additional_carets_visible"); pg_property)
        {
            pg_property->Enable(is_multiple);
        }
        if (auto* pg_property = prop_grid->GetProperty("additional_carets_blink"); pg_property)
        {
            pg_property->Enable(is_multiple);
        }
        if (auto* pg_property = prop_grid->GetProperty("paste_multiple"); pg_property)
        {
            pg_property->Enable(is_multiple);
        }
    }
    else if (changed_prop->isProp(prop_additional_carets_visible))
    {
        const bool is_multiple = changed_node->as_bool(prop_multiple_selections);
        if (is_multiple)
        {
            if (auto* pg_property = prop_grid->GetProperty("additional_carets_blink"); pg_property)
            {
                pg_property->Enable(changed_prop->as_bool());
            }
        }
    }
    else if (changed_prop->isProp(prop_fold_margin))
    {
        if (auto* pg_property = prop_grid->GetProperty("automatic_folding"); pg_property)
        {
            pg_property->Enable(changed_prop->as_string() != "none");
        }
        if (auto* pg_property = prop_grid->GetProperty("fold_width"); pg_property)
        {
            pg_property->Enable(changed_prop->as_string() != "none");
        }
        if (auto* pg_property = prop_grid->GetProperty("fold_flags"); pg_property)
        {
            pg_property->Enable(changed_prop->as_string() != "none");
        }
    }
    else if (changed_prop->isProp(prop_line_margin))
    {
        if (auto* pg_margin_setting = prop_grid->GetProperty("line_digits"); pg_margin_setting)
        {
            pg_margin_setting->Enable((changed_prop->as_string() != "none"));
        }
    }
    else if (changed_prop->isProp(prop_symbol_margin))
    {
        if (auto* pg_margin_setting = prop_grid->GetProperty("symbol_mouse_sensitive");
            pg_margin_setting)
        {
            pg_margin_setting->Enable((changed_prop->as_string() != "none"));
        }
    }
    else if (changed_prop->isProp(prop_separator_margin))
    {
        if (auto* pg_margin_setting = prop_grid->GetProperty("separator_width"); pg_margin_setting)
        {
            pg_margin_setting->Enable((changed_prop->as_string() != "none"));
        }
    }
    else if (changed_prop->isProp(prop_custom_margin))
    {
        const bool is_enabled = (changed_prop->as_string() != "none");
        for (const auto& iter: lst_margins)
        {
            if (auto* pg_margin_setting = prop_grid->GetProperty(iter); pg_margin_setting)
            {
                pg_margin_setting->Enable(is_enabled);
            }
        }

        if (is_enabled)
        {
            UpdateCustomTypeState(prop_grid, changed_node->as_string(prop_custom_type), is_enabled);
        }
    }

    else if (changed_prop->isProp(prop_custom_type))
    {
        const bool margin_enabled = (changed_node->as_string(prop_custom_margin) != "none");
        UpdateCustomTypeState(prop_grid, changed_prop->as_string(), margin_enabled);
    }
}

void StyledTextGenerator::UpdateCustomTypeState(wxPropertyGridManager* prop_grid,
                                                std::string_view custom_type_value,
                                                bool margin_enabled)
{
    if (auto* pg_margin_setting = prop_grid->GetProperty("custom_colour"); pg_margin_setting)
    {
        if (custom_type_value != "colour")
        {
            pg_margin_setting->Enable(false);
        }
        else
        {
            pg_margin_setting->Enable(margin_enabled);
        }
    }
    if (auto* pg_margin_setting = prop_grid->GetProperty("custom_mask_folders"); pg_margin_setting)
    {
        if (custom_type_value != "symbol" && custom_type_value != "number")
        {
            pg_margin_setting->Enable(false);
        }
        else
        {
            pg_margin_setting->Enable(margin_enabled);
        }
    }
}

// ../../wxSnapShot/src/xrc/xh_styledtextctrl.cpp
// ../../../wxWidgets/src/xrc/xh_styledtextctrl.cpp

int StyledTextGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    const int result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                        BaseGenerator::xrc_updated;
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxStyledTextCtrl");

    if (node->as_string(prop_stc_wrap_mode) != "no wrapping")
    {
        item.append_child("wrapmode").text().set(node->as_constant(prop_stc_wrap_mode, "stc_"));
    }

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        ADD_ITEM_COMMENT(" The only property supported by XRC is wrap_mode. ")
        GenXrcComments(node, item);
    }

    return result;
}

void StyledTextGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxStyledTextCtrlXmlHandler");
}

bool StyledTextGenerator::GetImports(Node* /* node */, std::set<std::string>& set_imports,
                                     GenLang language)
{
    if (language == GenLang::ruby)
    {
        set_imports.insert("require 'wx/stc'");
        return true;
    }
    return false;
}
