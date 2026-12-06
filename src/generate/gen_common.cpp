/////////////////////////////////////////////////////////////////////////////
// Purpose:   Common component functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-30-2026]

#include <array>

#include <wx/artprov.h>

#include "gen_common.h"

#include "ffi_names.h"        // NodeVarName, MakeIdentifier, GetRustFormVar
#include "file_codewriter.h"  // FileCodeWriter -- Class to write code to disk
#include "gen_results.h"      // Code generation file writing functions
#include "image_gen.h"        // Functions for generating embedded images
#include "image_handler.h"    // ImageHandler class
#include "lambdas.h"          // Functions for formatting and storage of lambda events
#include "mainapp.h"          // wxGetApp()
#include "mainframe.h"        // MainFrame -- Main window frame
#include "node.h"             // Node class
#include "node_creator.h"     // NodeCreator class
#include "project_handler.h"  // ProjectHandler class
#include "utils.h"            // Utility functions that work with properties
#include "version.h"          // Version numbers and other constants
#include "write_code.h"       // WriteCode -- Write code to Scintilla or file

#include "wxue_namespace/wxue.h"  // wxue namespace functions

#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector
#include "wxue_namespace/wxue_view_vector.h"    // wxue::ViewVector

#include "gen_cpp.h"     // CppCodeGenerator -- Generate C++ code
#include "gen_python.h"  // PythonCodeGenerator -- Generate wxPython code
#include "gen_ruby.h"    // RubyCodeGenerator -- Generate wxRuby code
#include "gen_xrc.h"     // XrcGenerator -- Generate XRC code

void InsertGeneratorInclude(Node* node, const std::string& include, std::set<std::string>& set_src,
                            std::set<std::string>& set_hdr)
{
    if (node->is_PropValue(prop_class_access, "none"))
    {
        set_src.insert(include);
    }
    else
    {
        set_hdr.insert(include);
    }
}

bool UseStdContainers()
{
    return Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0;
}

static wxue::string ConvertToCodeString(const wxue::string& text);

// Returns wxue_img::bundle_<name>(...) for the given embed if the project's
// common_art_header declares a bundle function for it (C++ only). Returns an empty string
// if the image isn't provided by the common art header.
static wxue::string CommonArtEmbedBundleName(const EmbeddedImage* embed,
                                             wxSize svg_size = wxDefaultSize)
{
    wxue::string name;
    if (embed && CommonArtHeaderProvidesImage(embed))
    {
        if (embed->base_image().type == wxBITMAP_TYPE_SVG)
        {
            name << "wxue_img::bundle_" << embed->base_image().array_name << "(";
            name << svg_size.x << ", " << svg_size.y << ")";
        }
        else
        {
            name << "wxue_img::bundle_" << embed->base_image().array_name << "()";
        }
    }
    return name;
}

wxue::string GenerateQuotedString(const wxue::string& str)
{
    wxue::string code;

    if (!str.empty())
    {
        const wxue::string str_with_escapes = ConvertToCodeString(str);

        bool has_utf_char = false;
        for (auto iter: str_with_escapes)
        {
            if (static_cast<unsigned char>(iter) > 127)
            {
                has_utf_char = true;
                break;
            }
        }

        if (has_utf_char)
        {
            // While this may not be necessary for non-Windows systems, it does ensure the code
            // compiles on all platforms.
            if (Project.as_bool(prop_internationalize) && wxue::has_alpha(str))
            {
                // wxWidgets 3.3's _() only accepts a string literal, so a string that also
                // needs wxString::FromUTF8() must be translated with wxGetTranslation().
                code << "wxGetTranslation(wxString::FromUTF8(\"" << str_with_escapes << "\"))";
            }
            else
            {
                code << "wxString::FromUTF8(\"" << str_with_escapes << "\")";
            }
        }
        else
        {
            if (Project.as_bool(prop_internationalize) && wxue::has_alpha(str))
            {
                code << "_(\"" << str_with_escapes << "\")";
            }
            else
            {
                code << "\"" << str_with_escapes << "\"";
            }
        }
    }
    else
    {
        code << "wxEmptyString";
    }

    return code;
}

// clang-format off


// List of valid component parent types
static constexpr std::array<GenType, 12> s_GenParentTypes = {
    type_auinotebook,
    type_bookpage,
    type_choicebook,
    type_container,
    type_listbook,
    type_notebook,
    type_panel,
    type_ribbonpanel,
    type_simplebook,
    type_splitter,
    type_treepage,
    type_wizardpagesimple,
};

// clang-format on

wxue::string get_ParentName(Node* node, GenLang language)
{
    const Node* parent = node->get_Parent();
    while (parent)
    {
        if (parent->is_Sizer())
        {
            if (parent->is_StaticBoxSizer())
            {
                return (wxue::string() << parent->get_NodeName(language) << "->GetStaticBox()");
            }
        }
        if (parent->is_Form())
        {
            return wxue::string("this");
        }

        for (const auto iter: s_GenParentTypes)
        {
            if (parent->is_Type(iter))
            {
                wxue::string name = parent->get_NodeName(language);
                if (parent->is_Gen(gen_wxCollapsiblePane))
                {
                    name << "->GetPane()";
                }
                return name;
            }
        }
        parent = parent->get_Parent();
    }

    ASSERT_MSG(parent, wxue::string() << node->get_NodeName() << " has no parent!");
    return { "internal error" };
}

std::string GetGoFactoryName(std::string_view wx_class)
{
    std::string class_name(wx_class);
    if (class_name.starts_with("wx"))
    {
        return "wx.New" + class_name.substr(2);
    }
    return class_name;
}

void GenGoWindowIdArg(Code& code)
{
    // id: Add() translates wxID_ANY to wx.ID_ANY for Go.
    code.Comma();
    if (code.HasValue(prop_id))
    {
        code.Add(prop_id);
    }
    else
    {
        code.Add("wxID_ANY");
    }
}

void GenGoWindowPosSizeStyleArgs(Code& code, std::string_view default_style)
{
    const Node* node = code.node();

    // Position: -1, -1 signals the default position to the wrapper factory.
    code.Comma();
    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(position.x).Comma().itoa(position.y);
    }

    // Size: a child control with no explicit size falls back to the node's minimum_size so it is
    // not constructed at zero size; a form (or a node with neither) is given -1, -1.
    code.Comma();
    wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize && !node->is_Form())
    {
        size = node->as_wxSize(prop_minimum_size);
    }
    if (size == wxDefaultSize)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(size.x).Comma().itoa(size.y);
    }

    // Style: only prop_style is passed -- a window_style is not expressed by the kwxGO factory.
    code.Comma();
    if (code.HasValue(prop_style))
    {
        code.Add(prop_style);
    }
    else
    {
        code.AddConstant(default_style);
    }
}

void GenGoSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer)
{
    // Every generated Go local uses the node's own name (get_NodeName), which is what the
    // fixture ConstructionCode() emits as `NAME := wx.NewXxx(...)` and what the whole form
    // references afterwards.
    const std::string sizer_name(sizer->get_NodeName(GenLang::go));
    const std::string item_name(item->get_NodeName(GenLang::go));
    const std::string flags_name = item_name + "Flags";

    // flags := wx.NewSizerFlags(proportion)
    const std::string proportion = std::to_string(item->as_int(prop_proportion));
    Code flags(item, GenLang::go);
    flags.Str(flags_name).Str(" := wx.NewSizerFlags(").Str(proportion).Str(")");
    source->writeLine(flags);

    // The flag chain terminals are separate statements: flags.Expand(), flags.Border(wx.ALL).
    const std::string flags_str = item->as_string(prop_flags);
    if (flags_str.contains("wxEXPAND"))
    {
        source->writeLine(std::string(flags_name) + ".Expand()");
    }
    if (flags_str.contains("wxALIGN_CENTER_HORIZONTAL") &&
        flags_str.contains("wxALIGN_CENTER_VERTICAL"))
    {
        source->writeLine(std::string(flags_name) + ".Center()");
    }
    else if (flags_str.contains("wxALIGN_CENTER"))
    {
        source->writeLine(std::string(flags_name) + ".Center()");
    }
    if (flags_str.contains("wxALIGN_LEFT"))
    {
        source->writeLine(std::string(flags_name) + ".Left()");
    }
    else if (flags_str.contains("wxALIGN_RIGHT"))
    {
        source->writeLine(std::string(flags_name) + ".Right()");
    }
    if (flags_str.contains("wxALIGN_TOP"))
    {
        source->writeLine(std::string(flags_name) + ".Top()");
    }
    else if (flags_str.contains("wxALIGN_BOTTOM"))
    {
        source->writeLine(std::string(flags_name) + ".Bottom()");
    }
    if (flags_str.contains("wxSHAPED"))
    {
        source->writeLine(std::string(flags_name) + ".Shaped()");
    }
    if (flags_str.contains("wxFIXED_MINSIZE"))
    {
        source->writeLine(std::string(flags_name) + ".FixedMinSize()");
    }
    if (flags_str.contains("wxRESERVE_SPACE_EVEN_IF_HIDDEN"))
    {
        source->writeLine(std::string(flags_name) + ".ReserveSpaceEvenIfHidden()");
    }

    const std::string borders = item->as_string(prop_borders);
    if (!borders.empty())
    {
        std::string sides;
        if (borders.contains("wxALL"))
        {
            sides = "wx.ALL";
        }
        else
        {
            for (const std::string_view side: { "wxLEFT", "wxRIGHT", "wxTOP", "wxBOTTOM" })
            {
                if (borders.contains(side))
                {
                    if (!sides.empty())
                    {
                        sides += "|";
                    }
                    sides += std::string("wx.") + std::string(side.substr(2));
                }
            }
        }
        if (!sides.empty())
        {
            const int border_size = item->as_int(prop_border_size);
            std::string call;
            if (border_size == 5 || border_size <= 0)
            {
                call = std::string(flags_name) + ".Border(" + sides + ")";
            }
            else if (border_size == 10)
            {
                call = std::string(flags_name) + ".DoubleBorder(" + sides + ")";
            }
            else if (border_size == 15)
            {
                call = std::string(flags_name) + ".TripleBorder(" + sides + ")";
            }
            else
            {
                call = std::string(flags_name) + ".BorderSize(" + sides + ", " +
                       std::to_string(border_size) + ")";
            }
            source->writeLine(call);
        }
    }

    Code add_code(item, GenLang::go);
    // A wxStdDialogButtonSizer factory (Dialog.CreateStdDialogButtonSizer) returns the raw
    // handle, so it is passed as-is; every other item is a wrapper and needs .Ptr(). A std-button
    // sizer is appended with AddSizerFlags even though it is not is_Sizer().
    const bool raw_handle = item->is_Gen(gen_wxStdDialogButtonSizer);
    const bool as_sizer = item_is_sizer || raw_handle;
    add_code.Str(sizer_name).Str(as_sizer ? ".AddSizerFlags(" : ".AddWindowFlags(").Str(item_name);
    if (!raw_handle)
    {
        add_code.Str(".Ptr()");
    }
    add_code.Str(", ").Str(flags_name).Str(".Ptr())");
    source->writeLine(add_code);
}

std::string GetTypeScriptFactoryName(std::string_view wx_class)
{
    std::string class_name(wx_class);
    if (class_name.starts_with("wx"))
    {
        return "createWx" + class_name.substr(2);
    }
    return class_name;
}

void GenTypeScriptWindowPosSizeStyleArgs(Code& code, std::string_view default_style,
                                         bool bigint_style)
{
    Node* node = code.node();

    // Position: -1, -1 signals the default position to the wrapper factory.
    code.Comma();
    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(position.x).Comma().itoa(position.y);
    }

    // Size: a child control with no explicit size falls back to the node's minimum_size so it is
    // not constructed at zero size; a form (or a node with neither) is given -1, -1.
    code.Comma();
    wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize && !node->is_Form())
    {
        size = node->as_wxSize(prop_minimum_size);
    }
    if (size == wxDefaultSize)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(size.x).Comma().itoa(size.y);
    }

    // Style: only prop_style is passed -- a window_style is not expressed by the wrapper factories.
    code.Comma();
    Code style_code(node, GenLang::typescript);
    if (code.HasValue(prop_style))
    {
        style_code.Add(prop_style);
    }
    else
    {
        style_code.Add(default_style);
    }
    if (bigint_style)
    {
        code.Str("BigInt(").Str(style_code.GetCode()).Str(")");
    }
    else
    {
        code.Str(style_code.GetCode());
    }
}

// Builds the plain numeric flag expression a kwxTypeScript sizer call takes: the alignment, the
// expand/shaped bits and the border sides, translated to bare constants (wxALL -> ALL). The sizer
// call takes the border size as a separate argument, so a border side must also appear in the
// mask. Returns an empty string when the item sets no flag at all.
static std::string BuildTypeScriptSizerFlags(Node* item, bool& has_border)
{
    Code flags(item, GenLang::typescript);

    if (item->HasValue(prop_alignment))
    {
        flags.Add(item->as_string(prop_alignment));
    }
    if (item->HasValue(prop_flags))
    {
        if (!flags.empty())
        {
            flags.Str(" | ");
        }
        flags.Add(item->as_string(prop_flags));
    }
    has_border = item->HasValue(prop_borders) && !item->as_string(prop_borders).empty();
    if (has_border)
    {
        if (!flags.empty())
        {
            flags.Str(" | ");
        }
        flags.Add(item->as_string(prop_borders));
    }

    return flags.GetCode();
}

void GenTypeScriptSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer)
{
    const std::string sizer_name(sizer->get_NodeName(GenLang::typescript));
    const std::string item_name(item->get_NodeName(GenLang::typescript));

    // A spacer emits its own AddSpacer()/AddStretchSpacer() in ConstructionCode(), so it never
    // reaches this helper.
    Code add_code(item, GenLang::typescript);

    // A wxStdDialogButtonSizer returned by Dialog.CreateStdDialogButtonSizer is still a sizer and
    // is appended with AddSizer; every other sizer item takes AddWindow.
    const bool as_sizer = item_is_sizer || item->is_Gen(gen_wxStdDialogButtonSizer);
    add_code.Str(sizer_name)
        .Str(as_sizer ? ".AddSizer(" : ".AddWindow(")
        .Str(item_name)
        .Str(".ptr, ")
        .Str(std::to_string(item->as_int(prop_proportion)))
        .Str(", ");

    bool has_border = false;
    const std::string flags = BuildTypeScriptSizerFlags(item, has_border);
    if (flags.empty())
    {
        add_code.Str("0");
    }
    else
    {
        add_code.Str(flags);
    }

    add_code.Str(", ");
    if (has_border)
    {
        const int border_size = item->as_int(prop_border_size);
        add_code.itoa(border_size > 0 ? border_size : 0);
    }
    else
    {
        add_code.Str("0");
    }

    add_code.Str(", null)").Str(add_code.get_traits().stmt_end);
    source->writeLine(add_code);
}

std::string GetRustFactoryName(std::string_view wx_class)
{
    std::string class_name(wx_class);
    if (class_name.starts_with("wx"))
    {
        return class_name.substr(2);
    }
    return class_name;
}

// kwxRust exposes its constants as zero-argument functions in `wx::constants` (ID_ANY(),
// VERTICAL(), EXPAND()). A wx flag value such as "wxEXPAND" or "wxVSCROLL|wxHSCROLL" is split at
// the '|' and each piece is rewritten with Code::FfiConstant(). Returns "0" when no flag is set.
std::string GetRustFlagExpression(Node* node, std::string_view wx_flags)
{
    std::string expression;
    const wxue::ViewVector parts(wx_flags, "|", wxue::TRIM::both);
    for (const auto& part: parts)
    {
        if (part.empty())
        {
            continue;
        }
        std::string name(part);
        if (name.starts_with("wx"))
        {
            name.erase(0, 2);
        }
        if (!expression.empty())
        {
            expression += " | ";
        }
        const Code constant(node, GenLang::rust);
        expression += constant.FfiConstant(name);
    }
    return expression.empty() ? std::string("0") : expression;
}

void GenRustFormCtor(Code& code, std::string_view class_type, std::string_view default_style)
{
    Node* node = code.node();
    const std::string form_var = GetRustFormVar(node);

    code.Str("let ").Str(form_var).Str(" = ").Str(class_type);

    // A kwxRust constructor takes `&impl WxWindow`, so a top-level form passes the NO_PARENT
    // sentinel rather than the raw handle. A form with only the default wxID_ANY and no declared
    // size uses the short builder (`Frame::new`), which takes only the parent and title -- the
    // exact form the known-good file uses. A real id or a declared size needs `new_full`, whose
    // Rect carries the size and whose id/style are wrapper values. prop_pos is not expressed by
    // either builder for the kwx languages (the TS/Go factories also pass -1, -1), so it stays
    // unreported rather than being claimed here.
    const wxSize size = node->as_wxSize(prop_size);
    const bool has_real_id = code.HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY";
    if (size == wxDefaultSize && !has_real_id)
    {
        code.Str("::new(&NO_PARENT, ").QuotedString(prop_title).Str(")");
        code.Str(code.get_traits().stmt_end);
        return;
    }

    // new_full(&NO_PARENT, id, title, Rect { x, y, width, height }, style)
    code.Str("::new_full(&NO_PARENT, ");
    if (has_real_id)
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
    code.Comma().QuotedString(prop_title);
    if (size == wxDefaultSize)
    {
        code.Str(", wx::support::Rect::default(), ");
    }
    else
    {
        code.Str(", wx::support::Rect { x: -1, y: -1, width: ")
            .itoa(size.x)
            .Str(", height: ")
            .itoa(size.y)
            .Str(" }, ");
    }
    if (code.HasValue(prop_style))
    {
        code.Str(GetRustFlagExpression(node, node->as_string(prop_style)));
    }
    else
    {
        std::string style_name(default_style);
        if (style_name.starts_with("wx"))
        {
            style_name.erase(0, 2);
        }
        code.Str(code.FfiConstant(style_name));
    }
    code.Str(")").Str(code.get_traits().stmt_end);
}

void GenRustSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer)
{
    const std::string sizer_name(NodeVarName(sizer, GenLang::rust));
    const std::string item_name(NodeVarName(item, GenLang::rust));

    // A wxStdDialogButtonSizer is a Sizer in kwxRust (StdDialogButtonSizer -> BoxSizer -> Sizer),
    // so it is appended with add_sizer like any other sizer.
    const bool as_sizer = item_is_sizer || item->is_Gen(gen_wxStdDialogButtonSizer);

    Code add_code(item, GenLang::rust);
    add_code.Str(sizer_name)
        .Str(as_sizer ? ".add_sizer(" : ".add_window(")
        .Str("&")
        .Str(item_name)
        .Str(", ")
        .Str(std::to_string(item->as_int(prop_proportion)))
        .Str(", ");

    // The flag expression is the alignment, the expand/shaped bits and the border sides; the border
    // size is the separate `border` argument, exactly as the wrapper's add_window() declares it
    // (sizer.rs:169).
    std::string flags;
    auto append_flags = [&flags](std::string_view expression)
    {
        if (expression.empty() || expression == "0")
        {
            return;
        }
        if (!flags.empty())
        {
            flags += " | ";
        }
        flags += expression;
    };
    if (item->HasValue(prop_alignment))
    {
        append_flags(GetRustFlagExpression(item, item->as_string(prop_alignment)));
    }
    if (item->HasValue(prop_flags))
    {
        append_flags(GetRustFlagExpression(item, item->as_string(prop_flags)));
    }
    if (item->HasValue(prop_borders))
    {
        append_flags(GetRustFlagExpression(item, item->as_string(prop_borders)));
    }
    if (flags.empty())
    {
        flags = "0";
    }

    const int border_size = item->HasValue(prop_borders) ? item->as_int(prop_border_size) : 0;
    add_code.Str(flags)
        .Str(", ")
        .itoa(border_size > 0 ? border_size : 0)
        .Str(", std::ptr::null_mut())")
        .Str(add_code.get_traits().stmt_end);
    source->writeLine(add_code);
}

std::string GetJuliaFlagExpression(Node* node, std::string_view wx_flags)
{
    std::string expression;
    const wxue::ViewVector parts(wx_flags, "|", wxue::TRIM::both);
    for (const auto& part: parts)
    {
        if (part.empty())
        {
            continue;
        }
        std::string name(part);
        if (name.starts_with("wx"))
        {
            name.erase(0, 2);
        }
        if (!expression.empty())
        {
            expression += " | ";
        }
        const Code constant(node, GenLang::julia);
        expression += constant.FfiConstant(name);
    }
    return expression;
}

std::string GetJuliaIdExpression(Node* node)
{
    std::string id_name;
    if (node->HasValue(prop_id))
    {
        id_name = node->as_string(prop_id);
    }
    else
    {
        id_name = "wxID_ANY";
    }
    if (id_name.starts_with("wx"))
    {
        id_name.erase(0, 2);
    }
    const Code id_code(node, GenLang::julia);
    return id_code.FfiConstant(id_name);
}

void GenJuliaWindowPosSizeStyleArgs(Code& code, std::string_view default_style)
{
    const Node* node = code.node();

    // Position: -1, -1 signals the default position to the wrapper factory.
    code.Comma();
    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(position.x).Comma().itoa(position.y);
    }

    // Size: a child control with no explicit size falls back to the node's minimum_size so it is
    // not constructed at zero size; a form (or a node with neither) is given -1, -1.
    code.Comma();
    wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize && !node->is_Form())
    {
        size = node->as_wxSize(prop_minimum_size);
    }
    if (size == wxDefaultSize)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(size.x).Comma().itoa(size.y);
    }

    // Style: both prop_style and prop_window_style are expressed as KwxFFI constant functions. The
    // kwxJulia factories take a single integer, so the pieces are joined with ` | `.
    code.Comma();
    std::string style_expression;
    if (node->HasValue(prop_style))
    {
        style_expression = GetJuliaFlagExpression(code.node(), node->as_string(prop_style));
    }
    if (node->HasValue(prop_window_style))
    {
        const std::string window_style =
            GetJuliaFlagExpression(code.node(), node->as_string(prop_window_style));
        if (!window_style.empty())
        {
            if (!style_expression.empty())
            {
                style_expression += " | ";
            }
            style_expression += window_style;
        }
    }
    if (style_expression.empty())
    {
        style_expression = std::string(default_style);
    }
    code.Str(style_expression);
}

void GenJuliaSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer)
{
    // Every generated Julia local uses the node's own name (get_NodeName), which is what the
    // fixture ConstructionCode() emits as `NAME = wxXxx(...)` and what the rest of the form
    // references afterwards. MakeIdentifier() must not be used here: it would respell deltaSizer
    // as delta_sizer, which no construction line declares.
    const std::string sizer_name(sizer->get_NodeName(GenLang::julia));
    const std::string item_name(item->get_NodeName(GenLang::julia));

    // A wxStdDialogButtonSizer is a Sizer in kwxJulia (StdDialogButtonSizer -> BoxSizer -> Sizer),
    // so it is appended with add_sizer! like any other sizer.
    const bool as_sizer = item_is_sizer || item->is_Gen(gen_wxStdDialogButtonSizer);

    Code add_code(item, GenLang::julia);
    add_code.Str(as_sizer ? "add_sizer!(" : "add_window!(")
        .Str(sizer_name)
        .Comma()
        .Str(item_name)
        .Str(", ")
        .Str(std::to_string(item->as_int(prop_proportion)))
        .Str(", ");

    // The flag expression is the alignment, the expand/shaped bits and the border sides; the border
    // size is the separate `border` argument, exactly as the wrapper's add_window!() declares it
    // (wxsizer_gen.jl:113).
    std::string flags;
    auto append_flags = [&flags](std::string_view expression)
    {
        if (expression.empty() || expression == "0")
        {
            return;
        }
        if (!flags.empty())
        {
            flags += " | ";
        }
        flags += expression;
    };
    if (item->HasValue(prop_alignment))
    {
        append_flags(GetJuliaFlagExpression(item, item->as_string(prop_alignment)));
    }
    if (item->HasValue(prop_flags))
    {
        append_flags(GetJuliaFlagExpression(item, item->as_string(prop_flags)));
    }
    if (item->HasValue(prop_borders))
    {
        append_flags(GetJuliaFlagExpression(item, item->as_string(prop_borders)));
    }
    if (flags.empty())
    {
        flags = "0";
    }

    const int border_size = item->HasValue(prop_borders) ? item->as_int(prop_border_size) : 0;
    add_code.Str(flags).Str(", ").itoa(border_size > 0 ? border_size : 0).Str(", C_NULL)");
    source->writeLine(add_code);
}

std::string GetFortranFlagExpression(const Code& code, std::string_view wx_flags)
{
    // Fortran has no bitwise-or operator, so a flag mask is a nested `ior(a, b)` expression
    // over the wrapper's zero-argument constant functions (kwxffi_global.f90 `wxALL()`).
    std::string expression;
    const wxue::ViewVector parts(wx_flags, "|", wxue::TRIM::both);
    for (const auto& part: parts)
    {
        if (part.empty() || part == "wx")
        {
            continue;
        }
        std::string name(part);
        if (name.starts_with("wx") && name.size() > 2)
        {
            name.erase(0, 2);
        }
        const std::string constant_name = code.FfiConstant(name);
        if (expression.empty())
        {
            expression = constant_name;
        }
        else
        {
            expression = "ior(" + expression + ", " + constant_name + ")";
        }
    }
    return expression;
}

std::string GetFortranIdExpression(Node* node)
{
    std::string id_name;
    if (node->HasValue(prop_id))
    {
        id_name = node->as_string(prop_id);
    }
    else
    {
        id_name = "wxID_ANY";
    }
    if (id_name.starts_with("wx"))
    {
        id_name.erase(0, 2);
    }
    const Code id_code(node, GenLang::fortran);
    return id_code.FfiConstant(id_name);
}

void GenFortranWindowPosSizeStyleArgs(Code& code, std::string_view default_style,
                                      bool style_is_long)
{
    const Node* node = code.node();

    // Position: -1, -1 signals the default position to the wrapper factory.
    code.Comma();
    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(position.x).Comma().itoa(position.y);
    }

    // Size: a child control with no explicit size falls back to the node's minimum_size so it is
    // not constructed at zero size; a form (or a node with neither) is given -1, -1.
    code.Comma();
    wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize && !node->is_Form())
    {
        size = node->as_wxSize(prop_minimum_size);
    }
    if (size == wxDefaultSize)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(size.x).Comma().itoa(size.y);
    }

    // Style: both prop_style and prop_window_style are expressed as kwxFFI constant functions,
    // combined with ior() because Fortran has no bitwise-or operator.
    code.Comma();
    std::string style_expression;
    if (node->HasValue(prop_style))
    {
        style_expression = GetFortranFlagExpression(code, node->as_string(prop_style));
    }
    if (node->HasValue(prop_window_style))
    {
        const std::string window_style =
            GetFortranFlagExpression(code, node->as_string(prop_window_style));
        if (!window_style.empty())
        {
            if (style_expression.empty())
            {
                style_expression = window_style;
            }
            else
            {
                style_expression = "ior(" + style_expression + ", " + window_style + ")";
            }
        }
    }
    if (style_expression.empty())
    {
        style_expression = std::string(default_style);
    }
    if (style_is_long)
    {
        style_expression = "int(" + style_expression + ", kind=c_long)";
    }
    code.Str(style_expression);
}

void GenFortranSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer)
{
    const std::string sizer_name(sizer->get_NodeName(GenLang::fortran));
    const std::string item_name(item->get_NodeName(GenLang::fortran));

    // A wxStdDialogButtonSizer is a Sizer in kwxFortran (StdDialogButtonSizer -> BoxSizer ->
    // Sizer), so it is appended with wx_sizer_add_sizer like any other sizer.
    const bool as_sizer = item_is_sizer || item->is_Gen(gen_wxStdDialogButtonSizer);

    // The wrapper signatures are wx_sizer_add_window(self, window, option, flag, border,
    // userdata) and wx_sizer_add_sizer(self, sizer, option, flag, border, userdata)
    // (wx_sizer.f90:236, wx_sizer.f90:246). Both are subroutines, so the statement needs `call `.
    Code add_code(item, GenLang::fortran);
    add_code.Str(as_sizer ? "call wx_sizer_add_sizer(" : "call wx_sizer_add_window(")
        .Str(sizer_name)
        .Comma()
        .Str(item_name)
        .Str(", ")
        .Str(std::to_string(item->as_int(prop_proportion)))
        .Str(", ");

    // The flag argument is the alignment, the expand/shaped bits and the border sides; the border
    // size is the separate `border` argument.
    std::string flags;
    auto append_flags = [&flags](std::string_view expression)
    {
        if (expression.empty() || expression == "0")
        {
            return;
        }
        if (flags.empty())
        {
            flags = expression;
            return;
        }
        flags = "ior(" + flags + ", " + std::string(expression) + ")";
    };
    if (item->HasValue(prop_alignment))
    {
        append_flags(GetFortranFlagExpression(add_code, item->as_string(prop_alignment)));
    }
    if (item->HasValue(prop_flags))
    {
        append_flags(GetFortranFlagExpression(add_code, item->as_string(prop_flags)));
    }
    if (item->HasValue(prop_borders))
    {
        append_flags(GetFortranFlagExpression(add_code, item->as_string(prop_borders)));
    }
    if (flags.empty())
    {
        flags = "0";
    }

    const int border_size = item->HasValue(prop_borders) ? item->as_int(prop_border_size) : 0;
    add_code.Str(flags).Str(", ").itoa(border_size > 0 ? border_size : 0).Str(", c_null_ptr)");
    source->writeLine(add_code);
}

std::string GetLuaJITFlagExpression(Node* node, std::string_view wx_flags)
{
    // Lua has no bitwise-or operator, so a flag mask is the sum of the `wx` module constants
    // (``wx.EXPAND + wx.ALL``). Each piece is rewritten with Code::FfiConstant() (``wx.EXPAND``).
    std::string expression;
    const wxue::ViewVector parts(wx_flags, "|", wxue::TRIM::both);
    for (const auto& part: parts)
    {
        if (part.empty() || part == "wx")
        {
            continue;
        }
        std::string name(part);
        if (name.starts_with("wx") && name.size() > 2)
        {
            name.erase(0, 2);
        }
        if (!expression.empty())
        {
            expression += " + ";
        }
        const Code constant(node, GenLang::luajit);
        expression += constant.FfiConstant(name);
    }
    return expression;
}

std::string GetLuaJITIdExpression(Node* node)
{
    std::string id_name;
    if (node->HasValue(prop_id))
    {
        id_name = node->as_string(prop_id);
    }
    else
    {
        id_name = "wxID_ANY";
    }
    if (id_name.starts_with("wx") && id_name.size() > 2)
    {
        id_name.erase(0, 2);
    }
    const Code id_code(node, GenLang::luajit);
    return id_code.FfiConstant(id_name);
}

void GenLuaJITWindowPosSizeStyleArgs(Code& code, std::string_view default_style)
{
    Node* node = code.node();

    // Position: -1, -1 signals the default position to the wrapper factory.
    code.Comma();
    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(position.x).Comma().itoa(position.y);
    }

    // Size: a child control with no explicit size falls back to the node's minimum_size so it is
    // not constructed at zero size; a form is given -1, -1.
    code.Comma();
    wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize && !node->is_Form())
    {
        size = node->as_wxSize(prop_minimum_size);
    }
    if (size == wxDefaultSize)
    {
        code.Str("-1").Comma().Str("-1");
    }
    else
    {
        code.itoa(size.x).Comma().itoa(size.y);
    }

    // Style: both prop_style and prop_window_style are expressed as `wx` module constants joined
    // with ` + ` because Lua has no bitwise-or operator.
    code.Comma();
    std::string style_expression;
    if (node->HasValue(prop_style))
    {
        style_expression = GetLuaJITFlagExpression(node, node->as_string(prop_style));
    }
    if (node->HasValue(prop_window_style))
    {
        const std::string window_style =
            GetLuaJITFlagExpression(node, node->as_string(prop_window_style));
        if (!window_style.empty())
        {
            if (!style_expression.empty())
            {
                style_expression += " + ";
            }
            style_expression += window_style;
        }
    }
    if (style_expression.empty())
    {
        style_expression = std::string(default_style);
    }
    code.Str(style_expression);
}

void GenLuaJITSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer)
{
    // Every generated LuaJIT local uses the node's own name (get_NodeName), which is what the
    // fixture ConstructionCode() emits as `NAME = wx_classes.wxXxx.Create(...)` and what the rest
    // of the form references afterwards. MakeIdentifier() must not be used here: it would respell
    // deltaSizer as delta_sizer, which no construction line declares.
    const std::string sizer_name(sizer->get_NodeName(GenLang::luajit));
    const std::string item_name(item->get_NodeName(GenLang::luajit));

    // A wxStdDialogButtonSizer is a Sizer in kwxLuaJIT (StdDialogButtonSizer -> BoxSizer -> Sizer),
    // so it is appended with AddSizer like any other sizer.
    const bool as_sizer = item_is_sizer || item->is_Gen(gen_wxStdDialogButtonSizer);

    // The wrapper signatures are wxSizer:AddWindow(self, window, option, flag, border, userData)
    // and wxSizer:AddSizer(self, sizer, option, flag, border, userData) (wxsizer_gen.lua:101/97).
    // Both take a plain numeric flag mask and a separate border size.
    Code add_code(item, GenLang::luajit);
    add_code.Str(sizer_name)
        .Function(as_sizer ? "AddSizer(" : "AddWindow(")
        .Str(item_name)
        .Str(", ")
        .Str(std::to_string(item->as_int(prop_proportion)))
        .Str(", ");

    std::string flags;
    auto append_flags = [&flags](std::string_view expression)
    {
        if (expression.empty() || expression == "0")
        {
            return;
        }
        if (!flags.empty())
        {
            flags += " + ";
        }
        flags += expression;
    };
    if (item->HasValue(prop_alignment))
    {
        append_flags(GetLuaJITFlagExpression(item, item->as_string(prop_alignment)));
    }
    if (item->HasValue(prop_flags))
    {
        append_flags(GetLuaJITFlagExpression(item, item->as_string(prop_flags)));
    }
    if (item->HasValue(prop_borders))
    {
        append_flags(GetLuaJITFlagExpression(item, item->as_string(prop_borders)));
    }
    if (flags.empty())
    {
        flags = "0";
    }

    const int border_size = item->HasValue(prop_borders) ? item->as_int(prop_border_size) : 0;
    add_code.Str(flags).Str(", ").itoa(border_size > 0 ? border_size : 0).Str(", nil)");
    source->writeLine(add_code);
}

static void GenStyle(Node* node, wxue::string& code, const char* prefix)
{
    wxue::string all_styles;

    if (node->HasValue(prop_tab_position) &&
        !node->as_string(prop_tab_position).is_sameas("wxBK_DEFAULT"))
    {
        if (!all_styles.empty())
        {
            all_styles << '|';
        }
        all_styles << node->as_string(prop_tab_position);
    }

    if (node->HasValue(prop_orientation) &&
        !node->as_string(prop_orientation).is_sameas("wxGA_HORIZONTAL"))
    {
        if (!all_styles.empty())
        {
            all_styles << '|';
        }
        all_styles << node->as_string(prop_orientation);
    }

    if (node->is_Gen(gen_wxRichTextCtrl))
    {
        if (!all_styles.empty())
        {
            all_styles << '|';
        }
        all_styles << "wxRE_MULTILINE";
    }

    if (node->HasValue(prop_style))
    {
        if (!all_styles.empty())
        {
            all_styles << '|';
        }
        if (prefix)
        {
            all_styles << node->as_constant(prop_style, prefix);
        }
        else
        {
            all_styles << node->as_string(prop_style);
        }
    }

    if (node->HasValue(prop_window_style))
    {
        if (!all_styles.empty())
        {
            all_styles << '|';
        }
        all_styles << node->as_string(prop_window_style);
    }

    if (node->is_Gen(gen_wxListView))
    {
        if (!all_styles.empty())
        {
            all_styles << '|';
        }
        all_styles << node->as_string(prop_mode);
    }

    if (all_styles.empty())
    {
        code << "0";
    }
    else
    {
        code << all_styles;
    }
}

int GetStyleInt(Node* node, const char* prefix)
{
    wxue::string styles;

    // If prefix is non-null, this will convert friendly names to wxWidgets constants
    GenStyle(node, styles, prefix);

    int result = 0;
    // Can't use multiview because get_ConstantAsInt() searches an unordered_map which requires a
    // std::string to pass to it
    const wxue::StringVector mstr(styles, '|');
    for (const auto& iter: mstr)
    {
        // Friendly names will have already been converted, so normal lookup works fine.
        result |= NodeCreation.get_ConstantAsInt(iter.ToStdString());
    }
    return result;
}

int GetBitlistInt(Node* node, GenEnum::PropName prop_name)
{
    int result = 0;
    // Can't use multiview because get_ConstantAsInt() searches an unordered_map which requires a
    // std::string to pass to it
    const wxue::StringVector mstr(std::string_view(node->as_string(prop_name)), '|');
    for (const auto& iter: mstr)
    {
        // Friendly names will have already been converted, so normal lookup works fine.
        result |= NodeCreation.get_ConstantAsInt(iter.ToStdString());
    }
    return result;
}

struct BTN_BMP_TYPES
{
    GenEnum::PropName prop_name;
    const char* function_name;
};

inline constexpr auto btn_bmp_types = std::to_array<BTN_BMP_TYPES>({
    { .prop_name = prop_bitmap, .function_name = "SetBitmap" },
    { .prop_name = prop_disabled_bmp, .function_name = "SetBitmapDisabled" },
    { .prop_name = prop_pressed_bmp, .function_name = "SetBitmapPressed" },
    { .prop_name = prop_focus_bmp, .function_name = "SetBitmapFocus" },
    { .prop_name = prop_current, .function_name = "SetBitmapCurrent" },
});

bool GenBtnBitmapCode(Node* node, wxue::string& code, bool is_single)
{
    const bool has_additional_bitmaps =
        (node->HasValue(prop_disabled_bmp) || node->HasValue(prop_pressed_bmp) ||
         node->HasValue(prop_focus_bmp) || node->HasValue(prop_current));
    if (!code.empty())
    {
        code << '\n';
    }

    if (has_additional_bitmaps)
    {
        if (!code.empty() && !(code.back() == '\n'))
        {
            code << '\n';
        }
        code << "{\n";
    }

    wxue::string bundle_code;
    bool is_vector_generated = false;

    for (const auto& iter: btn_bmp_types)
    {
        if (node->HasValue(iter.prop_name))
        {
            bundle_code.clear();
            const bool is_code_block =
                GenerateBundleCode(node->as_string(iter.prop_name), bundle_code);
            if (is_code_block)
            {
                if (is_vector_generated)
                {
                    code << "\n\n\tbitmaps.clear();";
                    // find end of wxVector<wxBitmap> bitmaps;
                    bundle_code.erase(0, bundle_code.find(';'));
                }
                else
                {
                    is_vector_generated = true;
                }

                // GenerateBundleCode assumes an indent within an indent
                std::ignore = bundle_code.Replace("\t\t\t", "\t", true);
                // if has_additional_bitmaps is true, we already have an opening brace
                code << (has_additional_bitmaps && !bundle_code.empty() ? bundle_code.substr(1) :
                                                                          bundle_code);
                code << "\t" << node->get_NodeName() << "->" << iter.function_name;
                code << "(wxBitmapBundle::FromBitmaps(bitmaps));";

                if (!has_additional_bitmaps)
                {
                    code << "\n}";
                }
            }
            else
            {
                if (!code.empty() && !(code.back() == '\n'))
                {
                    code << '\n';
                }
                code << "\t" << node->get_NodeName() << "->" << iter.function_name << "("
                     << bundle_code << ");";
            }
        }
        if (is_single)
        {
            // Means the caller only wants prop_bitmap
            break;
        }
    }

    if (has_additional_bitmaps)
    {
        code << "\n}";
    }

    return is_vector_generated;
}

wxue::string GenerateBitmapCode(const wxue::string& description)
{
    wxue::string code;

    if (description.empty())
    {
        code << "wxNullBitmap";
        return code;
    }

    wxue::ViewVector parts(description, BMP_PROP_SEPARATOR, wxue::TRIM::both);

    if (parts[IndexType].starts_with("SVG"))
    {
        code << "wxNullBitmap /* SVG images require wxWidgets 3.2.0 or higher */";
        return code;
    }
    if (parts[IndexImage].empty())
    {
        code << "wxNullBitmap";
        return code;
    }

    if (parts[IndexType].contains("Art"))
    {
        wxue::string art_id(parts[IndexArtID]);
        wxue::string art_client;
        if (auto pos = art_id.find('|'); wxue::is_found(pos))
        {
            art_client = art_id.subview(pos + 1);
            art_id.erase(pos);
        }

        code << "wxArtProvider::GetBitmap(" << art_id;
        if (!art_client.empty())
        {
            code << ", " << art_client;
        }
        code << ')';

        return code;
    }

    const wxue::string result;
    if (parts[IndexType] == "XPM")
    {
        code << "wxImage(";

        wxue::string name(wxue::find_filename(parts[IndexImage]));
        name.remove_extension();
        code << name << "_xpm)";
    }
    else
    {
        code << "wxueImage(";

        wxue::string name(wxue::find_filename(parts[1]));
        name.remove_extension();
        std::ignore = name.Replace(".", "_", true);  // wxFormBuilder writes files with the extra
                                                     // dots that have to be converted to '_'

        if (parts[IndexType].starts_with("Embed"))
        {
            EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]);
            if (embed)
            {
                name = "wxue_img::" + embed->base_image().array_name;
            }
        }

        code << name << ", sizeof(" << name << "))";
    }
    return code;
}

bool GenerateBundleCode(const wxue::string& description, wxue::string& code,
                        const wxSize& svg_size_def)
{
    if (description.empty())
    {
        code << "wxNullBitmap";
        return false;
    }

    wxue::ViewVector parts(description, BMP_PROP_SEPARATOR, wxue::TRIM::both);

    if (parts[IndexImage].empty())
    {
        code << "wxNullBitmap";
        return false;
    }

    if (parts[IndexType].contains("Art"))
    {
        wxue::string art_id(parts[IndexArtID]);
        wxue::string art_client;
        if (auto pos = art_id.find('|'); wxue::is_found(pos))
        {
            art_client = art_id.subview(pos + 1);
            art_id.erase(pos);
        }

        code << "wxArtProvider::GetBitmapBundle(" << art_id << ", ";

        // Note that current documentation states that the client is required, but the header file
        // says otherwise
        if (!art_client.empty())
        {
            code << art_client;
        }

        if (parts.size() > IndexSize && !parts[IndexSize].empty())
        {
            wxSize svg_size { -1, -1 };
            svg_size = GetSizeInfo(parts[IndexSize]);

            if (svg_size != wxDefaultSize)
            {
                code << ", wxSize(" << svg_size.x << ", " << svg_size.y << ')';
            }
        }
        code << ')';
    }

    else if (parts[IndexType] == "XPM")
    {
        if (auto function_name = ProjectImages.GetBundleFuncName(description);
            !function_name.empty())
        {
            // We get here if there is an Image form that contains the function to retrieve this
            // bundle.
            code << function_name;
            return false;
        }

        if (const auto* bundle = ProjectImages.GetPropertyImageBundle(description); bundle)
        {
            if (bundle->lst_filenames.size() == 1)
            {
                code << "wxBitmapBundle::FromBitmap(wxImage(";
                wxue::string name(bundle->lst_filenames[0].filename());
                name.remove_extension();
                code << name << "_xpm))";
            }
            else if (bundle->lst_filenames.size() == 2)
            {
                code << "wxBitmapBundle::FromBitmaps(wxImage(";
                wxue::string name(bundle->lst_filenames[0].filename());
                name.remove_extension();
                code << name << "_xpm), ";
                name = bundle->lst_filenames[1].filename();
                name.remove_extension();
                code << "wxImage(" << name << "_xpm))";
            }
            else
            {
                code << "{\n\t\t\t"
                     << (UseStdContainers() ? "std::vector<wxBitmap> bitmaps;\n" :
                                              "wxVector<wxBitmap> bitmaps;\n");
                for (const auto& iter: bundle->lst_filenames)
                {
                    wxue::string name(iter.filename());
                    name.remove_extension();
                    code << "\t\t\tbitmaps.push_back(wxImage(" << name << "_xpm));\n";
                }

                // Return true to indicate a code block was generated
                return true;
            }
        }
        else
        {
            FAIL_MSG(wxue::string(description) << " was not converted to a bundle ahead of time!")

            // This should never happen, but if it does, at least generate something that will
            // compiler
            code << "wxImage(";
            wxue::string name(wxue::find_filename(parts[IndexImage]));
            name.remove_extension();
            code << name << "_xpm)";
        }
    }
    else if (description.starts_with("SVG"))
    {
        const wxue::StringVector bundle_parts(description, BMP_PROP_SEPARATOR, wxue::TRIM::both);
        if (auto function_name = ProjectImages.GetBundleFuncName(description);
            !function_name.empty())
        {
            // We get here if there is an Image form that contains the function to retrieve this
            // bundle.
            code << function_name;
            return false;
        }
        if (const wxue::string common_name = CommonArtHeaderBundleName(&bundle_parts);
            !common_name.empty())
        {
            // The project's common_art_header provides the bundle function for this SVG.
            code << common_name;
            return false;
        }

        EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]);
        if (!embed)
        {
            MSG_WARNING(wxue::string() << description << " not embedded!");
            code << "wxNullBitmap";
            return false;
        }

        wxSize svg_size { -1, -1 };
        if (!parts[IndexSize].empty())
        {
            svg_size = GetSizeInfo(parts[IndexSize]);
        }
        // wxBitmapBundle rasterizes an SVG at the bundle's default size, so a control that
        // stretches the image (Scale_Fill) needs the control's size here to stay sharp.
        if (svg_size_def.x > 0 && svg_size_def.y > 0)
        {
            svg_size = svg_size_def;
        }

        const wxue::string name = "wxue_img::" + embed->base_image().array_name;
        code << "wxueBundleSVG(" << name << ", "
             << (to_size_t) (embed->base_image().array_size & 0xFFFFFFFF) << ", ";
        code << (to_size_t) (embed->base_image().array_size >> 32) << ", wxSize(" << svg_size.x
             << ", " << svg_size.y << "))";
    }
    else
    {
        // Code generation differs for 1, 2 or 3+ images, and each of those differ depending on
        // if there is an Images List function to load the image

        ASSERT_MSG(description.starts_with("Embed"), "Unknown image type!");
        const wxue::StringVector bundle_parts(description, BMP_PROP_SEPARATOR, wxue::TRIM::both);
        if (auto function_name = ProjectImages.GetBundleFuncName(description);
            !function_name.empty())
        {
            // We get here if there is an Images List that contains the function to retrieve this
            // bundle.
            code << function_name;
            return false;
        }
        if (const wxue::string common_name = CommonArtHeaderBundleName(&bundle_parts);
            !common_name.empty())
        {
            // The project's common_art_header provides the bundle function for this image.
            code << common_name;
            return false;
        }

        if (const auto* bundle = ProjectImages.GetPropertyImageBundle(description); bundle)
        {
            if (bundle->lst_filenames.size() == 1)
            {
                wxue::string name(bundle->lst_filenames[0].filename());
                bool is_icon_file = false;

                if (EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[0]);
                    embed)
                {
                    wxue::string function_name = ProjectImages.GetBundleFuncName(embed);
                    if (function_name.empty())
                    {
                        function_name = CommonArtEmbedBundleName(embed);
                    }
                    if (!function_name.empty())
                    {
                        code << function_name;
                        return false;
                    }

                    name = "wxue_img::" + embed->base_image().array_name;
                    is_icon_file = (embed->base_image().type == wxBITMAP_TYPE_ICO ||
                                    embed->base_image().type == wxBITMAP_TYPE_CUR);
                }

                if (is_icon_file)
                {
                    // An ICO/CUR file can hold multiple icon sizes, so build the bundle from a
                    // wxIconBundle to keep every size wxWidgets can choose from for the DPI.
                    code << "wxueIconBundle(" << name << ", sizeof(" << name << "))";
                }
                else
                {
                    code << "wxBitmapBundle::FromBitmap(wxueImage(";
                    code << name << ", sizeof(" << name << ")))";
                }
            }
            else if (bundle->lst_filenames.size() == 2)
            {
                wxue::string first_name;
                wxue::string second_name;

                // A bundle must always load each member as a single image. Secondary members have
                // no bundle function of their own, so GetBundleFuncName() must not be used here.
                if (auto* embed = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[0]); embed)
                {
                    first_name = "wxue_img::" + embed->base_image().array_name;
                }
                if (auto* embed = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[1]); embed)
                {
                    second_name = "wxue_img::" + embed->base_image().array_name;
                }
                code << "wxBitmapBundle::FromBitmaps(\n\t\t";
                code << "wxueImage(";
                code << first_name << ", sizeof(" << first_name
                     << "))";  // one less closing parenthesis
                code << ",\n\t\t";

                code << "wxueImage(";
                code << second_name << ", sizeof(" << second_name << "))";
                code << ")";  // Close FromBitmaps()
            }
            else if (bundle->lst_filenames.size() > 2)
            {
                code << "{\n\t"
                     << (UseStdContainers() ? "std::vector<wxBitmap> bitmaps;\n" :
                                              "wxVector<wxBitmap> bitmaps;\n");
                for (const auto& iter: bundle->lst_filenames)
                {
                    if (auto* embed = ProjectImages.GetEmbeddedImage(iter); embed)
                    {
                        const wxue::string name = "wxue_img::" + embed->base_image().array_name;
                        code << "\tbitmaps.push_back(wxueImage(" << name << ", sizeof(" << name
                             << ")));\n";
                    }
                }

                // Return true to indicate a code block was generated
                return true;
            }
            else
            {
                FAIL_MSG(wxue::string(description)
                         << " was not converted to a bundle ahead of time!")

                // This should never happen, but if it does, at least generate something that will
                // compile
                code << "wxNullBitmap";
            }
        }
        else
        {
            FAIL_MSG(wxue::string(description) << " was not converted to a bundle ahead of time!")

            // This should never happen, but if it does, at least generate something that will
            // compiler
            code << "wxNullBitmap";
        }
    }

    return false;
}

void GenFormSettings(Code& code)
{
    const Node* node = code.node();
    if (!node->is_Gen(gen_PanelForm) && !node->is_Gen(gen_wxToolBar))
    {
        const wxSize max_size = node->as_wxSize(prop_maximum_size);
        const wxSize min_size = node->as_wxSize(prop_minimum_size);
        if (min_size != wxDefaultSize || max_size != wxDefaultSize)
        {
            code.Eol(eol_if_needed).FormFunction("SetSizeHints(");
            if (min_size.GetX() != -1 || min_size.GetY() != -1)
            {
                code.WxSize(prop_minimum_size);
            }
            else
            {
                code.Add("wxDefaultSize");
            }

            if (max_size.GetX() != -1 || max_size.GetY() != -1)
            {
                code.WxSize(prop_maximum_size);
            }

            code.EndFunction();
        }
    }

    if (code.HasValue(prop_window_extra_style))
    {
        code.Eol(eol_if_needed).FormFunction("SetExtraStyle(").FormFunction("GetExtraStyle() | ");
        code.Add(prop_window_extra_style).EndFunction();
    }

    code.GenFontColourSettings();
}

// Add C++ escapes around any characters the compiler wouldn't accept as a normal part of a string.
// Used when generating code.
static wxue::string ConvertToCodeString(const wxue::string& text)
{
    wxue::string result;

    for (auto character: text)
    {
        switch (character)
        {
            case '\"':
                result += "\\\"";
                break;

            // This generally isn't needed for C++, but is needed for Python
            case '\'':
                result += "\\'";
                break;

            case '\\':
                result += "\\\\";
                break;

            case '\t':
                result += "\\t";
                break;

            case '\n':
                result += "\\n";
                break;

            case '\r':
                result += "\\r";
                break;

            default:
                result += character;
                break;
        }
    }
    return result;
}

std::optional<wxue::string> GenGetSetCode(Node* node)
{
    const wxue::string& get_name = node->as_string(prop_get_function);
    const wxue::string& set_name = node->as_string(prop_set_function);
    if (get_name.empty() && set_name.empty())
    {
        return {};
    }

    if (const auto& var_name = node->as_string(prop_validator_variable); !var_name.empty())
    {
        const std::string val_data_type = node->get_ValidatorDataType();
        if (val_data_type.empty())
        {
            return {};
        }
        wxue::string code;
        if (val_data_type == "wxString" || val_data_type == "wxFileName" ||
            val_data_type == "wxArrayInt")
        {
            if (!get_name.empty())
            {
                code << "\tconst " << val_data_type << "& " << get_name << "() const { return "
                     << var_name << "; }";
            }
            if (!set_name.empty())
            {
                if (!code.empty())
                {
                    code << "\n";
                }
                code << "\tvoid " << set_name << "(const " << val_data_type << "& value) { "
                     << var_name << " = value; }";
            }
            if (code.empty())
            {
                return {};
            }
            return code;
        }

        if (!get_name.empty())
        {
            code << '\t' << val_data_type << ' ' << get_name << "() const { return " << var_name
                 << "; }";
        }
        if (!set_name.empty())
        {
            if (!code.empty())
            {
                code << "\n";
            }
            code << "\tvoid " << set_name << "(" << val_data_type << " value) { " << var_name
                 << " = value; }";
        }
        if (code.empty())
        {
            return {};
        }
        return code;
    }

    return {};
}

void GenValidatorSettings(Code& code)
{
    // assignment just for convenience
    const Node* node = code.node();

    // Make a copy of this -- most languages will need to modify it.
    wxue::string var_name = node->as_string(prop_validator_variable);
    // Unless there is a variable name, we ignore the entire validator section
    if (var_name.empty())
    {
        return;
    }

    // Python supports user-created validator classes, but not any of the wxWidgets validators.
    // From Python docs: "neither TextValidator nor GenericValidator are implemented in wxPython"
    if (code.is_python())
    {
        code.Eol(eol_if_needed);
        code.Str("# wxPython only supports custom validators, not the wxWidgets validators.");
        return;
    }

    code.Eol(eol_if_needed);
    if (code.is_ruby())
    {
        if (node->is_Gen(gen_StaticCheckboxBoxSizer))
        {
            var_name = "@" + node->as_string(prop_checkbox_var_name);
        }
        else if (node->is_Gen(gen_StaticRadioBtnBoxSizer))
        {
            var_name = "@" + node->as_string(prop_radiobtn_var_name);
        }
        else
        {
            var_name.insert(0, "@");
        }
        code.Str("# to retrieve: ").Str(var_name).Str(" = ");
        code.NodeName().Str(".get_validator.get_value()").Eol();
        code.Str(var_name).Str(" = nil").Eol();
        code.NodeName();
    }

    if (code.is_cpp())
    {
        if (node->is_Gen(gen_StaticCheckboxBoxSizer))
        {
            code.Add(prop_checkbox_var_name);
        }
        else if (node->is_Gen(gen_StaticRadioBtnBoxSizer))
        {
            code.Add(prop_radiobtn_var_name);
        }
        else
        {
            code.NodeName();
        }
    }

    if (node->is_Gen(gen_wxRearrangeCtrl))
    {
        code.Function("GetList()");
    }

    code.Function("SetValidator(");

    if (!node->HasProp(prop_validator_data_type))
    {
        // Used for things like checkboxes, radio buttons, etc.
        if (code.is_cpp())
        {
            code.Add("wxGenericValidator(&").Str(var_name).Str(")").EndFunction();
        }
        else
        {
            code.Add("wxGenericValidator").Str(".new").EndFunction();
        }
        return;
    }

    const wxue::string& data_type = node->as_string(prop_validator_data_type);
    ASSERT(!data_type.empty())
    if (data_type.empty())
    {  // theoretically impossible
        FAIL_MSG(wxString() << "No validator data type for " << wxString(node->get_NodeName()));
        code.Add("wxDefaultValidator").EndFunction();
        return;
    }
    wxue::string style = node->as_string(prop_validator_style);
    std::ignore = style.Replace("wxFILTER_NONE", "", true);
    if (style.starts_with('|'))
    {
        style.erase(0, 1);
    }

    const std::string_view validator_type = node->get_ValidatorType();

    if (validator_type == "wxGenericValidator")
    {
        code.Add(validator_type);
        if (code.is_ruby())
        {
            code.Str(".new");
        }

        // wxRuby doesn't add the var_name
        if (code.is_cpp())
        {
            code.Str("(&").Str(var_name);
        }
        code.Str(")").EndFunction();
        return;
    }

    if (validator_type == "wxIntegerValidator")
    {
        if (code.is_cpp())
        {
            code.Add(validator_type).Str("<").Str(data_type).Str(">(");
        }
        else if (code.is_ruby())
        {
            if (data_type.contains("unsigned"))
            {
                code.Str("Wx::UnsignedValidator.new");
                if (!style.empty())
                {
                    code << '(';
                }
            }
            else
            {
                code.Add(validator_type).Str(".new");
                if (!style.empty())
                {
                    code << '(';
                }
            }
        }
    }
    else
    {
        if (code.is_ruby() && validator_type == "wxFloatingPointValidator")
        {
            code.Str("Wx::FloatValidator").AddIfRuby(".new") << '(';
        }
        else
        {
            code.Add(validator_type).AddIfRuby(".new") << '(';
        }
    }

    const wxue::StringVector styles(style, '|', wxue::TRIM::both);
    if (validator_type == "wxTextValidator")
    {
        if (style.contains("wxFILTER_"))
        {
            wxue::string filters;
            for (const auto& iter: styles)
            {
                if (iter.starts_with("wxFILTER_"))
                {
                    if (!filters.empty())
                    {
                        filters << '|';
                    }
                    filters << iter.ToStdString();
                }
            }
            code.Add(filters);
        }
        else
        {
            code.Add("wxFILTER_NONE");
        }

        // wxRuby doesn't add the var_name
        if (code.is_cpp())
        {
            code.Comma().Str("&").Str(var_name);
        }
        if (code.is_ruby() && code.back() == '(')
        {
            code.pop_back();
        }
        else
        {
            code << ')';
        }
        code.EndFunction();
    }
    else
    {
        if (validator_type == "wxFloatingPointValidator")
        {
            if (node->as_int(prop_precision) > 0)
            {
                code.Add(prop_precision).Comma();
            }
        }

        // wxRuby doesn't add the var_name
        if (code.is_cpp())
        {
            code.Str("&").Str(var_name);
        }

        if (style.contains("wxNUM_"))
        {
            wxue::string num_styles;
            for (const auto& iter: styles)
            {
                if (iter.starts_with("wxNUM_"))
                {
                    if (!num_styles.empty())
                    {
                        num_styles << '|';
                    }
                    num_styles << iter.ToStdString();
                }
            }
            if (code.is_cpp())
            {
                code.Comma();
            }
            code.Add(num_styles);
        }
        if (code.is_ruby() && code.back() == '(')
        {
            code.pop_back();
        }
        else
        {
            code << ')';
        }
        code.EndFunction();
    }
    if (validator_type == "wxIntegerValidator" || validator_type == "wxFloatingPointValidator")
    {
        if (node->HasValue(prop_minValue))
        {
            if (code.is_cpp())
            {
                code.Eol()
                    .Str("wxStaticCast(")
                    .NodeName()
                    .Str("->GetValidator(), ")
                    .Str(validator_type);
                if (validator_type == "wxIntegerValidator")
                {
                    code.Str("<").Str(data_type).Str(">");
                }
                code.Str(")->SetMin(").Add(prop_minValue).Str(");");
            }
            else if (code.is_ruby())
            {
                code.Eol().NodeName().Str(".get_validator.set_min(").Add(prop_minValue).Str(")");
            }
        }
        if (node->HasValue(prop_maxValue))
        {
            if (code.is_cpp())
            {
                code.Eol()
                    .Str("wxStaticCast(")
                    .NodeName()
                    .Str("->GetValidator(), ")
                    .Str(validator_type);
                if (validator_type == "wxIntegerValidator")
                {
                    code.Str("<").Str(data_type).Str(">");
                }
                code.Str(")->SetMax(").Add(prop_maxValue).Str(");");
            }
            else if (code.is_ruby())
            {
                code.Eol().NodeName().Str(".get_validator.set_max(").Add(prop_maxValue).Str(")");
            }
        }
    }
}

// Generates code for any class inheriting from wxTopLevelWindow -- this will generate everything
// needed to set the window's icon.

wxue::string GenerateIconCode(const wxue::string& description)
{
    wxue::string code;

    if (description.empty())
    {
        return code;
    }

    wxue::ViewVector parts(description, BMP_PROP_SEPARATOR, wxue::TRIM::both);

    if (parts.size() < 2 || parts[IndexImage].empty())
    {
        return code;
    }

    if (parts[IndexType] == "XPM")
    {
        // In theory, we could create an alpha channel using black as the transparency, but it just
        // doesn't make sense for the user to be using XPM files as an icon.
        code << "// XPM files do not contain an alpha channel and cannot be used as an icon.";
        return code;
    }

    if (parts[IndexType].contains("Art"))
    {
        wxue::string art_id(parts[IndexArtID]);
        wxue::string art_client;
        if (auto pos = art_id.find('|'); wxue::is_found(pos))
        {
            art_client = art_id.subview(pos + 1);
            art_id.erase(pos);
        }

        code << "SetIcon(wxArtProvider::GetBitmapBundle(" << art_id << ", ";
        // Note that current documentation states that the client is required, but the header file
        // says otherwise
        if (!art_client.empty())
        {
            code << art_client;
        }
        code << ").GetIconFor(this));\n";
    }
    else if (description.starts_with("SVG"))
    {
        EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]);
        if (!embed)
        {
            FAIL_MSG(wxue::string() << description << " not embedded!")
            return code;
        }

        const wxSize svg_size = GetSizeInfo(parts[IndexSize]);

        const wxue::StringVector bundle_parts(description, BMP_PROP_SEPARATOR, wxue::TRIM::both);
        if (auto function_name = ProjectImages.GetBundleFuncName(description);
            !function_name.empty())
        {
            code << "SetIcon(" << function_name;
        }
        else if (const wxue::string common_name = CommonArtHeaderBundleName(&bundle_parts);
                 !common_name.empty())
        {
            // The project's common_art_header provides the bundle function for this SVG.
            code << "SetIcon(" << common_name;
        }
        else
        {
            const wxue::string name = "wxue_img::" + embed->base_image().array_name;
            code << "SetIcon(wxueBundleSVG(" << name << ", "
                 << (to_size_t) (embed->base_image().array_size & 0xFFFFFFFF) << ", ";
            code << (to_size_t) (embed->base_image().array_size >> 32) << ", wxSize(" << svg_size.x
                 << ", " << svg_size.y << "))";
        }

        code << ".GetIconFor(this));\n";
        return code;
    }
    else
    {
        if (const auto* bundle = ProjectImages.GetPropertyImageBundle(description); bundle)
        {
            if (bundle->lst_filenames.size() == 1)
            {
                wxue::string name(bundle->lst_filenames[0].filename());
                name.remove_extension();
                std::ignore = name.Replace(".", "_", true);  // fix wxFormBuilder header files

                bool is_icon_file = false;
                if (parts[IndexType].starts_with("Embed"))
                {
                    EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[0]);
                    if (embed)
                    {
                        name = "wxue_img::" + embed->base_image().array_name;
                        is_icon_file = (embed->base_image().type == wxBITMAP_TYPE_ICO ||
                                        embed->base_image().type == wxBITMAP_TYPE_CUR);
                    }
                }

                if (is_icon_file)
                {
                    // Keep every icon size in the file so the window can pick the size that
                    // matches the current DPI.
                    code << "SetIcons(wxueIcons(" << name << ", sizeof(" << name << ")));\n";
                }
                else
                {
                    code << "SetIcon(wxBitmapBundle::FromBitmap(wxueImage(";
                    code << name << ", sizeof(" << name << ")))";
                    code << ".GetIconFor(this));\n";
                }
            }
            else
            {
                code << "{\n\twxIconBundle icon_bundle;\n\twxIcon icon;\n";
                for (const auto& iter: bundle->lst_filenames)
                {
                    wxue::string name(iter.filename());
                    name.remove_extension();
                    std::ignore = name.Replace(".", "_", true);  // fix wxFormBuilder header files
                    if (parts[IndexType].starts_with("Embed"))
                    {
                        EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(iter);
                        if (embed)
                        {
                            name = "wxue_img::" + embed->base_image().array_name;
                        }
                    }
                    code << "\ticon.CopyFromBitmap(wxueImage(" << name << ", sizeof(" << name
                         << ")));\n";
                    code << "\ticon_bundle.AddIcon(icon);\n";
                }
                code << "\tSetIcons(icon_bundle);\n}\n";
            }
        }
        else
        {
            FAIL_MSG(wxue::string(description) << " was not converted to a bundle ahead of time!")
            return code;
        }
    }

    return code;
}

// This is called to add a tool to wxToolBar, wxAuiToolBar or wxRibbonToolBar
void GenToolCode(Code& code)
{
    const Node* node = code.node();
    code.Eol(eol_if_needed);
    bool need_variable_result =
        (node->HasValue(prop_var_name) &&
         ((node->as_string(prop_class_access) != "none") || node->is_Gen(gen_tool_dropdown) ||
          (node->is_Gen(gen_auitool) &&
           node->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL")));

    if (node->as_bool(prop_disabled) ||
        (node->as_string(prop_id) == "wxID_ANY" && node->get_InUseEventCount()))
    {
        code.AddAuto().NodeName();
        code += " = ";
        need_variable_result = false;  // make certain we don't add this again
    }

    if (need_variable_result)
    {
        if (node->is_Local())
        {
            code.AddIfCpp("auto* ");
        }
        code.NodeName().Add(" = ");
    }

    if (node->is_Parent(gen_wxToolBar) || node->is_Parent(gen_wxAuiToolBar))
    {
        code.ParentName().Function("AddTool(").as_string(prop_id).Comma();
    }
    else
    {
        if (code.is_python())
        {
            code += "self.";
        }
        code.Add("AddTool(").as_string(prop_id).Comma();
    }

    code.QuotedString(prop_label).Comma();

    if (!code.HasValue(prop_bitmap))
    {
        code.Add("wxNullBitmap");
    }
    else
    {
        wxue::StringVector parts(node->as_string(prop_bitmap), BMP_PROP_SEPARATOR,
                                 wxue::TRIM::both);

        if (parts.size() <= 1 || parts[IndexImage].empty())
        {
            code.Add("wxNullBitmap");
        }
        else
        {
            code.GenerateBundleParameter(parts);
        }
    }

    if (!node->HasValue(prop_tooltip) && !node->HasValue(prop_statusbar))
    {
        if (node->is_Gen(gen_tool_dropdown))
        {
            code.Comma().Add("wxEmptyString").Comma().Add("wxITEM_DROPDOWN");
        }
        else if (node->as_string(prop_kind) != "wxITEM_NORMAL")
        {
            code.Comma().Add("wxEmptyString").Comma().as_string(prop_kind);
        }
    }

    else if (node->HasValue(prop_tooltip) && !node->HasValue(prop_statusbar))
    {
        code.Comma().QuotedString(prop_tooltip);
        if (node->is_Gen(gen_tool_dropdown))
        {
            code.Comma().Add("wxITEM_DROPDOWN");
        }
        else if (node->as_string(prop_kind) != "wxITEM_NORMAL")
        {
            code.Comma().as_string(prop_kind);
        }
    }

    else if (node->HasValue(prop_statusbar))
    {
        code.Comma().Add("wxNullBitmap").Comma().as_string(prop_kind).Comma();

        code.QuotedString(prop_tooltip).Comma().QuotedString(prop_statusbar);
        if (node->is_Gen(gen_auitool))
        {
            code.Comma();
            code.AddIfCpp("nullptr");
            code.AddIfPython("None");
            code.AddIfRuby("nil");
        }
    }
    code.EndFunction();
}

bool BitmapList(Code& code, const GenEnum::PropName prop)
{
    const Node* node = code.node();  // for convenience
    // Note that Ruby always uses a function, and therefore has no need for a list
    if (!node->HasValue(prop) || code.is_ruby())
    {
        return false;
    }

    const wxue::string& description = node->as_string(prop);
    wxue::ViewVector parts(description, BMP_PROP_SEPARATOR, wxue::TRIM::both);

    if (parts[IndexImage].empty() || parts[IndexType].contains("Art") ||
        parts[IndexType].contains("SVG"))
    {
        return false;
    }

    const ImageBundle* bundle = ProjectImages.GetPropertyImageBundle(description);

    if (!bundle || bundle->lst_filenames.size() < 3)
    {
        return false;
    }

    // If we get here, then the bitmaps need to be put into a vector

    const bool is_xpm = (parts[IndexType] == "XPM");

    if (code.is_python())
    {
        const wxue::string path = MakePythonPath(code.node());

        code += "bitmaps = [ ";
        bool needs_comma = false;
        for (const auto& iter: bundle->lst_filenames)
        {
            if (needs_comma)
            {
                code.UpdateBreakAt();
                code.Comma(false).Eol().Tab(3);
            }
            wxue::string name(iter);
            name.make_absolute();
            name.make_relative(path);
            name.backslashestoforward();

            code.Str("wxBitmap(").QuotedString(name);
            if (is_xpm)
            {
                code.Comma().Str("wx.BITMAP_TYPE_XPM");
            }
            code += ")";
            needs_comma = true;
        }
        code += " ]\n";
        code.UpdateBreakAt();

        return true;
    }

    //////////////// C++ code starts here ////////////////
    const bool use_lambda = (node->HasValue(prop_var_name) &&
                             (node->is_Gen(gen_tool_dropdown) ||
                              (node->is_Gen(gen_auitool) && node->as_string(prop_initial_state) !=
                                                                "wxAUI_BUTTON_STATE_NORMAL")));

    if (use_lambda)
    {
        code.Str("auto make_").NodeName() << "_bundle = [&]() -> wxBitmapBundle";
    }
    code.OpenBrace();
    if (UseStdContainers())
    {
        code.Add("std::vector<wxBitmap> bitmaps;");
    }
    else
    {
        code.Add("wxVector<wxBitmap> bitmaps;");
    }

    for (const auto& iter: bundle->lst_filenames)
    {
        wxue::string name(iter.filename());
        name.remove_extension();
        if (is_xpm)
        {
            code.Eol().Str("bitmaps.push_back(wxImage(") << name << "_xpm));";
        }
        else
        {
            std::ignore = name.Replace(".", "_", true);  // fix wxFormBuilder header files
            if (parts[IndexType].starts_with("Embed"))
            {
                EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(iter);
                if (embed)
                {
                    name = "wxue_img::" + embed->base_image().array_name;
                }
            }
            code.Eol().Str("bitmaps.push_back(wxueImage(") << name << ", sizeof(" << name << ")));";
        }
    }
    code.Eol();

    if (use_lambda)
    {
        code.Str("return wxBitmapBundle::FromBitmaps(bitmaps);").CloseBrace();
        code.pop_back();  // remove the linefeed
        code.Str(";").Eol();
    }

    return true;
}

void OnGenerateSingleLanguage(GenLang language)
{
    Node* form = wxGetMainFrame()->getSelectedNode();
    if (form && !form->is_Form())
    {
        form = form->get_Form();
    }
    if (!form)
    {
        wxMessageBox("You must select a form before you can generate code.", "Code Generation");
        return;
    }

    GenResults results;
    results.SetNodes(form);
    results.SetLanguages(language);
    results.SetMode(GenResults::Mode::generate_and_write);
    std::ignore = results.Generate();

    wxue::string msg;
    if (!results.GetUpdatedFiles().empty())
    {
        if (results.GetUpdatedFiles().size() == 1)
        {
            msg << "1 file was updated";
        }
        else
        {
            msg << results.GetUpdatedFiles().size() << " files were updated";
        }
        msg << '\n';
    }
    else
    {
        msg << "Generated file is current";
    }

    if (!results.GetMsgs().empty())
    {
        for (const auto& iter: results.GetMsgs())
        {
            msg << '\n';
            msg << iter;
        }
    }

    wxMessageBox(msg, wxue::string() << GenLangToString(language) << " Code Generation",
                 wxOK | wxICON_INFORMATION);
}
