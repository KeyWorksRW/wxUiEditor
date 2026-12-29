/////////////////////////////////////////////////////////////////////////////
// Purpose:   Common component functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-30-2026]

#include <algorithm>
#include <array>

#include <wx/artprov.h>

#include "gen_common.h"

#include "ffi_names.h"        // NodeVarName, MakeIdentifier, GetRustFormVar
#include "file_codewriter.h"  // FileCodeWriter -- Class to write code to disk
#include "gen_base.h"         // BaseCodeGenerator::CollectIDs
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

// Resolves a form-local named id (id="tool1") to the numeric expression the form's id table
// assigns it. Returns an empty string for a wx constant or an explicit numeric assignment.
[[nodiscard]] static std::string GetFfiNamedIdExpression(Node* node, GenLang language);

void GenGoWindowIdArg(Code& code)
{
    // id: Add() translates wxID_ANY to wx.ID_ANY for Go.
    code.Comma();
    if (code.HasValue(prop_id))
    {
        const std::string named_id(GetFfiNamedIdExpression(code.node(), GenLang::go));
        if (!named_id.empty())
        {
            code.Str(named_id);
            return;
        }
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
    // Every generated Go local uses FfiLocalName(), which is what the fixture ConstructionCode()
    // emits as `NAME := wx.NewXxx(...)` and what the whole form references afterwards.
    const std::string sizer_name(FfiLocalName(sizer, GenLang::go));
    const std::string item_name(FfiLocalName(item, GenLang::go));
    const std::string flags_name = item_name + "Flags";

    // flags := wx.NewSizerFlags(proportion)
    const std::string proportion = std::to_string(item->as_int(prop_proportion));
    Code flags(item, GenLang::go);
    flags.Str(flags_name).Str(" := wx.NewSizerFlags(").Str(proportion).Str(")");
    source->writeLine(flags);

    // The flag chain terminals are separate statements: flags.Expand(), flags.Border(wx.ALL).
    // The alignment comes from prop_alignment (the same precedence rule Code::ProcessAlignmentFlags
    // applies), followed by the prop_flags bits.
    const std::string alignment = item->as_string(prop_alignment);
    if (!alignment.empty())
    {
        const bool center_h = alignment.contains("wxALIGN_CENTER_HORIZONTAL");
        const bool center_v = alignment.contains("wxALIGN_CENTER_VERTICAL");
        if (center_h && center_v)
        {
            source->writeLine(std::string(flags_name) + ".Centre()");
        }
        else if (center_h)
        {
            source->writeLine(std::string(flags_name) + ".CentreHorizontal()");
        }
        else if (center_v)
        {
            source->writeLine(std::string(flags_name) + ".CentreVertical()");
        }
        else if (alignment.contains("wxALIGN_CENTER"))
        {
            source->writeLine(std::string(flags_name) + ".Centre()");
        }
        if (alignment.contains("wxALIGN_LEFT"))
        {
            source->writeLine(std::string(flags_name) + ".Left()");
        }
        else if (alignment.contains("wxALIGN_RIGHT"))
        {
            source->writeLine(std::string(flags_name) + ".Right()");
        }
        if (alignment.contains("wxALIGN_TOP"))
        {
            source->writeLine(std::string(flags_name) + ".Top()");
        }
        else if (alignment.contains("wxALIGN_BOTTOM"))
        {
            source->writeLine(std::string(flags_name) + ".Bottom()");
        }
    }
    const std::string flags_str = item->as_string(prop_flags);
    if (flags_str.contains("wxEXPAND"))
    {
        source->writeLine(std::string(flags_name) + ".Expand()");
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
                        // gofmt puts spaces around `|` when the expression is the sole argument of
                        // a call, but compacts it when the call takes other arguments too.
                        sides += " | ";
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
                // BorderSize takes two arguments, so gofmt keeps the mask compact.
                std::string compact_sides(sides);
                size_t compact_pos = compact_sides.find(" | ");
                while (compact_pos != std::string::npos)
                {
                    compact_sides.replace(compact_pos, 3, "|");
                    compact_pos = compact_sides.find(" | ");
                }
                call = std::string(flags_name) + ".BorderSize(" + compact_sides + ", " +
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
        // kwxTypeScript exports SHAPED but no FIXED_MINSIZE constant (kwx_constants_gen.ts), and
        // the sizer calls take a plain numeric flag (wxSizer_gen.ts:105). Translate that one token
        // to its wxWidgets mask (wx/defs.h: wxFIXED_MINSIZE = 0x8000) and let Code::Add() handle
        // the rest.
        const wxue::ViewVector parts(item->as_string(prop_flags), "|", wxue::TRIM::both);
        for (const auto& part: parts)
        {
            if (part.empty())
            {
                continue;
            }
            if (!flags.empty())
            {
                flags.Str(" | ");
            }
            if (part.is_sameas("wxFIXED_MINSIZE"))
            {
                flags.Str("0x8000");
            }
            else
            {
                flags.Add(part);
            }
        }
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
    const std::string sizer_name(FfiLocalName(sizer, GenLang::typescript));
    const std::string item_name(FfiLocalName(item, GenLang::typescript));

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

std::string GetFfiWxConstant(const Code& code, std::string_view wx_name)
{
    std::string_view name = wx_name;
    if (name.starts_with("wx") && name.size() > 2)
    {
        name.remove_prefix(2);
    }
    return code.FfiConstant(name);
}

// A node id that is neither a wx constant (wxID_ANY) nor an explicit numeric assignment
// (id="NAME=number") names a form-local constant (id="tool1"). The C++ emitter declares that
// name in the form's id enum (`tool1 = wxID_HIGHEST + 1`), and the Python and Ruby writers emit
// the same table -- no kwxFFI lane writes any id table, so the bare name resolves to nothing.
// The name is resolved here to the number the form's own table assigns it: the 1-based index
// of the name in the sorted id set CollectIDs() builds, added to the bound ID_HIGHEST constant
// (wx.ID_HIGHEST Go/LuaJIT, ID_HIGHEST TypeScript, KwxFFI.ID_HIGHEST() Julia, wxID_HIGHEST()
// Fortran, constants::ID_HIGHEST() Rust). Returns an empty string for any id the form's table
// does not name, which the callers treat as a wx constant.
[[nodiscard]] static std::string GetFfiNamedIdExpression(Node* node, GenLang language)
{
    if (!node->HasValue(prop_id))
    {
        return {};
    }
    const std::string raw_id(node->as_string(prop_id));
    if (raw_id.empty() || raw_id.starts_with("wxID_") || raw_id.find('=') != std::string::npos)
    {
        return {};
    }

    Node* form = node->get_Form();
    if (form == nullptr)
    {
        return {};
    }

    std::set<std::string> enum_ids;
    std::set<std::string> const_ids;
    BaseCodeGenerator::CollectIDs(form, enum_ids, const_ids);
    const std::set<std::string>::const_iterator entry = enum_ids.find(raw_id);
    if (entry == enum_ids.end())
    {
        return {};
    }

    int offset = 0;
    for (std::set<std::string>::const_iterator iter = enum_ids.begin(); iter != entry; ++iter)
    {
        ++offset;
    }
    const Code id_code(node, language);
    return id_code.FfiConstant("ID_HIGHEST") + " + " + std::to_string(offset + 1);
}

std::string GetRustRectFromNode(const Node* node)
{
    const wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize)
    {
        return "wx::support::Rect::default()";
    }
    return "wx::support::Rect { x: -1, y: -1, width: " + std::to_string(size.x) +
           ", height: " + std::to_string(size.y) + " }";
}

void GenRustWindowXywh(Code& code)
{
    const Node* node = code.node();

    // Position: -1, -1 signals the default position to the wrapper factory (the short `new`
    // constructors forward the four integers straight to the C create call).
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

    // Size: a child control with no explicit size falls back to its minimum_size so it is not
    // constructed at zero size.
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
}

// kwxRust exposes its constants as zero-argument functions in `wx::constants` (ID_ANY(),
// VERTICAL(), EXPAND()). A wx flag value such as "wxEXPAND" or "wxVSCROLL|wxHSCROLL" is split at
// the '|' and each piece is rewritten with Code::FfiConstant(). FIXED_MINSIZE has no accessor, so
// its wxWidgets mask (0x8000) is emitted directly. Returns "0" when no flag is set.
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
        if (name == "FIXED_MINSIZE")
        {
            expression += "0x8000";
            continue;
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
    // sentinel rather than the raw handle. The short builder (`Frame::new`) hardcodes style 0
    // (kwxRust/wx/src/frame.rs:154), which strips wxCAPTION|wxSYSTEM_MENU|wxCLOSE_BOX|RESIZE_BORDER
    // and yields a caption-less WS_POPUP window, so every form uses `new_full` with an explicit id,
    // Rect and style -- the form kwxRust's own samples construct. prop_pos is not expressed by
    // either builder for the kwx languages (the TS/Go factories also pass -1, -1), so it stays
    // unreported rather than being claimed here.
    const wxSize size = node->as_wxSize(prop_size);
    const bool has_real_id = code.HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY";

    // new_full(&NO_PARENT, id, title, Rect { x, y, width, height }, style)
    code.Str("::new_full(&NO_PARENT, ");
    if (has_real_id)
    {
        code.Str(GetRustIdExpression(node));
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
    const std::string sizer_name(FfiLocalName(sizer, GenLang::rust));
    const std::string item_name(FfiLocalName(item, GenLang::rust));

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
        // wxFIXED_MINSIZE has no accessor in kwxJulia's KwxFFI constants; its wxWidgets mask is
        // 0x8000, the same mapping the Rust flag emitter uses.
        if (name == "FIXED_MINSIZE")
        {
            expression += "0x8000";
            continue;
        }
        const Code constant(node, GenLang::julia);
        expression += constant.FfiConstant(name);
    }
    return expression;
}

// Returns the literal number of an explicit numeric id assignment (id="NAME=number"), or an empty
// string when the raw id has no numeric suffix. Shared by the Julia and Fortran id emitters.
static std::string GetJuliaNumericIdFromProp(std::string_view raw_id)
{
    const size_t equal_pos = raw_id.find('=');
    if (equal_pos == std::string_view::npos)
    {
        return {};
    }
    std::string_view numeric = raw_id.substr(equal_pos + 1);
    while (!numeric.empty() && wxue::is_whitespace(numeric.front()))
    {
        numeric.remove_prefix(1);
    }
    while (!numeric.empty() && wxue::is_whitespace(numeric.back()))
    {
        numeric.remove_suffix(1);
    }
    if (numeric.empty() || !std::ranges::all_of(numeric,
                                                [](char character)
                                                {
                                                    return character >= '0' && character <= '9';
                                                }))
    {
        return {};
    }
    return std::string(numeric);
}

std::string GetJuliaIdExpression(Node* node)
{
    std::string raw_id;
    if (node->HasValue(prop_id))
    {
        raw_id = node->as_string(prop_id);
    }
    else
    {
        raw_id = "wxID_ANY";
    }
    // An explicit numeric assignment (id="NAME=number") emits the literal number -- the generated
    // form has no header defining the sample's id constants.
    const std::string numeric_id = GetJuliaNumericIdFromProp(raw_id);
    if (!numeric_id.empty())
    {
        return numeric_id;
    }
    // A form-local named id (id="tool1") has no binding constant; resolve it to the number the
    // form's own id table assigns it.
    const std::string named_id = GetFfiNamedIdExpression(node, GenLang::julia);
    if (!named_id.empty())
    {
        return named_id;
    }
    std::string id_name(raw_id);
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
    // Every generated Julia local is named by FfiLocalName(), which is what the fixture
    // ConstructionCode() emits as `NAME = wxXxx(...)` and what the rest of the form references
    // afterwards. MakeIdentifier() must not be used here: it would respell deltaSizer as
    // delta_sizer, which no construction line declares.
    const std::string sizer_name(FfiLocalName(sizer, GenLang::julia));
    const std::string item_name(FfiLocalName(item, GenLang::julia));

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
    std::string raw_id;
    if (node->HasValue(prop_id))
    {
        raw_id = node->as_string(prop_id);
    }
    else
    {
        raw_id = "wxID_ANY";
    }
    // An explicit numeric assignment (id="NAME=number") emits the literal number -- the generated
    // form has no header defining the sample's id constants.
    const std::string numeric_id = GetJuliaNumericIdFromProp(raw_id);
    if (!numeric_id.empty())
    {
        return numeric_id;
    }
    // A form-local named id (id="tool1") has no binding constant; resolve it to the number the
    // form's own id table assigns it.
    const std::string named_id = GetFfiNamedIdExpression(node, GenLang::fortran);
    if (!named_id.empty())
    {
        return named_id;
    }
    std::string id_name(raw_id);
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
    const std::string sizer_name(FfiLocalName(sizer, GenLang::fortran));
    const std::string item_name(FfiLocalName(item, GenLang::fortran));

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
        // kwxLuaJIT's kwxffi_constants_gen.lua exports no FIXED_MINSIZE accessor; its
        // wxWidgets mask is 0x8000, the same mapping the Julia and Rust flag emitters use.
        if (name == "FIXED_MINSIZE")
        {
            expression += "0x8000";
            continue;
        }
        const Code constant(node, GenLang::luajit);
        expression += constant.FfiConstant(name);
    }
    return expression;
}

// Returns the literal number of an explicit numeric id assignment (id="NAME=number"), or an empty
// string when the raw id has no numeric suffix.
static std::string GetLuaJITNumericIdFromProp(std::string_view raw_id)
{
    const size_t equal_pos = raw_id.find('=');
    if (equal_pos == std::string_view::npos)
    {
        return {};
    }
    std::string_view numeric = raw_id.substr(equal_pos + 1);
    while (!numeric.empty() && wxue::is_whitespace(numeric.front()))
    {
        numeric.remove_prefix(1);
    }
    while (!numeric.empty() && wxue::is_whitespace(numeric.back()))
    {
        numeric.remove_suffix(1);
    }
    if (numeric.empty() || !std::ranges::all_of(numeric,
                                                [](char character)
                                                {
                                                    return character >= '0' && character <= '9';
                                                }))
    {
        return {};
    }
    return std::string(numeric);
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
    // An explicit numeric assignment (id="NAME=number") emits the literal number -- the generated
    // form has no table defining the sample's id constants.
    const std::string numeric_id = GetLuaJITNumericIdFromProp(id_name);
    if (!numeric_id.empty())
    {
        return numeric_id;
    }
    // A form-local named id (id="tool1") has no binding constant; resolve it to the number the
    // form's own id table assigns it.
    const std::string named_id = GetFfiNamedIdExpression(node, GenLang::luajit);
    if (!named_id.empty())
    {
        return named_id;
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

// ---- Shared kwxFFI window factory / method call spelling --------------------------------
//
// The factories below are the shapes the six bindings actually declare (checked against the
// binding-surface manifest), not the C++ constructor. Two of those shapes differ per language by a
// parameter the others do not have: the item-count argument. Go and Fortran pass the array only;
// Julia, LuaJIT, Rust and TypeScript pass a count followed by the raw pointer/handle.

void GenFfiWindowPosSize(Code& code)
{
    const Node* node = code.node();

    // Position: -1, -1 signals the default position to every factory.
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

    // Size: a child control with no explicit size falls back to its minimum_size so it is not
    // constructed at zero size; a form keeps -1, -1 so wxWidgets chooses the size.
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
}

std::string GetFfiFortranRibbonArtProviderModule(std::string_view provider_class)
{
    if (provider_class == "wxRibbonAUIArtProvider")
    {
        return "wx_ribbon_aui_art_provider";
    }
    return "wx_ribbon_msw_art_provider";
}

std::string GetFfiRibbonArtProviderClass(std::string_view theme)
{
    if (theme == "Generic")
    {
        return "wxRibbonAUIArtProvider";
    }
    if (theme == "MSW" || theme == "Default")
    {
        return "wxRibbonMSWArtProvider";
    }
    return {};
}

void GenFfiRibbonArtProvider(Code& code, std::string_view provider_class)
{
    const GenLang language = code.get_language();
    const std::string provider_name(provider_class.substr(2));  // RibbonMSWArtProvider
    // The MSW constructor takes set_colour_scheme; the AUI one takes no argument
    // (src/ribbon_msw_art_provider.rs:55, src/ribbon_aui_art_provider.rs:56).
    const bool set_colour_scheme = provider_class == "wxRibbonMSWArtProvider";

    // Fortran's set_art_provider dummy is `class(wxribbonartprovider_t)`, which a function result
    // cannot satisfy, and Julia's provider wrapper carries an owned finalizer that would delete the
    // provider wxRibbonBar now owns (the compiled port disarms it, kwxJulia/samples/ribbon/
    // frame.jl:33), so both lanes materialize a local.
    const std::string art_local(FfiLocalName(code.node(), language) + "_art_provider");

    code.Eol(eol_if_needed);
    switch (language)
    {
        case GenLang::go:
            code.NodeName().Str(".SetArtProvider(wx.New").Str(provider_name).Str("Default(");
            if (set_colour_scheme)
            {
                code.Str("true");
            }
            code.Str(").Ptr())");
            break;

        case GenLang::julia:
            code.Str(art_local).Str(" = wx").Str(provider_name).Str("(");
            if (set_colour_scheme)
            {
                code.Str("true");
            }
            code.Str(")").Eol();
            GenFfiCall(code, { "wxRibbonBar", "SetArtProvider", "set_art_provider!" },
                       [&art_local](Code& call)
                       {
                           call.Str(art_local);
                       });
            code.Eol().Str(art_local).Str(".ptr = C_NULL");
            break;

        case GenLang::luajit:
            code.NodeName()
                .Str(":SetArtProvider(wx_classes.wx")
                .Str(provider_name)
                .Str(".CreateDefault(");
            if (set_colour_scheme)
            {
                code.Str("true");
            }
            code.Str("))");
            break;

        case GenLang::fortran:
            code.Str(art_local)
                .Str(" = ")
                .Str(GetFfiFortranRibbonArtProviderModule(provider_class))
                .Str("_create_default(");
            if (set_colour_scheme)
            {
                code.Str(".true.");
            }
            code.Str(")").Eol();
            GenFfiCall(code, { "wxRibbonBar", "SetArtProvider", "set_art_provider!" },
                       [&art_local](Code& call)
                       {
                           call.Str(art_local);
                       });
            break;

        case GenLang::rust:
            code.NodeName().Str(".set_art_provider(&").Str(provider_name).Str("::create_default(");
            if (set_colour_scheme)
            {
                code.Str("true");
            }
            code.Str("))").Str(code.get_traits().stmt_end);
            break;

        default:  // GenLang::typescript
            code.NodeName().Str(".SetArtProvider(createWx").Str(provider_name).Str("Default(");
            if (set_colour_scheme)
            {
                code.Str("true");
            }
            code.Str(")!.ptr)").Str(code.get_traits().stmt_end);
            break;
    }
}

// wxWidgets declares wxHLB_DEFAULT_STYLE and wxHLB_MULTIPLE in htmllbox.h (lines 201/202), but
// kwxGenerator exports neither in any binding -- all six surface manifests report them missing, so
// emitting either name fails to compile. Their L0 expansions are bound in every lane, so translate
// the alias: dropping the token instead would also drop wxHLB_MULTIPLE's multiple-selection bit.
//
// wxPG_DEFAULT_STYLE is the same kind of L0-only name: wxWidgets defines it as 0L
// (wx/propgrid/propgrid.h:313) and none of the six bindings exports it (every surface manifest
// reports it missing, which is why Go failed with `undefined: wx.PG_DEFAULT_STYLE`). It is the zero
// mask, so the token is dropped entirely rather than translated to another constant.
static std::string_view GetFfiFlagAlias(std::string_view flag)
{
    if (flag == "wxHLB_DEFAULT_STYLE")
    {
        return "wxBORDER_SUNKEN";
    }
    if (flag == "wxHLB_MULTIPLE")
    {
        return "wxLB_MULTIPLE";
    }
    if (flag == "wxPG_DEFAULT_STYLE")
    {
        return {};
    }
    return flag;
}

std::string GetFfiFlagExpression(const Code& code, std::string_view wx_flags)
{
    const GenLang language = code.get_language();

    // Resolve the L0-only aliases before any lane splits the mask, so the Fortran ior() path and
    // the `|`/`+` paths all see a constant the binding actually declares. An alias that resolves to
    // nothing (wxPG_DEFAULT_STYLE, the zero mask) is dropped from the mask; `has_alias` keeps the
    // fallback below from re-introducing the original spelling when every part was dropped.
    std::string resolved_flags;
    bool has_alias = false;
    const wxue::ViewVector alias_parts(wx_flags, "|", wxue::TRIM::both);
    for (const auto& part: alias_parts)
    {
        if (part.empty())
        {
            continue;
        }
        has_alias = true;
        const std::string_view resolved_part = GetFfiFlagAlias(part);
        if (resolved_part.empty())
        {
            continue;
        }
        if (!resolved_flags.empty())
        {
            resolved_flags += '|';
        }
        resolved_flags += resolved_part;
    }
    const std::string_view flags_view = has_alias ? std::string_view(resolved_flags) : wx_flags;

    // Fortran has no bitwise-or operator, so a mask is a nested ior() over constant functions.
    if (language == GenLang::fortran)
    {
        return GetFortranFlagExpression(code, flags_view);
    }

    // Lua has no bitwise-or operator either, and its constants are plain numbers, so a mask is a
    // sum. Every other FFI language has a real bitwise operator over its constant spelling.
    const std::string_view join = language == GenLang::luajit ? " + " : " | ";
    std::string expression;
    const wxue::ViewVector parts(flags_view, "|", wxue::TRIM::both);
    for (const auto& part: parts)
    {
        // Only a wx-prefixed token is a flag. A literal such as "0" (the default style every
        // factory is passed) must pass through untouched, and a non-wx token is a caller error.
        if (!part.starts_with("wx") || part.size() <= 2)
        {
            continue;
        }
        const std::string name(part.substr(2));
        if (!expression.empty())
        {
            expression += join;
        }
        // wxFIXED_MINSIZE has no accessor in kwxJulia's KwxFFI constants and none in kwxLuaJIT's
        // kwxffi_constants_gen.lua; its wxWidgets mask is 0x8000.
        if ((language == GenLang::julia || language == GenLang::luajit) && name == "FIXED_MINSIZE")
        {
            expression += "0x8000";
            continue;
        }
        expression += code.FfiConstant(name);
    }
    return expression;
}

std::string GetFfiFactoryStyle(const Code& code, std::string_view default_style)
{
    const Node* node = code.node();
    const GenLang language = code.get_language();
    std::string result;

    auto append_style = [&](std::string_view wx_flags)
    {
        const std::string piece = GetFfiFlagExpression(code, wx_flags);
        if (piece.empty() || piece == "0")
        {
            return;
        }
        if (result.empty())
        {
            result = piece;
        }
        else if (language == GenLang::fortran)
        {
            result = "ior(" + result + ", " + piece + ")";
        }
        else if (language == GenLang::luajit)
        {
            result += " + " + piece;
        }
        else
        {
            result += " | " + piece;
        }
    };

    // The caller's default is a wx control style ("wxLB_HSCROLL") or the literal "0". Only a
    // real wx constant may go through the flag parser -- "0" is already the empty mask.
    if (std::string_view(default_style).starts_with("wx"))
    {
        append_style(default_style);
    }
    if (node->HasValue(prop_style))
    {
        append_style(node->as_string(prop_style));
    }
    if (node->HasValue(prop_window_style))
    {
        append_style(node->as_string(prop_window_style));
    }
    // wxListView's mode is a style bit, and it is always spelled so the generated line states which
    // view is created -- `Style()` (code_pos_style.cpp) appends it unconditionally for the same
    // reason. wxLC_REPORT is the declaration default, so an unset property still names it.
    if (node->is_Gen(gen_wxListView))
    {
        const wxue::string& mode = node->as_string(prop_mode);
        append_style(mode.empty() ? std::string_view("wxLC_REPORT") : std::string_view(mode));
    }

    return result.empty() ? std::string("0") : result;
}

// gofmt compacts `|` inside a call that takes other arguments too, so a Go style mask passed as one
// argument of a multi-argument factory call must be emitted without spaces to stay gofmt-clean.
[[nodiscard]] static std::string CompactGoMask(const GenLang language, std::string mask)
{
    if (language != GenLang::go)
    {
        return mask;
    }
    size_t mask_pos = mask.find(" | ");
    while (mask_pos != std::string::npos)
    {
        mask.replace(mask_pos, 3, "|");
        mask_pos = mask.find(" | ");
    }
    return mask;
}

void GenFfiPickerStyleArg(Code& code, std::string_view wx_flags, FfiStyleWidth fortran_width,
                          FfiStyleWidth rust_width, bool typescript_bigint)
{
    // Only prop_style is expressed by the picker factories; they declare no window_style dummy.
    std::string expression = GetFfiFlagExpression(code, wx_flags);
    if (expression.empty())
    {
        expression = "0";
    }

    code.Comma();
    if (code.is_fortran())
    {
        // wx_radio_box.f90:116 declares `integer(c_int) :: style`, every other picker's dummy is
        // integer(c_long) (wx_date_picker_ctrl.f90:31). The constants are integer(c_int), so the
        // long lanes need the conversion -- the compiled port spells the same thing
        // (kwxFortran/samples/widgets/widgets_pages.f90:363).
        if (fortran_width == FfiStyleWidth::long_width)
        {
            code.Str("int(" + expression + ", kind=c_long)");
        }
        else
        {
            code.Str(expression);
        }
        return;
    }

    if (code.is_typescript())
    {
        // The TypeScript picker factories declare `style: bigint` (wxDatePickerCtrl_gen.ts:43);
        // createWxRadioBox declares `style: number` (wxRadioBox_gen.ts:200), so it takes the mask
        // unwrapped.
        if (typescript_bigint)
        {
            code.Str("BigInt(" + expression + ")");
        }
        else
        {
            code.Str(expression);
        }
        return;
    }

    if (rust_width == FfiStyleWidth::long_width && code.is_rust())
    {
        // A multi-piece mask must be parenthesized: `as` binds tighter than `|`, so without the
        // parens only the last accessor would be cast and the operands would no longer agree.
        if (expression.find(" | ") != std::string::npos)
        {
            code.Str("(" + expression + ") as std::os::raw::c_long");
        }
        else
        {
            code.Str(expression + " as std::os::raw::c_long");
        }
        return;
    }

    // Go, Julia and LuaJIT take the plain numeric mask.
    code.Str(CompactGoMask(code.get_language(), expression));
}

// Returns the literal number of an explicit numeric id assignment (id="NAME=number"), or an empty
// string when the raw id has no numeric suffix.
static std::string GetRustNumericIdFromProp(std::string_view raw_id)
{
    const size_t equal_pos = raw_id.find('=');
    if (equal_pos == std::string_view::npos)
    {
        return {};
    }
    std::string_view numeric = raw_id.substr(equal_pos + 1);
    while (!numeric.empty() && wxue::is_whitespace(numeric.front()))
    {
        numeric.remove_prefix(1);
    }
    while (!numeric.empty() && wxue::is_whitespace(numeric.back()))
    {
        numeric.remove_suffix(1);
    }
    if (numeric.empty() || !std::ranges::all_of(numeric,
                                                [](char character)
                                                {
                                                    return character >= '0' && character <= '9';
                                                }))
    {
        return {};
    }
    return std::string(numeric);
}

std::string GetRustIdExpression(Node* node)
{
    if (node->HasValue(prop_id))
    {
        const std::string raw_id(node->as_string(prop_id));
        const std::string numeric_id = GetRustNumericIdFromProp(raw_id);
        if (!numeric_id.empty())
        {
            return numeric_id;
        }
        // A form-local named id (id="tool1") has no binding constant; resolve it to the number
        // the form's own id table assigns it.
        const std::string named_id = GetFfiNamedIdExpression(node, GenLang::rust);
        if (!named_id.empty())
        {
            return named_id;
        }
        std::string id_name(raw_id);
        if (id_name.starts_with("wx"))
        {
            id_name.erase(0, 2);
        }
        const Code id_code(node, GenLang::rust);
        return id_code.FfiConstant(id_name);
    }
    const Code id_code(node, GenLang::rust);
    return id_code.FfiConstant("ID_ANY");
}

void GenFfiSetFocus(Code& code)
{
    if (code.is_fortran())
    {
        // call wx_window_set_focus(obj) -- receiver first, a subroutine (wx_window.f90:2256).
        code.Str("call wx_window_set_focus(").NodeName().EndFunction();
    }
    else if (code.is_julia())
    {
        // set_focus!(obj) -- the void call carries `!` (wxwindow_gen.jl:1555).
        code.Str("set_focus!(").NodeName().EndFunction();
    }
    else
    {
        // Go/TypeScript: obj.SetFocus(); LuaJIT: obj:SetFocus(); Rust: obj.set_focus().
        code.NodeName().Function("SetFocus(").EndFunction();
    }
}

void GenFfiWindowPosSizeArgs(Code& code)
{
    const Node* node = code.node();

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
}

void GenFfiPickerCtor(Code& code, std::string_view wx_class, FfiPickerArgs kind,
                      const std::function<void(Code&)>& emit_extra, std::string_view wx_flags,
                      const FfiPickerCtorOptions& options)
{
    Node* node = code.node();

    // The mashaling preamble (a materialized colour, a C string table) has to exist before the
    // construction statement that consumes it.
    if (options.emit_preamble)
    {
        options.emit_preamble(code);
    }

    // FfiPickerArgs::labeled_after_size puts the per-control arguments in the same slot as
    // after_size: after the geometry, before the style.
    const bool extra_after_size =
        kind == FfiPickerArgs::after_size || kind == FfiPickerArgs::labeled_after_size;

    // A labeled factory (wxRadioBox) takes its label between the id and the geometry; it is
    // emitted exactly as GenFfiWindowCtor spells it.
    const auto emit_label = [&]()
    {
        code.Comma();
        if (!node->HasValue(prop_label))
        {
            code.Str("\"\"");
            return;
        }
        if (options.typescript_wrapped_label && code.is_typescript())
        {
            // createWxRadioBox declares `text: string | Pointer` and frees the wxString it
            // creates for the call (wxRadioBox_gen.ts:200).
            code.Str("createWxString(").QuotedString(prop_label).Str(").ptr");
            return;
        }
        code.QuotedString(prop_label);
    };

    if (code.is_go())
    {
        // picker := wx.New<P>PickerCtrl(page.Ptr(), wx.ID_ANY, <extra>, x, y, w, h, <extra>, style)
        std::string factory = GetGoFactoryName(wx_class);
        if (!options.go_factory.empty())
        {
            factory = std::string(options.go_factory);
        }
        code.NodeName().Str(" := ").Str(factory).Str("(");
        code.Str(GetGoParentRef(node));
        GenGoWindowIdArg(code);
        if (kind == FfiPickerArgs::labeled_after_size)
        {
            emit_label();
        }
        if (kind == FfiPickerArgs::before_size)
        {
            emit_extra(code);
        }
        GenFfiWindowPosSizeArgs(code);
        if (extra_after_size)
        {
            emit_extra(code);
        }
        GenFfiPickerStyleArg(code, wx_flags, options.fortran_style_width, options.rust_style_width,
                             options.typescript_bigint_style);
        code.Str(")").Str(code.get_traits().stmt_end);
        if (options.emit_trailer)
        {
            options.emit_trailer(code);
        }
        return;
    }

    if (code.is_fortran())
    {
        // picker = wx_<class>_create(page, wxID_ANY(), <extra>, -1, -1, -1, -1, <extra>,
        //     int(wx<P>_DEFAULT_STYLE(), kind=c_long))
        std::string factory = MakeIdentifier(wx_class, GenLang::fortran) + "_create";
        if (!options.fortran_factory.empty())
        {
            factory = std::string(options.fortran_factory);
        }
        code.NodeName().Str(" = ").Str(factory).Str("(").Str(GetFortranParentRef(node));
        code.Comma().Str(GetFortranIdExpression(node));
        if (kind == FfiPickerArgs::labeled_after_size)
        {
            emit_label();
        }
        if (kind == FfiPickerArgs::before_size)
        {
            emit_extra(code);
        }
        GenFfiWindowPosSizeArgs(code);
        if (extra_after_size)
        {
            emit_extra(code);
        }
        GenFfiPickerStyleArg(code, wx_flags, options.fortran_style_width, options.rust_style_width,
                             options.typescript_bigint_style);
        code.Str(")");
        if (options.emit_trailer)
        {
            options.emit_trailer(code);
        }
        return;
    }

    if (code.is_julia())
    {
        // picker = wx<P>PickerCtrl(page, KwxFFI.ID_ANY(), <extra>, -1, -1, -1, -1, <extra>, style)
        std::string factory(wx_class);
        if (!options.julia_factory.empty())
        {
            factory = std::string(options.julia_factory);
        }
        if (!options.julia_prefix.empty())
        {
            // One Str() call: CheckLineLength() can insert a break inside the fragment it is
            // handed, so the assignment target, the GC.@preserve root list and the callee are one
            // string.
            const std::string node_name(FfiLocalName(node, GenLang::julia));
            code.AddAuto().Str(node_name + " = " + options.julia_prefix + factory + "(");
            code.Str(GetJuliaParentRef(node)).Comma().Str(GetJuliaIdExpression(node));
        }
        else
        {
            code.AddAuto().NodeName().Str(" = ").Str(factory).Str("(");
            code.Str(GetJuliaParentRef(node)).Comma().Str(GetJuliaIdExpression(node));
        }
        if (kind == FfiPickerArgs::labeled_after_size)
        {
            emit_label();
        }
        if (kind == FfiPickerArgs::before_size)
        {
            emit_extra(code);
        }
        GenFfiWindowPosSizeArgs(code);
        if (extra_after_size)
        {
            emit_extra(code);
        }
        GenFfiPickerStyleArg(code, wx_flags, options.fortran_style_width, options.rust_style_width,
                             options.typescript_bigint_style);
        code.Str(")");
        if (options.emit_trailer)
        {
            options.emit_trailer(code);
        }
        return;
    }

    if (code.is_luajit())
    {
        // local picker = wx_classes.wx<P>PickerCtrl.Create(page, wx.ID_ANY, <extra>, -1, -1, -1,
        //     -1, <extra>, style)
        std::string factory = "wx_classes." + std::string(wx_class) + ".Create";
        if (!options.luajit_factory.empty())
        {
            factory = std::string(options.luajit_factory);
        }
        code.AddAuto().NodeName().Str(" = ").Str(factory).Str("(");
        code.Str(GetLuaJITParentRef(node)).Comma().Str(GetLuaJITIdExpression(node));
        if (kind == FfiPickerArgs::labeled_after_size)
        {
            emit_label();
        }
        if (kind == FfiPickerArgs::before_size)
        {
            emit_extra(code);
        }
        GenFfiWindowPosSizeArgs(code);
        if (extra_after_size)
        {
            emit_extra(code);
        }
        GenFfiPickerStyleArg(code, wx_flags, options.fortran_style_width, options.rust_style_width,
                             options.typescript_bigint_style);
        code.Str(")");
        if (options.emit_trailer)
        {
            options.emit_trailer(code);
        }
        return;
    }

    if (code.is_rust())
    {
        // let picker = <Type>::new_full(&page, constants::ID_ANY(), <extra>, -1, -1, -1, -1,
        //     <extra>, style);  -- `new` drops the id and style, so new_full is always used.
        std::string factory = GetRustFactoryName(wx_class);
        if (!options.rust_factory.empty())
        {
            factory = std::string(options.rust_factory);
        }
        code.Str("let ").NodeName().Str(" = ").Str(factory);
        code.Str("::new_full(").Str(GetRustParentRef(node)).Comma();
        code.Str(GetRustIdExpression(node));
        if (kind == FfiPickerArgs::labeled_after_size)
        {
            emit_label();
        }
        if (kind == FfiPickerArgs::before_size)
        {
            emit_extra(code);
        }
        if (options.rust_rect_geometry)
        {
            // RadioBox::new_full takes a Rect, unlike every picker's four integers, so the
            // declared size (or a default Rect) is spelled from the same source the shared
            // pos/size helper reads (radio_box.rs:92).
            code.Comma();
            if (const wxSize size = node->as_wxSize(prop_size); size == wxDefaultSize)
            {
                code.Str("wx::support::Rect::default()");
            }
            else
            {
                code.Str("wx::support::Rect { x: -1, y: -1, width: ")
                    .itoa(size.x)
                    .Str(", height: ")
                    .itoa(size.y)
                    .Str(" }");
            }
        }
        else
        {
            GenFfiWindowPosSizeArgs(code);
        }
        if (extra_after_size)
        {
            emit_extra(code);
        }
        GenFfiPickerStyleArg(code, wx_flags, options.fortran_style_width, options.rust_style_width,
                             options.typescript_bigint_style);
        code.Str(")").Str(code.get_traits().stmt_end);
        if (options.emit_trailer)
        {
            options.emit_trailer(code);
        }
        return;
    }

    // TypeScript: const picker = createWx<P>PickerCtrl(page.ptr, ID_ANY, <extra>, -1, -1, -1, -1,
    //     <extra>, BigInt(style))!;  -- the factories declare `style: bigint` and return a nullable
    // wrapper, so the result is asserted non-null.
    std::string factory = GetTypeScriptFactoryName(wx_class);
    if (!options.typescript_factory.empty())
    {
        factory = std::string(options.typescript_factory);
    }
    code.Str("const ").NodeName().Str(" = ").Str(factory).Str("(");
    code.Str(GetTypeScriptParentRef(node)).Str(", ");
    if (node->HasValue(prop_id))
    {
        code.Add(prop_id);
    }
    else
    {
        code.Add("wxID_ANY");
    }
    if (kind == FfiPickerArgs::labeled_after_size)
    {
        emit_label();
    }
    if (kind == FfiPickerArgs::before_size)
    {
        emit_extra(code);
    }
    GenFfiWindowPosSizeArgs(code);
    if (extra_after_size)
    {
        emit_extra(code);
    }
    GenFfiPickerStyleArg(code, wx_flags, options.fortran_style_width, options.rust_style_width,
                         options.typescript_bigint_style);
    code.Str(")!").Str(code.get_traits().stmt_end);
    if (options.emit_trailer)
    {
        options.emit_trailer(code);
    }
}

// Rust constructs through `Type::new` / `Type::new_full`; the short builder drops the id, position,
// size and style, so it is only used when the node sets none of them.
static void EmitRustWindowCtor(Code& code, std::string_view wx_class, FfiCtorKind kind,
                               std::string_view default_style)
{
    Node* node = code.node();
    const std::string factory = GetRustFactoryName(wx_class);
    const wxSize size = node->as_wxSize(prop_size);
    const bool has_real_id = code.HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY";
    // The style is what actually has to survive: a wxListView's mode is a style bit and the C++
    // emitter always writes it, so the short builder (which drops the style) is only used when the
    // computed style is empty.
    const std::string style = GetFfiFactoryStyle(code, default_style);
    const bool needs_full = size != wxDefaultSize || has_real_id || style != "0";

    // Both arrays the rearrange factory takes are borrowed (`&impl WxArrayInt` /
    // `&impl WxArrayString`, rearrange_ctrl.rs:55/61). A temporary created in argument position
    // lives until the end of the enclosing statement, so `&ArrayInt::new()` is sound here and needs
    // no separate local.

    code.Str("let ").NodeName().Str(" = ").Str(factory);
    code.Str(needs_full ? "::new_full(" : "::new(");
    // The wrapper's parent argument must be the receiver object itself, not its pointer: the
    // kwxRust constructors take `&impl WxWindow` (gen_common.h GetRustParentRef), and a nested
    // call's `&Type::new()` temporary lives until the end of the statement.
    code.Str(GetRustParentRef(node));

    auto emit_id = [&]()
    {
        code.Comma().Str(GetRustIdExpression(node));
    };

    auto emit_rect = [&]()
    {
        code.Comma();
        if (size == wxDefaultSize)
        {
            code.Str("wx::support::Rect::default()");
        }
        else
        {
            code.Str("wx::support::Rect { x: -1, y: -1, width: ")
                .itoa(size.x)
                .Str(", height: ")
                .itoa(size.y)
                .Str(" }");
        }
    };

    if (!needs_full)
    {
        // new() takes only the arguments the type's short builder declares.
        switch (kind)
        {
            case FfiCtorKind::labeled_window:
                code.Comma();
                if (node->HasValue(prop_label))
                {
                    code.QuotedString(prop_label);
                }
                else
                {
                    code.Str("\"\"");
                }
                break;

            case FfiCtorKind::item_list:
                // ListBox/CheckListBox: new(parent, n, str) -- an empty list, filled by Append().
                code.Str(", 0, std::ptr::null_mut()");
                break;

            case FfiCtorKind::rearrange:
                // RearrangeCtrl: new(parent, order, items) -- empty arrays, filled below.
                code.Str(", &ArrayInt::new(), &ArrayString::new()");
                break;

            case FfiCtorKind::plain_window:
                break;
        }
        code.Str(")").Str(code.get_traits().stmt_end);
        return;
    }

    emit_id();
    if (kind == FfiCtorKind::labeled_window)
    {
        code.Comma();
        if (node->HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
    }
    emit_rect();
    if (kind == FfiCtorKind::item_list)
    {
        code.Str(", 0, std::ptr::null_mut()");
    }
    else if (kind == FfiCtorKind::rearrange)
    {
        code.Str(", &ArrayInt::new(), &ArrayString::new()");
    }
    code.Comma().Str(style);
    code.Str(")").Str(code.get_traits().stmt_end);
}

void GenFfiWindowCtor(Code& code, std::string_view wx_class, FfiCtorKind kind,
                      std::string_view default_style)
{
    Node* node = code.node();
    const GenLang language = code.get_language();

    if (language == GenLang::rust)
    {
        EmitRustWindowCtor(code, wx_class, kind, default_style);
        return;
    }

    // Every factory in these shapes takes a style as its last argument, so the statement always
    // ends with the generated call. `end_suffix` supplies the trailing ')'.
    const std::string_view end_suffix = language == GenLang::typescript ? ")!" : ")";

    // Exactly one of the three argument emitters is used, by the factory shape the caller named.
    [[maybe_unused]] auto emit_label = [&]()
    {
        code.Comma();
        if (node->HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
    };

    [[maybe_unused]] auto emit_item_args = [&]()
    {
        // Go and Fortran declare no count: their factory takes the string array itself
        // (listbox_gen.go:79 `str []string`, wx_list_box.f90:212 `arg_2(:)`). Julia, LuaJIT,
        // TypeScript and Rust declare the count first, then the pointer/handle.
        switch (language)
        {
            case GenLang::go:
                code.Str(", nil");
                break;

            case GenLang::julia:
                code.Str(", 0, C_NULL");
                break;

            case GenLang::luajit:
                code.Str(", 0, nil");
                break;

            case GenLang::typescript:
                code.Str(", 0, null");
                break;

            default:
                code.Str(", [character(len=1) ::]");
                break;
        }
    };

    // wxRearrangeList::Create dereferences both arrays -- it reads `items.size()`, then
    // `order[n]`/`items[idx]` (wxwidgets-src/src/common/rearrangectrl.cpp:55-66), so a null handle
    // or Julia's `nothing` is a null dereference inside wxWidgets rather than an empty array. The
    // factories' signatures accept those values, which is why the wrong form compiled and then
    // crashed at run time. Allocate real (empty) arrays, pass their handles, then free them -- the
    // form the compiled port uses (kwxGO/samples/widgets/pages3.go:192-201).
    [[maybe_unused]] auto get_rearrange_locals = [&]()
    {
        const std::string node_name(node->get_NodeName(language));
        // The two scratch locals are named from the node so several rearrange controls in one form
        // cannot collide. Go and TypeScript spell locals in camelCase; the other four in
        // snake_case.
        if (language == GenLang::go || language == GenLang::typescript)
        {
            return std::array<std::string, 2> { node_name + "Order", node_name + "Items" };
        }
        return std::array<std::string, 2> { node_name + "_order", node_name + "_items" };
    };

    [[maybe_unused]] auto emit_rearrange_prelude = [&]()
    {
        const auto [order_local, items_local] = get_rearrange_locals();
        code.Eol(eol_if_needed);
        switch (language)
        {
            case GenLang::go:
                // NewArrayInt()/NewArrayString() return an owned *ArrayInt/*ArrayString
                // (arrayint_gen.go:31, arraystring_gen.go:21).
                code.Str(order_local).Str(" := wx.NewArrayInt()").Eol();
                code.Str(items_local).Str(" := wx.NewArrayString()").Eol();
                break;

            case GenLang::julia:
                // wxArrayInt()/wxArrayString() are the zero-argument factories
                // (wxarrayint_gen.jl:10, wxarraystring_gen.jl:3); plain assignment, the same shape
                // gen_edit_listbox.cpp emits for its wxArrayString local.
                code.Str(order_local).Str(" = wxArrayInt()").Eol();
                code.Str(items_local).Str(" = wxArrayString()").Eol();
                break;

            case GenLang::luajit:
                // wx_classes.<Type>.Create() is the table constructor (wxarrayint_gen.lua:28).
                code.Str("local ").Str(order_local).Str(" = wx_classes.wxArrayInt.Create()").Eol();
                code.Str("local ")
                    .Str(items_local)
                    .Str(" = wx_classes.wxArrayString.Create()")
                    .Eol();
                break;

            default:  // GenLang::typescript
                code.Str("const ")
                    .Str(order_local)
                    .Str(" = createWxArrayInt()!")
                    .Str(code.get_traits().stmt_end)
                    .Eol();
                code.Str("const ")
                    .Str(items_local)
                    .Str(" = createWxArrayString()!")
                    .Str(code.get_traits().stmt_end)
                    .Eol();
                break;
        }
    };

    [[maybe_unused]] auto emit_rearrange_args = [&]()
    {
        // Fortran and Rust never reach here: Fortran is emitted by the dedicated block above and
        // Rust's builder already takes real `&ArrayInt::new()` / `&ArrayString::new()` temporaries.
        const auto [order_local, items_local] = get_rearrange_locals();
        switch (language)
        {
            case GenLang::go:
                // order/items are `unsafe.Pointer` (rearrangectrl_gen.go:21), so the handle is
                // .Ptr().
                code.Str(", ").Str(order_local).Str(".Ptr(), ").Str(items_local).Str(".Ptr()");
                break;

            case GenLang::julia:
                // Both dummies are `Union{wxArrayInt, Nothing}` / `Union{wxArrayStringBase,
                // Nothing}`; the wrapper itself is passed, not its .ptr (wxrearrangectrl_gen.jl:3).
                code.Str(", ").Str(order_local).Str(", ").Str(items_local);
                break;

            case GenLang::luajit:
                // Create() unwraps each argument with _H.ptr(order) (wxrearrangectrl_gen.lua:23).
                code.Str(", ").Str(order_local).Str(", ").Str(items_local);
                break;

            default:  // GenLang::typescript
                // The factory takes `Pointer` for both arrays (wxRearrangeCtrl_gen.ts:46).
                code.Str(", ").Str(order_local).Str(".ptr, ").Str(items_local).Str(".ptr");
                break;
        }
    };

    // Free the two scratch arrays once the control has copied them into its own m_order.
    [[maybe_unused]] auto emit_rearrange_epilogue = [&]()
    {
        const auto [order_local, items_local] = get_rearrange_locals();
        code.Eol();
        switch (language)
        {
            case GenLang::julia:
                // `free with Base.delete!` (wxarrayint_gen.jl:18, wxarraystring_gen.jl:152).
                code.Str("Base.delete!(").Str(order_local).Str(")").Eol();
                code.Str("Base.delete!(").Str(items_local).Str(")");
                break;

            case GenLang::luajit:
                // Colon call: `function M:Delete()` (wxarrayint_gen.lua:95).
                code.Str(order_local).Str(":Delete()").Eol();
                code.Str(items_local).Str(":Delete()");
                break;

            default:  // GenLang::go, GenLang::typescript
                code.Str(order_local).Str(".Delete()").Str(code.get_traits().stmt_end).Eol();
                code.Str(items_local).Str(".Delete()").Str(code.get_traits().stmt_end);
                break;
        }
    };

    // Fortran declares data before statements, and the rearrange factory's two dummies are
    // `class(wxarrayint_t)` / `class(wxarraystring_t)`. The two handles are declared alongside the
    // node's own derived type (gen_fortran.cpp CollectFortranTree) and are assigned here, on their
    // own lines, so the factory receives a plain derived-type handle.
    if (kind == FfiCtorKind::rearrange && language == GenLang::fortran)
    {
        const std::string node_name(FfiLocalName(node, GenLang::fortran));
        const std::string order_local = node_name + "_order";
        const std::string items_local = node_name + "_items";
        code.Str(order_local)
            .Str(" = wx_array_int_create()")
            .Eol()
            .Str(items_local)
            .Str(" = wx_array_string_create()")
            .Eol();
        code.NodeName()
            .Str(" = ")
            .Str(MakeIdentifier(wx_class, GenLang::fortran))
            .Str("_create(")
            .Str(GetFortranParentRef(node));
        code.Comma().Str(GetFortranIdExpression(node));
        GenFfiWindowPosSize(code);
        code.Comma().Str(order_local).Comma().Str(items_local);
        code.Comma().Str(GetFfiFactoryStyle(code, default_style));
        code.Str(")");
        return;
    }

    // The two scratch arrays must exist before the factory call and be freed after it, so the
    // rearrange shape brackets the construction statement instead of fitting inside one argument.
    if (kind == FfiCtorKind::rearrange)
    {
        emit_rearrange_prelude();
    }

    switch (language)
    {
        case GenLang::go:
            // listbox := wx.NewListBox(page.Ptr(), wx.ID_ANY, -1, -1, -1, -1, nil, 0)
            code.NodeName().Str(" := ").Str(GetGoFactoryName(wx_class)).Str("(");
            code.Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            break;

        case GenLang::julia:
            // listbox = wxListBox(page, KwxFFI.ID_ANY(), -1, -1, -1, -1, 0, C_NULL, 0)
            code.AddAuto().NodeName().Str(" = ").Str(wx_class).Str("(");
            code.Str(GetJuliaParentRef(node)).Comma().Str(GetJuliaIdExpression(node));
            break;

        case GenLang::luajit:
            // local listbox = wx_classes.wxListBox.Create(page, wx.ID_ANY, -1, -1, -1, -1, nil, 0)
            code.AddAuto().NodeName().Str(" = wx_classes.").Str(wx_class).Str(".Create(");
            code.Str(GetLuaJITParentRef(node)).Comma().Str(GetLuaJITIdExpression(node));
            break;

        case GenLang::fortran:
            // listbox = wx_list_box_create(page, wxID_ANY(), -1, -1, -1, -1,
            //     [character(len=1) ::], 0)
            code.NodeName()
                .Str(" = ")
                .Str(MakeIdentifier(wx_class, GenLang::fortran))
                .Str("_create(")
                .Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            break;

        default:  // GenLang::typescript
            // const listbox = createWxListBox(page.ptr, ID_ANY, -1, -1, -1, -1, 0, null, 0)!;
            code.Str("const ").NodeName().Str(" = ").Str(GetTypeScriptFactoryName(wx_class));
            code.Str("(").Str(GetTypeScriptParentRef(node)).Str(", ");
            if (node->HasValue(prop_id))
            {
                code.Add(prop_id);
            }
            else
            {
                code.Add("wxID_ANY");
            }
            break;
    }

    if (kind == FfiCtorKind::labeled_window)
    {
        emit_label();
    }

    GenFfiWindowPosSize(code);

    if (kind == FfiCtorKind::item_list)
    {
        emit_item_args();
    }
    else if (kind == FfiCtorKind::rearrange)
    {
        emit_rearrange_args();
    }
    // gofmt compacts `|` inside a multi-argument call, so the Go style mask is emitted compactly.
    code.Comma().Str(language == GenLang::go ?
                         CompactGoMask(language, GetFfiFactoryStyle(code, default_style)) :
                         GetFfiFactoryStyle(code, default_style));
    code.Str(end_suffix).Str(code.get_traits().stmt_end);

    if (kind == FfiCtorKind::rearrange)
    {
        emit_rearrange_epilogue();
    }
}

std::string_view GetFfiFortranItemLocal(std::string_view wx_class)
{
    // A wxToolBar member returns wxtoolbartoolbase_t, a wxAuiToolBar member wxauitoolbaritem_t.
    // Both are derived types that Fortran cannot discard, so each class owns its own fixed scratch
    // local (gen_fortran.cpp declares the one the form's calls need). The ribbon classes return
    // their own item wrapper in the same way (wx_ribbon_button_bar.f90:205,
    // wx_ribbon_gallery.f90:181).
    if (wx_class == "wxToolBar")
    {
        return FFI_FORTRAN_TOOLBAR_ITEM_LOCAL;
    }
    if (wx_class == "wxRibbonButtonBar")
    {
        return FFI_FORTRAN_RIBBON_BUTTON_ITEM_LOCAL;
    }
    if (wx_class == "wxRibbonGallery")
    {
        return FFI_FORTRAN_RIBBON_GALLERY_ITEM_LOCAL;
    }
    return FFI_FORTRAN_AUI_ITEM_LOCAL;
}

void GenFfiWindowCtorLongStyle(Code& code, std::string_view wx_class,
                               std::string_view default_style)
{
    Node* node = code.node();
    const GenLang language = code.get_language();
    const std::string style_mask = GetFfiFactoryStyle(code, default_style);

    switch (language)
    {
        case GenLang::go:
            // aui_tool_bar := wx.NewAuiToolBar(parent.Ptr(), wx.ID_ANY, -1, -1, -1, -1,
            //     wx.AUI_TB_DEFAULT_STYLE|wx.AUI_TB_PLAIN_BACKGROUND)
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName(wx_class))
                .Str("(")
                .Str(GetGoParentRef(node));
            GenGoWindowIdArg(code);
            GenFfiWindowPosSizeArgs(code);
            code.Comma()
                .Str(CompactGoMask(language, style_mask))
                .Str(")")
                .Str(code.get_traits().stmt_end);
            break;

        case GenLang::fortran:
            // aui_tool_bar = wx_aui_tool_bar_create(parent, wxID_ANY(), -1, -1, -1, -1,
            //     int(ior(wxAUI_TB_DEFAULT_STYLE(), wxAUI_TB_PLAIN_BACKGROUND()), kind=c_long))
            // The wrapper's style dummy is integer(c_long) (wx_aui_tool_bar.f90:146) while the
            // constants are integer(c_int), so the mask is converted.
            code.NodeName()
                .Str(" = ")
                .Str(MakeIdentifier(wx_class, GenLang::fortran))
                .Str("_create(")
                .Str(GetFortranParentRef(node));
            code.Comma().Str(GetFortranIdExpression(node));
            GenFfiWindowPosSizeArgs(code);
            code.Comma().Str("int(" + style_mask + ", kind=c_long)").Str(")");
            break;

        case GenLang::julia:
            // aui_tool_bar = wxAuiToolBar(parent, KwxFFI.ID_ANY(), -1, -1, -1, -1,
            //     KwxFFI.AUI_TB_DEFAULT_STYLE() | KwxFFI.AUI_TB_PLAIN_BACKGROUND())
            code.AddAuto().NodeName().Str(" = ").Str(wx_class).Str("(").Str(
                GetJuliaParentRef(node));
            code.Comma().Str(GetJuliaIdExpression(node));
            GenFfiWindowPosSizeArgs(code);
            code.Comma().Str(style_mask).Str(")");
            break;

        case GenLang::luajit:
            // local aui_tool_bar = wx_classes.wxAuiToolBar.Create(parent, wx.ID_ANY, -1, -1, -1,
            //     -1, wx.AUI_TB_DEFAULT_STYLE + wx.AUI_TB_PLAIN_BACKGROUND)
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.")
                .Str(wx_class)
                .Str(".Create(")
                .Str(GetLuaJITParentRef(node));
            code.Comma().Str(GetLuaJITIdExpression(node));
            GenFfiWindowPosSizeArgs(code);
            code.Comma().Str(style_mask).Str(")");
            break;

        case GenLang::rust:
            {
                // let aui_tool_bar = AuiToolBar::new_full(&parent, constants::ID_ANY(),
                //     Point { x: -1, y: -1 }, Size { width: -1, height: -1 },
                //     constants::AUI_TB_DEFAULT_STYLE() as std::os::raw::c_long);
                // The style dummy is c_long (src/aui_tool_bar.rs:71) while the constant accessors
                // yield i32, so the mask is cast; a multi-piece mask must be parenthesized because
                // `as` binds tighter than `|`.
                const wxPoint position = node->as_wxPoint(prop_pos);
                wxSize size = node->as_wxSize(prop_size);
                if (size == wxDefaultSize)
                {
                    size = node->as_wxSize(prop_minimum_size);
                }
                const int pos_x = position == wxDefaultPosition ? -1 : position.x;
                const int pos_y = position == wxDefaultPosition ? -1 : position.y;
                const int size_w = size == wxDefaultSize ? -1 : size.x;
                const int size_h = size == wxDefaultSize ? -1 : size.y;
                std::string rust_style = style_mask;
                if (rust_style.find(" | ") != std::string::npos)
                {
                    rust_style = "(" + rust_style + ") as std::os::raw::c_long";
                }
                else
                {
                    rust_style = rust_style + " as std::os::raw::c_long";
                }
                code.Str("let ")
                    .NodeName()
                    .Str(" = ")
                    .Str(GetRustFactoryName(wx_class))
                    .Str("::new_full(")
                    .Str(GetRustParentRef(node))
                    .Str(", ")
                    .Str(GetRustIdExpression(node))
                    .Str(", wx::support::Point { x: ")
                    .itoa(pos_x)
                    .Str(", y: ")
                    .itoa(pos_y)
                    .Str(" }, wx::support::Size { width: ")
                    .itoa(size_w)
                    .Str(", height: ")
                    .itoa(size_h)
                    .Str(" }, ")
                    .Str(rust_style)
                    .Str(")")
                    .Str(code.get_traits().stmt_end);
                break;
            }

        default:  // GenLang::typescript
            // const aui_tool_bar = createWxAuiToolBar(parent.ptr, ID_ANY, -1, -1, -1, -1,
            //     BigInt(AUI_TB_DEFAULT_STYLE))!;
            // The factory declares `style: bigint` (wxAuiToolBar_gen.ts:491) and returns a nullable
            // wrapper, so the mask is wrapped and the result asserted.
            code.Str("const ")
                .NodeName()
                .Str(" = ")
                .Str(GetTypeScriptFactoryName(wx_class))
                .Str("(")
                .Str(GetTypeScriptParentRef(node))
                .Str(", ");
            if (node->HasValue(prop_id))
            {
                code.Add(prop_id);
            }
            else
            {
                code.Add("wxID_ANY");
            }
            GenFfiWindowPosSizeArgs(code);
            code.Comma()
                .Str("BigInt(" + style_mask + ")")
                .Str(")!")
                .Str(code.get_traits().stmt_end);
            break;
    }
}

void GenFfiNoArgCall(Code& code, const FfiNoArgCall& call)
{
    const GenLang language = code.get_language();

    switch (language)
    {
        case GenLang::fortran:
            {
                const std::string function_name =
                    std::string(MakeIdentifier(call.wx_class, language)) + "_" +
                    ConvertToSnakeCase(call.method);
                if (call.fortran_result == FfiFortranResult::item)
                {
                    code.Str(GetFfiFortranItemLocal(call.wx_class)).Str(" = ");
                }
                else if (call.fortran_result == FfiFortranResult::logical)
                {
                    code.Str("ignored_result = ");
                }
                else if (call.fortran_result == FfiFortranResult::integer)
                {
                    code.Str("ignored_int = ");
                }
                else
                {
                    code.Str("call ");
                }
                code.Str(function_name).Str("(").Str(call.receiver).Str(")");
                break;
            }

        case GenLang::julia:
            // realize(tb)
            code.Str(call.julia_method).Str("(").Str(call.receiver).Str(")");
            break;

        case GenLang::rust:
            // tb.realize();
            code.Str(call.receiver)
                .Str(".")
                .Str(ConvertToSnakeCase(call.method))
                .Str("()")
                .Str(code.get_traits().stmt_end);
            break;

        case GenLang::luajit:
            // tb:Realize()
            code.Str(call.receiver).Str(":").Str(call.method).Str("()");
            break;

        default:  // GenLang::go, GenLang::typescript
            // tb.Realize() / tb.Realize();
            code.Str(call.receiver)
                .Str(".")
                .Str(call.method)
                .Str("()")
                .Str(code.get_traits().stmt_end);
            break;
    }
}

// Go/TypeScript: the native-handle argument a ribbon member takes when the bitmap factory returns
// an owned wrapper object. TypeScript's art-provider and base64 bitmap emitters (image_gen.cpp
// GenerateARTBundle / EmitFfiBitmapFromBase64) spell the native handle themselves
// (`...GetBitmap(...)!.ptr`), while the Go ones return an owned *Bitmap that still needs .Ptr().
// Appending the suffix unconditionally produced `wxArtProvider_GetBitmap(...)!.ptr.ptr` in the
// ribbonTool lane -- TS2531 (Object is possibly 'null') on the first `.ptr` and TS2339
// (Property 'ptr' does not exist on type 'bigint') on the second.
std::string GetFfiBitmapHandleArg(std::string_view bitmap_expr, GenLang language)
{
    if (language == GenLang::typescript)
    {
        if (bitmap_expr.ends_with(".ptr"))
        {
            return std::string(bitmap_expr);
        }
        return std::string(bitmap_expr) + ".ptr";
    }
    if (language == GenLang::go)
    {
        if (bitmap_expr.ends_with(".Ptr()"))
        {
            return std::string(bitmap_expr);
        }
        return std::string(bitmap_expr) + ".Ptr()";
    }
    return std::string(bitmap_expr);
}

// The node's own id, spelled for the binding: each lane has its own constant style and its own
// numeric-id rule (id="NAME=number" emits the literal). The helper exists because the four
// per-language id emitters are file-local to gen_common.cpp and the toolbar emitters need all six.
void GenFfiIdArg(Code& code)
{
    Node* node = code.node();
    switch (code.get_language())
    {
        case GenLang::julia:
            code.Str(GetJuliaIdExpression(node));
            break;
        case GenLang::fortran:
            code.Str(GetFortranIdExpression(node));
            break;
        case GenLang::luajit:
            code.Str(GetLuaJITIdExpression(node));
            break;
        case GenLang::rust:
            code.Str(GetRustIdExpression(node));
            break;
        default:  // GenLang::go, GenLang::typescript
            if (node->HasValue(prop_id))
            {
                const std::string named_id(GetFfiNamedIdExpression(node, code.get_language()));
                if (!named_id.empty())
                {
                    code.Str(named_id);
                    break;
                }
                code.Add(prop_id);
            }
            else
            {
                code.Add("wxID_ANY");
            }
            break;
    }
}

// The wx class a toolbar node is: the wrapper class whose member a child node calls. A toolbar
// parent is either a wxAuiToolBar or a wxToolBar, and the node types map one-to-one onto them.
std::string_view GetFfiToolBarClassName(const Node* toolbar)
{
    if (toolbar->is_Gen(gen_wxToolBar) || toolbar->is_Gen(gen_ToolBar))
    {
        return "wxToolBar";
    }
    return "wxAuiToolBar";
}

// The receiver expression for a call made by a toolbar child node: the local the toolbar's own
// construction declared. No lane borrows it here -- Rust's inherent methods borrow the receiver
// automatically, while the ARGUMENTS (`&slider`) are what need the `&`.
[[nodiscard]] static std::string FfiToolBarReceiver(const Node* toolbar, GenLang language)
{
    return FfiLocalName(toolbar, language);
}

void GenFfiToolBarItemCall(Code& code, const FfiToolBarCall& call,
                           const std::function<void(Code&)>& emit_args)
{
    // The receiver is the node's PARENT toolbar: a toolbar child adds itself to the container, so
    // the call is made on the container's local, not the child's. A node that IS the toolbar (the
    // Realize call) uses its own local.
    const Node* node = code.node();
    const Node* parent = node->get_Parent();
    const Node* receiver_node = (parent != nullptr && parent->is_ToolBar()) ? parent : node;
    const GenLang language = code.get_language();
    const std::string receiver(FfiToolBarReceiver(receiver_node, language));

    switch (language)
    {
        case GenLang::fortran:
            {
                // Receiver-first module function; the result is a derived type Fortran cannot
                // discard, so it is assigned to the scratch local the class owns.
                code.Str(GetFfiFortranItemLocal(call.wx_class))
                    .Str(" = ")
                    .Str(MakeIdentifier(call.wx_class, GenLang::fortran))
                    .Str("_")
                    .Str(ConvertToSnakeCase(call.method))
                    .Str("(")
                    .Str(receiver);
                if (emit_args)
                {
                    code.Comma();
                    emit_args(code);
                }
                code.Str(")");
                break;
            }

        case GenLang::julia:
            // add_control(tb, control, label) -- receiver first, no operator.
            code.Str(call.julia_method).Str("(").Str(receiver);
            if (emit_args)
            {
                code.Comma();
                emit_args(code);
            }
            code.Str(")");
            break;

        case GenLang::luajit:
            // tb:AddControl(control, label)
            code.Str(receiver).Str(":").Str(call.method).Str("(");
            if (emit_args)
            {
                emit_args(code);
            }
            code.Str(")");
            break;

        case GenLang::rust:
            // tb.add_control(&control, label);
            code.Str(receiver).Str(".").Str(ConvertToSnakeCase(call.method)).Str("(");
            if (emit_args)
            {
                emit_args(code);
            }
            code.Str(")").Str(code.get_traits().stmt_end);
            break;

        default:  // GenLang::go, GenLang::typescript
            // tb.AddControl(control.Ptr(), label)
            code.Str(receiver).Str(".").Str(call.method).Str("(");
            if (emit_args)
            {
                emit_args(code);
            }
            code.Str(")").Str(code.get_traits().stmt_end);
            break;
    }
}

void GenFfiAuiToolFixedItem(Code& code, const FfiToolBarCall& call,
                            const std::function<void(Code&)>& emit_args)
{
    // A wxAuiToolBar fixed item (label, spacer, stretch spacer) is added to the toolbar the node is
    // parented to; every Add* member returns a wxAuiToolBarItem, which Fortran assigns to the
    // aui_item scratch local.
    code.Eol(eol_if_needed);
    GenFfiToolBarItemCall(code, call, emit_args);
}

void GenFfiToolBarAddControl(Code& code)
{
    const Node* control = code.node();
    const std::string_view toolbar_class = GetFfiToolBarClassName(control->get_Parent());

    // AddControl(control, label): the control's own wrapper (Go and TypeScript take its
    // .Ptr()/.ptr, the other four the wrapper itself), and an empty label string.
    code.Eol(eol_if_needed);
    GenFfiToolBarItemCall(code, { toolbar_class, "AddControl", "add_control" },
                          [&](Code& args)
                          {
                              const GenLang language = code.get_language();
                              if (language == GenLang::go)
                              {
                                  args.NodeName().Str(".Ptr()");
                              }
                              else if (language == GenLang::typescript)
                              {
                                  args.NodeName().Str(".ptr");
                              }
                              else if (language == GenLang::rust)
                              {
                                  args.Str("&").NodeName();
                              }
                              else
                              {
                                  args.NodeName();
                              }
                              args.Comma().QuotedString(wxue::string());
                          });
}

// What a tool's bitmap expression is, which decides whether the lane wraps it: an Art bundle is
// a wxBitmapBundle object (Go .Ptr(), TypeScript .ptr), an SVG/embedded one is the raw base64
// handle the factories return, and an unset bitmap property is the binding's empty bundle (no
// binding exports wxNullBitmap).
enum class FfiToolBitmap : std::uint8_t
{
    none,  // no bitmap property: the binding's empty bundle
    art,   // a wxBitmapBundle wrapper from the art provider
    raw,   // a raw base64 handle (SVG/embedded bundle)
};

// Emits the code that builds a wxBitmapBundle for a tool's bitmap property and adapts it to the
// form the lane's Add* member declares. `wrapper_local` is the Fortran local the handle is
// materialized in (a function result cannot satisfy the class(wxbitmapbundle_t) dummy).
// The per-lane spelling:
//   Go         a wrapper needs .Ptr() (add_tool* declares unsafe.Pointer)
//   TypeScript a wrapper needs .ptr, a raw Pointer is passed as-is
//   Julia      a wrapper is passed as-is, a raw Ptr{Cvoid} is also passed as-is
//   LuaJIT     a wrapper or a raw pointer is passed as-is (the module unwraps with _H.ptr)
//   Rust       a wrapper needs &, the raw handle is not wrapped
//   Fortran    returns `wrapper_local` (the handle the caller materialized before the call)
static void EmitFfiToolBarBundle(Code& code, std::string_view bundle, FfiToolBitmap bitmap_kind,
                                 const std::string& wrapper_local)
{
    const GenLang language = code.get_language();
    const bool is_art = (bitmap_kind == FfiToolBitmap::art);

    if (bitmap_kind == FfiToolBitmap::none)
    {
        // An unset bitmap property is the binding's empty bundle, not wxNullBitmap (which no
        // binding exports).
        switch (language)
        {
            case GenLang::go:
                code.Str("wx.NewBitmapBundleDefault().Ptr()");
                break;
            case GenLang::typescript:
                code.Str("createWxBitmapBundleDefault()!.ptr");
                break;
            case GenLang::julia:
                code.Str("wxBitmapBundle()");
                break;
            case GenLang::luajit:
                code.Str("wx_classes.wxBitmapBundle.CreateDefault()");
                break;
            case GenLang::rust:
                code.Str("&BitmapBundle::create_default()");
                break;
            default:  // GenLang::fortran
                code.Str(wrapper_local);
                break;
        }
        return;
    }

    switch (language)
    {
        case GenLang::go:
            // The art-provider result is an owned *BitmapBundle, and the SVG/base64 factory
            // returns a *BitmapBundle too; add_tool* declares unsafe.Pointer, so .Ptr().
            code.Str(bundle).Str(".Ptr()");
            break;

        case GenLang::typescript:
            // The art-provider result is a wxBitmapBundle wrapper (already `!`-asserted), and the
            // factory declares `bitmap: Pointer`. The SVG/base64 helpers already yield a Pointer.
            code.Str(bundle);
            if (is_art)
            {
                code.Str(".ptr");
            }
            break;

        case GenLang::julia:
            // Both the art wrapper and the SVG/base64 Ptr{Cvoid} satisfy the add_tool* bitmap
            // dummy (`Union{wxBitmapBundle, Nothing}` / Ptr{Cvoid}), so neither is adapted.
            code.Str(bundle);
            break;

        case GenLang::luajit:
            // The wrapper tables unwrap the bitmap with _H.ptr(bitmap) inside the module.
            code.Str(bundle);
            break;

        case GenLang::rust:
            // add_tool* takes &impl WxBitmapBundle; the bundle expression already .unwrap()s the
            // Option, so & reborrows the temporary for the duration of the statement.
            code.Str("&").Str(bundle);
            break;

        default:  // GenLang::fortran
            code.Str(wrapper_local);
            break;
    }
}

void GenFfiAuiToolCode(Code& code)
{
    Node* node = code.node();
    const Node* toolbar = node->get_Parent();
    const GenLang language = code.get_language();
    const std::string receiver(FfiToolBarReceiver(toolbar, language));

    // The bitmap property as the wrapper expression Code::Bundle() builds for this lane. An Art
    // bundle is a wrapper object; an SVG/embedded one is a raw base64 handle.
    const bool has_bitmap = node->HasValue(prop_bitmap);
    std::string bundle;
    if (has_bitmap)
    {
        Code bundle_code(node, language);
        bundle_code.Bundle(wxue::string(node->as_string(prop_bitmap)));
        bundle = bundle_code.GetCode();
    }
    const bool is_art = has_bitmap && node->as_string(prop_bitmap).contains("Art");
    const FfiToolBitmap bitmap_kind = !has_bitmap ? FfiToolBitmap::none :
                                      is_art      ? FfiToolBitmap::art :
                                                    FfiToolBitmap::raw;

    const std::string label(node->HasValue(prop_label) ? std::string(node->as_string(prop_label)) :
                                                         std::string());
    const std::string short_help(
        node->HasValue(prop_tooltip) ? std::string(node->as_string(prop_tooltip)) : std::string());
    const std::string long_help(node->HasValue(prop_statusbar) ?
                                    std::string(node->as_string(prop_statusbar)) :
                                    std::string());
    const std::string kind(node->HasValue(prop_kind) ? std::string(node->as_string(prop_kind)) :
                                                       std::string("wxITEM_NORMAL"));

    // A tool whose initial state is not the normal one must have its returned wxAuiToolBarItem
    // held in the node's local so SetState() can be called on it (the same condition the C++
    // emitter uses for `need_variable_result`). The wrapper local is also the only handle to the
    // item, because the Add* member returns it.
    const bool has_initial_state =
        node->is_Gen(gen_auitool) && node->HasProp(prop_initial_state) &&
        node->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL";

    // wxAuiToolBar declares AddToolByLabelBundle (id, label, bitmap, short help, kind) for a tool
    // whose long help is unset; wxToolBar declares only AddToolBundle, which takes the disabled
    // bitmap, the kind, both help strings and the client data. "wxToolBar" here is either the
    // container node or the ToolBar form node.
    const bool toolbar_parent =
        toolbar != nullptr && (toolbar->is_Gen(gen_wxToolBar) || toolbar->is_Gen(gen_ToolBar));
    const bool use_label_bundle = !toolbar_parent && long_help.empty();

    // The Fortran scratch locals: the item the call returns, the bitmap handle, and the empty
    // bundle that stands in for the disabled face when the member takes one.
    const std::string item_local(
        GetFfiFortranItemLocal(toolbar_parent ? "wxToolBar" : "wxAuiToolBar"));
    const std::string fortran_bundle_local = item_local + "_bundle";
    const std::string fortran_disabled_bundle_local = item_local + "_disabled_bundle";

    // Fortran: materialize the handles in declared locals before the call -- the wrapper's bitmap
    // dummy is class(wxbitmapbundle_t), which a function result cannot satisfy.
    if (language == GenLang::fortran)
    {
        if (!has_bitmap)
        {
            code.Str(fortran_bundle_local).Str(" = wx_bitmap_bundle_create_default()").Eol();
        }
        else if (is_art)
        {
            code.Str(fortran_bundle_local).Str(" = ").Str(bundle).Eol();
        }
        else
        {
            // The SVG/base64 emitters return the raw c_ptr from the C interface
            // (wxBitmapBundle_CreateFromBase64, kwxffi_gdi.f90), which only fills the handle's
            // ptr member -- the shape gen_static_bmp.cpp emits.
            code.Str(fortran_bundle_local).Str("%ptr = ").Str(bundle).Eol();
        }
        if (!use_label_bundle)
        {
            code.Str(fortran_disabled_bundle_local)
                .Str(" = wx_bitmap_bundle_create_default()")
                .Eol();
        }
    }

    auto emit_bundle_arg = [&](bool disabled_face)
    {
        if (language == GenLang::fortran)
        {
            code.Str(disabled_face ? fortran_disabled_bundle_local : fortran_bundle_local);
            return;
        }
        // The disabled face is an empty bundle in every lane (wxNullBitmap in the C++ path).
        if (disabled_face)
        {
            EmitFfiToolBarBundle(code, {}, FfiToolBitmap::none, fortran_bundle_local);
            return;
        }
        EmitFfiToolBarBundle(code, bundle, bitmap_kind, fortran_bundle_local);
    };

    code.Eol(eol_if_needed);

    // The two member signatures differ in more than the bundle: AddToolByLabelBundle takes
    // (id, label, bitmap, short help, kind) -- five args, short help BEFORE kind -- while
    // AddToolBundle takes (id, label, bitmap, disabled bitmap, kind, short help, long help,
    // client data). Every lane's `emit_args(bool label_bundle)` call below follows that order.
    if (language == GenLang::fortran)
    {
        code.Str(item_local)
            .Str(toolbar_parent ? " = wx_tool_bar_" : " = wx_aui_tool_bar_")
            .Str(use_label_bundle ? "add_tool_by_label_bundle(" : "add_tool_bundle(")
            .Str(receiver)
            .Comma()
            .Str(GetFortranIdExpression(node))
            .Comma();
        code.QuotedString(wxue::string(label)).Comma();
        emit_bundle_arg(false);
        if (use_label_bundle)
        {
            code.Comma().QuotedString(wxue::string(short_help)).Comma();
            code.Str(GetFfiWxConstant(code, kind));
        }
        else
        {
            code.Comma();
            emit_bundle_arg(true);
            code.Comma().Str(GetFfiWxConstant(code, kind)).Comma();
            code.QuotedString(wxue::string(short_help)).Comma();
            code.QuotedString(wxue::string(long_help)).Comma().Str("no_client_data");
        }
        code.Str(")");
        // The art-provider bundle is owned and the constructor copies it, so it is released right
        // after the call (kwxFortran/samples/aui/aui.f90:3512-3514).
        code.Eol().Str("call wx_bitmap_bundle_delete(").Str(fortran_bundle_local).Str(")");
        if (!use_label_bundle)
        {
            code.Eol()
                .Str("call wx_bitmap_bundle_delete(")
                .Str(fortran_disabled_bundle_local)
                .Str(")");
        }
    }
    else if (language == GenLang::julia)
    {
        if (has_initial_state)
        {
            code.AddAuto().NodeName().Str(" = ");
        }
        code.Str(use_label_bundle ? "add_tool_by_label_bundle(" : "add_tool_bundle(")
            .Str(receiver)
            .Comma()
            .Str(GetJuliaIdExpression(node))
            .Comma();
        code.QuotedString(wxue::string(label)).Comma();
        emit_bundle_arg(false);
        if (use_label_bundle)
        {
            code.Comma().QuotedString(wxue::string(short_help)).Comma();
            code.Str(GetFfiWxConstant(code, kind));
        }
        else
        {
            code.Comma();
            emit_bundle_arg(true);
            code.Comma().Str(GetFfiWxConstant(code, kind)).Comma();
            code.QuotedString(wxue::string(short_help)).Comma();
            code.QuotedString(wxue::string(long_help)).Comma().Str("nothing");
        }
        code.Str(")");
    }
    else if (language == GenLang::luajit)
    {
        if (has_initial_state)
        {
            code.AddAuto().NodeName().Str(" = ");
        }
        code.Str(receiver)
            .Str(use_label_bundle ? ":AddToolByLabelBundle(" : ":AddToolBundle(")
            .Str(GetLuaJITIdExpression(node))
            .Comma();
        code.QuotedString(wxue::string(label)).Comma();
        emit_bundle_arg(false);
        if (use_label_bundle)
        {
            code.Comma().QuotedString(wxue::string(short_help)).Comma();
            code.Str(GetFfiWxConstant(code, kind));
        }
        else
        {
            code.Comma();
            emit_bundle_arg(true);
            code.Comma().Str(GetFfiWxConstant(code, kind)).Comma();
            code.QuotedString(wxue::string(short_help)).Comma();
            code.QuotedString(wxue::string(long_help)).Comma().Str("nil");
        }
        code.Str(")").Str(code.get_traits().stmt_end);
    }
    else if (language == GenLang::rust)
    {
        if (has_initial_state)
        {
            code.Str("let ").NodeName().Str(" = ");
        }
        code.Str(receiver)
            .Str(use_label_bundle ? ".add_tool_by_label_bundle(" : ".add_tool_bundle(")
            .Str(GetRustIdExpression(node))
            .Comma();
        code.QuotedString(wxue::string(label)).Comma();
        emit_bundle_arg(false);
        if (use_label_bundle)
        {
            code.Comma().QuotedString(wxue::string(short_help)).Comma();
            code.Str(GetFfiWxConstant(code, kind));
        }
        else
        {
            code.Comma();
            emit_bundle_arg(true);
            code.Comma().Str(GetFfiWxConstant(code, kind)).Comma();
            code.QuotedString(wxue::string(short_help)).Comma();
            // `&impl WxObject`: NO_PARENT is the wrapper's null-object sentinel.
            code.QuotedString(wxue::string(long_help)).Comma().Str("&NO_PARENT");
        }
        code.Str(")").Str(code.get_traits().stmt_end);
    }
    else if (language == GenLang::typescript)
    {
        // The Add* members declare `label: string | Pointer` and wrap a plain string themselves
        // (wxAuiToolBar_gen.ts:72), so the literal is passed as-is.
        if (has_initial_state)
        {
            code.Str("const ").NodeName().Str(" = ");
        }
        code.Str(receiver).Str(use_label_bundle ? ".AddToolByLabelBundle(" : ".AddToolBundle(");
        GenFfiIdArg(code);
        code.Comma();
        code.QuotedString(wxue::string(label)).Comma();
        emit_bundle_arg(false);
        if (use_label_bundle)
        {
            code.Comma().QuotedString(wxue::string(short_help)).Comma();
            code.Str(GetFfiWxConstant(code, kind));
        }
        else
        {
            code.Comma();
            emit_bundle_arg(true);
            code.Comma().Str(GetFfiWxConstant(code, kind)).Comma();
            code.QuotedString(wxue::string(short_help)).Comma();
            code.QuotedString(wxue::string(long_help)).Comma().Str("null");
        }
        code.Str(")").Str(code.get_traits().stmt_end);
    }
    else  // GenLang::go
    {
        if (has_initial_state)
        {
            code.NodeName().Str(" := ");
        }
        code.Str(receiver).Str(use_label_bundle ? ".AddToolByLabelBundle(" : ".AddToolBundle(");
        GenFfiIdArg(code);
        code.Comma();
        code.QuotedString(wxue::string(label)).Comma();
        emit_bundle_arg(false);
        if (use_label_bundle)
        {
            code.Comma().QuotedString(wxue::string(short_help)).Comma();
            code.Str(GetFfiWxConstant(code, kind));
        }
        else
        {
            code.Comma();
            emit_bundle_arg(true);
            code.Comma().Str(GetFfiWxConstant(code, kind)).Comma();
            code.QuotedString(wxue::string(short_help)).Comma();
            code.QuotedString(wxue::string(long_help)).Comma().Str("nil");
        }
        code.Str(")").Str(code.get_traits().stmt_end);
    }

    // A disabled tool is disabled after it is added; the member takes the tool's id, so the node's
    // own id property is used (the same id the Add* call was given).
    if (node->as_bool(prop_disabled))
    {
        code.Eol();
        switch (language)
        {
            case GenLang::fortran:
                code.Str("call ")
                    .Str(toolbar_parent ? "wx_tool_bar_enable_tool(" :
                                          "wx_aui_tool_bar_enable_tool(")
                    .Str(receiver)
                    .Comma()
                    .Str(GetFortranIdExpression(node))
                    .Str(", .false.)");
                break;

            case GenLang::julia:
                // enable_tool!(tb, id, false)
                code.Str("enable_tool!(")
                    .Str(receiver)
                    .Comma()
                    .Str(GetJuliaIdExpression(node))
                    .Str(", false)");
                break;

            case GenLang::luajit:
                // tb:EnableTool(wx.ID_ANY, false)
                code.Str(receiver)
                    .Str(":EnableTool(")
                    .Str(GetLuaJITIdExpression(node))
                    .Str(", false)");
                break;

            case GenLang::rust:
                // tb.enable_tool(constants::ID_ANY(), false);
                code.Str(receiver)
                    .Str(".enable_tool(")
                    .Str(GetRustIdExpression(node))
                    .Str(", false)")
                    .Str(code.get_traits().stmt_end);
                break;

            case GenLang::typescript:
                // tb.EnableTool(ID_ANY, false);
                code.Str(receiver).Str(".EnableTool(");
                GenFfiIdArg(code);
                code.Str(", false)").Str(code.get_traits().stmt_end);
                break;

            default:  // GenLang::go
                // tb.EnableTool(wx.ID_ANY, false)
                code.Str(receiver).Str(".EnableTool(");
                GenFfiIdArg(code);
                code.Str(", false)").Str(code.get_traits().stmt_end);
                break;
        }
    }

    // The tool's initial button state, for a tool that is not left at "normal". The returned
    // wxAuiToolBarItem is what SetState takes:
    //   Go         tool.SetState(wx.AUI_BUTTON_STATE_CHECKED)
    //   TypeScript tool.SetState(AUI_BUTTON_STATE_CHECKED);
    //   Julia      set_state!(tool, KwxFFI.AUI_BUTTON_STATE_CHECKED())
    //   LuaJIT     tool:SetState(wx.AUI_BUTTON_STATE_CHECKED)
    //   Rust       tool.set_state(constants::AUI_BUTTON_STATE_CHECKED());
    //   Fortran    call wx_aui_tool_bar_item_set_state(tool, wxAUI_BUTTON_STATE_CHECKED())
    if (has_initial_state)
    {
        code.Eol();
        const std::string state(GetFfiWxConstant(code, node->as_string(prop_initial_state)));
        switch (language)
        {
            case GenLang::fortran:
                // The item is the scratch local the Add* call assigned to, not a node local.
                code.Str("call wx_aui_tool_bar_item_set_state(")
                    .Str(GetFfiFortranItemLocal(toolbar_parent ? "wxToolBar" : "wxAuiToolBar"))
                    .Comma()
                    .Str(state)
                    .Str(")");
                break;

            case GenLang::julia:
                code.Str("set_state!(").NodeName().Comma().Str(state).Str(")");
                break;

            case GenLang::luajit:
                code.NodeName().Str(":SetState(").Str(state).Str(")");
                break;

            case GenLang::rust:
                code.NodeName()
                    .Str(".set_state(")
                    .Str(state)
                    .Str(")")
                    .Str(code.get_traits().stmt_end);
                break;

            default:  // GenLang::go, GenLang::typescript
                code.NodeName()
                    .Str(".SetState(")
                    .Str(state)
                    .Str(")")
                    .Str(code.get_traits().stmt_end);
                break;
        }
    }
}

void GenFfiPropertyGridAppend(Code& code, std::string_view property_class)
{
    const GenLang language = code.get_language();
    const Node* node = code.node();
    const bool is_category = property_class == "wxPropertyCategory";

    // The receiver is the owning wxPropertyGrid. A propGridCategory nests directly under a grid
    // and a propGridItem may nest under one, so climb to the first non-property ancestor.
    const Node* grid = node->get_Parent();
    while (grid && (grid->is_Gen(gen_propGridCategory) || grid->is_Gen(gen_propGridItem)))
    {
        grid = grid->get_Parent();
    }
    if (grid == nullptr)
    {
        // A bare `Append(...)` with no receiver is not parseable in any of the six lanes.
        code.AddComment("property grid not found for this item");
        return;
    }
    const std::string grid_name = FfiLocalName(grid, language);

    // The receiver is the grid, not a nesting category: `AppendIn` is not exposed on the grid
    // wrapper in Go and LuaJIT (surface: PropertyGrid.AppendIn missing; only the separate
    // wxPropertyGridInterface table declares it), so an item nested under a propGridCategory is
    // appended at top level instead of losing the whole statement. A deliberate deviation from the
    // C++ path, which calls Append() on the category node's local.

    // The per-language spellings of "create this property" and "append it to the grid".
    // A category is created with label/name; every other property class is created with the
    // label, the binding's PG_LABEL name and the property's help text -- the argument list the
    // C++ path emits. (A non-string value type such as IntProperty would need a typed third
    // argument; the C++ path does not adapt that either, and no form in the current corpus
    // exercises it.)
    const std::string go_create = is_category ? "wx.NewPropertyCategoryWithName(" :
                                                GetGoFactoryName(std::string(property_class)) + "(";
    const std::string ts_create = is_category ?
                                      "createWxPropertyCategoryWithName(" :
                                      GetTypeScriptFactoryName(std::string(property_class)) + "(";
    const std::string rust_create = is_category ?
                                        "PropertyCategory::create_with_name(" :
                                        GetRustFactoryName(std::string(property_class)) + "::new(";
    const std::string julia_create =
        is_category ? "wxPropertyCategory(" : "wx" + std::string(property_class).substr(2) + "(";
    const std::string lua_create = is_category ?
                                       "wx_classes.wxPropertyCategory.CreateWithName(" :
                                       "wx_classes." + std::string(property_class) + ".Create(";
    const std::string fortran_create =
        is_category ? "wx_property_category_create_with_name(" :
                      MakeIdentifier(property_class, GenLang::fortran) + "_create(";

    auto emit_name_arg = [&]()
    {
        if (is_category)
        {
            code.Comma().QuotedString(prop_label);
            return;
        }
        code.Comma().Str(code.FfiConstant("PG_LABEL"));
    };

    auto emit_value_arg = [&]()
    {
        if (!is_category)
        {
            code.Comma().QuotedString(prop_help);
        }
    };

    switch (language)
    {
        case GenLang::go:
            // grid.Append(wx.NewStringProperty("Name", wx.PG_LABEL, "").Ptr())
            // The item's local is never referenced by the generated form, so the call is a bare
            // statement -- Go rejects a declared-and-unused local, and Append returns
            // unsafe.Pointer (propertygrid_gen.go:547).
            code.Str(grid_name).Str(".Append(").Str(go_create);
            code.QuotedString(prop_label);
            emit_name_arg();
            emit_value_arg();
            code.Str(").Ptr())").Str(code.get_traits().stmt_end);
            return;

        case GenLang::julia:
            // propertyGridItem = _kwx_append_property(grid,
            //     wxStringProperty("Name", KwxFFI.PG_LABEL(), ""))
            // The creator attaches an owned finalizer (wxstringproperty_gen.jl:20) while the grid
            // takes the property over on append (wxpropertygrid_gen.jl:133), so going through the
            // detach helper the Julia file writer emits (gen_julia.cpp) stops the finalizer from
            // deleting a pointer wxWidgets owns. The create form itself is unchanged.
            code.AddAuto().NodeName().Str(" = _kwx_append_property(").Str(grid_name).Comma();
            code.Str(julia_create);
            code.QuotedString(prop_label);
            emit_name_arg();
            emit_value_arg();
            code.Str(")").Str(")").Str(code.get_traits().stmt_end);
            return;

        case GenLang::luajit:
            // local propertyGridItem = grid:Append(wx_classes.wxStringProperty.Create("Name",
            //     wx.PG_LABEL, ""))
            code.AddAuto().NodeName().Str(" = ").Str(grid_name).Str(":Append(").Str(lua_create);
            code.QuotedString(prop_label);
            emit_name_arg();
            emit_value_arg();
            code.Str(")").Str(")").Str(code.get_traits().stmt_end);
            return;

        case GenLang::rust:
            // let property_grid_item = grid.append(&StringProperty::new("Name",
            //     constants::PG_LABEL(), ""));
            code.Str("let ").NodeName().Str(" = ").Str(grid_name).Str(".append(&").Str(rust_create);
            code.QuotedString(prop_label);
            emit_name_arg();
            emit_value_arg();
            code.Str(")").Str(")").Str(code.get_traits().stmt_end);
            return;

        case GenLang::fortran:
            // propertyGridItem = wx_property_grid_append(grid, &
            //     wx_string_property_create("Name", wxPG_LABEL(), ""))
            code.NodeName().Str(" = wx_property_grid_append(").Str(grid_name).Comma();
            code.Str(fortran_create).QuotedString(prop_label);
            emit_name_arg();
            emit_value_arg();
            code.Str(")").Str(")");
            return;

        default:  // GenLang::typescript
            // const propertyGridItem = grid.Append(createWxStringProperty("Name", PG_LABEL,
            //     "")!.ptr);
            code.Str("const ").NodeName().Str(" = ").Str(grid_name).Str(".Append(");
            code.Str(ts_create).QuotedString(prop_label);
            emit_name_arg();
            emit_value_arg();
            // Append takes a Pointer; the creators return `T | null`, so the result is asserted.
            code.Str(")!.ptr)").Str(code.get_traits().stmt_end);
            return;
    }
}

void GenFfiCall(Code& code, const FfiCallArgs& call, const std::function<void(Code&)>& emit_args)
{
    const GenLang language = code.get_language();

    // A support object (the wxArrayString a SetStrings call is given) is named by its own local;
    // otherwise the receiver is the node itself.
    auto emit_receiver = [&]()
    {
        if (call.receiver.empty())
        {
            code.NodeName();
        }
        else
        {
            code.Str(call.receiver);
        }
    };

    switch (language)
    {
        case GenLang::fortran:
            {
                // Receiver-first module procedure; a subroutine needs `call `, a function result
                // cannot be discarded, so it lands in the scratch local the Fortran generator
                // declares (gen_fortran.cpp: ignored_int / ignored_result).
                const std::string function_name =
                    std::string(MakeIdentifier(call.wx_class, language)) + "_" +
                    ConvertToSnakeCase(call.method);
                if (call.fortran_result == FfiFortranResult::none)
                {
                    code.Str("call ").Str(function_name).Str("(");
                }
                else if (call.fortran_result == FfiFortranResult::integer)
                {
                    code.Str("ignored_int = ").Str(function_name).Str("(");
                }
                else if (call.fortran_result == FfiFortranResult::item)
                {
                    code.Str(GetFfiFortranItemLocal(call.wx_class))
                        .Str(" = ")
                        .Str(function_name)
                        .Str("(");
                }
                else
                {
                    code.Str("ignored_result = ").Str(function_name).Str("(");
                }
                if (call.receiver.empty())
                {
                    code.Str(FfiLocalName(code.node(), GenLang::fortran));
                }
                else
                {
                    code.Str(call.receiver);
                }
                code.Str(", ");
                emit_args(code);
                code.Str(call.extra_args).Str(")");
            }
            break;

        case GenLang::julia:
            // append(listbox, "cat") -- free function, receiver first, no operator.
            code.Str(call.julia_method).Str("(");
            emit_receiver();
            code.Str(", ");
            emit_args(code);
            code.Str(call.extra_args).Str(")");
            break;

        case GenLang::rust:
            // listbox.append("cat");
            emit_receiver();
            code.Str(".").Str(ConvertToSnakeCase(call.method)).Str("(");
            emit_args(code);
            code.Str(call.extra_args).Str(")").Str(code.get_traits().stmt_end);
            break;

        case GenLang::luajit:
            // listbox:Append("cat")
            emit_receiver();
            code.Str(":").Str(call.method).Str("(");
            emit_args(code);
            code.Str(call.extra_args).Str(")").Str(code.get_traits().stmt_end);
            break;

        default:  // GenLang::go, GenLang::typescript
            // listbox.Append("cat")
            emit_receiver();
            code.Str(".").Str(call.method).Str("(");
            emit_args(code);
            code.Str(call.extra_args).Str(")").Str(code.get_traits().stmt_end);
            break;
    }
}

void GenLuaJITSizerItem(WriteCode* source, Node* sizer, Node* item, bool item_is_sizer)
{
    // Every generated LuaJIT local is named by FfiLocalName(), which is what the fixture
    // ConstructionCode() emits as `NAME = wx_classes.wxXxx.Create(...)` and what the rest of the
    // form references afterwards. MakeIdentifier() must not be used here: it would respell
    // deltaSizer as delta_sizer, which no construction line declares.
    const std::string sizer_name(FfiLocalName(sizer, GenLang::luajit));
    const std::string item_name(FfiLocalName(item, GenLang::luajit));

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

// ---- kwxFFI sizer construction helpers ---------------------------------------------------
//
// Appends one flag fragment (already in the language's spelling) to a mask expression. Fortran has
// no bitwise-or operator, so a second fragment wraps the accumulated expression in ior(); LuaJIT
// sums its numeric constants; every other language uses `|`.
static void AppendFfiFlagFragment(std::string& expression, std::string_view fragment,
                                  GenLang language)
{
    if (fragment.empty() || fragment == "0")
    {
        return;
    }
    if (expression.empty())
    {
        expression = std::string(fragment);
        return;
    }
    if (language == GenLang::fortran)
    {
        expression = "ior(" + expression + ", " + std::string(fragment) + ")";
    }
    else if (language == GenLang::luajit)
    {
        expression += " + " + std::string(fragment);
    }
    else
    {
        expression += " | " + std::string(fragment);
    }
}

// The alignment/flags/borders mask a sizer-item call takes, in the language's spelling. Returns an
// empty string when the item sets no flag at all.
static std::string BuildFfiSizerItemFlags(const Node* item, GenLang language)
{
    // GetFfiFlagExpression() reads only the language off the Code, so one node-less instance is
    // enough -- and it keeps this helper's `const Node*` parameter (what every caller has).
    const Code flag_code(nullptr, language);
    std::string expression;
    for (const GenEnum::PropName prop: { prop_alignment, prop_flags, prop_borders })
    {
        if (!item->HasValue(prop))
        {
            continue;
        }
        const std::string piece = GetFfiFlagExpression(flag_code, item->as_string(prop));
        AppendFfiFlagFragment(expression, piece, language);
    }
    return expression;
}

void GenFfiSizerCtorHead(Code& code)
{
    const GenLang language = code.get_language();
    const std::string class_name = GetFfiDeclClass(code.node());

    if (language == GenLang::go)
    {
        // grid_sizer := wx.NewGridSizer(rows, cols, vgap, hgap)
        code.NodeName().Str(" := ").Str(GetGoFactoryName(class_name)).Str("(");
        return;
    }
    if (language == GenLang::typescript)
    {
        // const gridSizer = createWxGridSizer(rows, cols, vgap, hgap)!;
        code.Str("const ").NodeName().Str(" = ").Str(GetTypeScriptFactoryName(class_name)).Str("(");
        return;
    }
    if (language == GenLang::luajit)
    {
        // local grid_sizer = wx_classes.wxGridSizer.Create(rows, cols, vgap, hgap)
        // The facade `wx` module has no GridSizer/WrapSizer table; the class tables live in the
        // idiomatic master module (kwxffi_idiomatic_gen.lua).
        code.Str("local ").NodeName().Str(" = wx_classes.").Str(class_name).Str(".Create(");
        return;
    }
    if (language == GenLang::julia)
    {
        // grid_sizer = wxGridSizer(rows, cols, vgap, hgap)
        code.AddAuto().NodeName().Str(" = ").Str(class_name).Str("(");
        return;
    }
    if (language == GenLang::fortran)
    {
        // grid_sizer = wx_grid_sizer_create(rows, cols, vgap, hgap)
        code.NodeName()
            .Str(" = ")
            .Str(MakeIdentifier(class_name, GenLang::fortran))
            .Str("_create(");
        return;
    }
    if (language == GenLang::rust)
    {
        // let grid_sizer = GridSizer::new(rows, cols, vgap, hgap);
        code.Str("let ").NodeName().Str(" = ").Str(GetRustFactoryName(class_name)).Str("::new(");
    }
}

void GenFfiSizerCtorTail(Code& code)
{
    if (code.is_typescript())
    {
        // The factories return `T | null`; the generated forms assert the result non-null, the same
        // way the box-sizer emitter does.
        code.Str(")!").Str(code.get_traits().stmt_end);
        return;
    }
    code.Str(")").Str(code.get_traits().stmt_end);
}

void GenFfiSizerSetMinSize(Code& code, wxSize size)
{
    const GenLang language = code.get_language();
    if (language == GenLang::fortran)
    {
        // call wx_sizer_set_min_size(sizer, width, height) -- receiver first (wx_sizer.f90:402).
        code.Eol()
            .Str("call wx_sizer_set_min_size(")
            .NodeName()
            .Comma()
            .itoa(size.GetX())
            .Comma()
            .itoa(size.GetY())
            .EndFunction();
        return;
    }
    if (language == GenLang::julia)
    {
        // set_min_size!(sizer, width, height)
        code.Eol()
            .Str("set_min_size!(")
            .NodeName()
            .Comma()
            .itoa(size.GetX())
            .Comma()
            .itoa(size.GetY())
            .EndFunction();
        return;
    }
    if (language == GenLang::rust)
    {
        // sizer.set_min_size(wx::support::Size { width: w, height: h });
        code.Eol()
            .NodeName()
            .Str(".set_min_size(wx::support::Size { width: ")
            .itoa(size.GetX())
            .Str(", height: ")
            .itoa(size.GetY())
            .Str(" })")
            .Str(code.get_traits().stmt_end);
        return;
    }
    // Go: sizer.SetMinSize(w, h); LuaJIT: sizer:SetMinSize(w, h); TypeScript: sizer.SetMinSize(w,
    // h);
    code.Eol()
        .NodeName()
        .Function("SetMinSize(")
        .itoa(size.GetX())
        .Comma()
        .itoa(size.GetY())
        .EndFunction();
}

void GenFfiSizerSetEmptyCellSize(Code& code, wxSize size)
{
    const GenLang language = code.get_language();
    if (language == GenLang::fortran)
    {
        // call wx_grid_bag_sizer_set_empty_cell_size(sizer, width, height)
        // (wx_grid_bag_sizer.f90:275)
        code.Eol()
            .Str("call wx_grid_bag_sizer_set_empty_cell_size(")
            .NodeName()
            .Comma()
            .itoa(size.GetX())
            .Comma()
            .itoa(size.GetY())
            .EndFunction();
        return;
    }
    if (language == GenLang::julia)
    {
        // set_empty_cell_size!(sizer, width, height)
        code.Eol()
            .Str("set_empty_cell_size!(")
            .NodeName()
            .Comma()
            .itoa(size.GetX())
            .Comma()
            .itoa(size.GetY())
            .EndFunction();
        return;
    }
    // Go/LuaJIT/TypeScript/Rust all declare SetEmptyCellSize / set_empty_cell_size(int, int).
    code.Eol()
        .NodeName()
        .Function("SetEmptyCellSize(")
        .itoa(size.GetX())
        .Comma()
        .itoa(size.GetY())
        .EndFunction();
}

void GenFfiSizerGrowable(Code& code, bool is_row, int idx, int proportion)
{
    const GenLang language = code.get_language();
    const std::string_view member = is_row ? "AddGrowableRow" : "AddGrowableCol";

    if (language == GenLang::fortran)
    {
        // call wx_flex_grid_sizer_add_growable_row(sizer, int(idx, c_size_t), proportion)
        // (wx_flex_grid_sizer.f90:93).
        code.Str("call wx_flex_grid_sizer_")
            .Str(is_row ? "add_growable_row(" : "add_growable_col(")
            .NodeName()
            .Str(", int(")
            .itoa(idx)
            .Str(", kind=c_size_t), ")
            .itoa(proportion)
            .EndFunction();
        return;
    }
    if (language == GenLang::julia)
    {
        // add_growable_row!(sizer, idx, proportion)
        code.Str(is_row ? "add_growable_row!(" : "add_growable_col!(")
            .NodeName()
            .Comma()
            .itoa(idx)
            .Comma()
            .itoa(proportion)
            .EndFunction();
        return;
    }
    if (language == GenLang::typescript)
    {
        // AddGrowableRow(idx: bigint, proportion: number)
        code.NodeName()
            .Str(".")
            .Str(member)
            .Str("(BigInt(")
            .itoa(idx)
            .Str("), ")
            .itoa(proportion)
            .EndFunction();
        return;
    }
    // Go/LuaJIT/Rust: (idx: int/usize/i32, proportion).
    code.NodeName()
        .Function(std::string(member) + "(")
        .itoa(idx)
        .Comma()
        .itoa(proportion)
        .EndFunction();
}

void GenFfiSizerFlagSetter(Code& code, bool flexible_direction, std::string_view wx_flag)
{
    const GenLang language = code.get_language();
    const std::string expression = GetFfiFlagExpression(code, wx_flag);
    // `pascal` cannot name a local here: minwindef.h defines it as __stdcall.
    const std::string_view setter_name =
        flexible_direction ? "SetFlexibleDirection" : "SetNonFlexibleGrowMode";
    const std::string_view snake =
        flexible_direction ? "set_flexible_direction" : "set_non_flexible_grow_mode";
    const std::string_view fortran_name = flexible_direction ?
                                              "wx_flex_grid_sizer_set_flexible_direction(" :
                                              "wx_flex_grid_sizer_set_non_flexible_grow_mode(";

    if (language == GenLang::fortran)
    {
        // call wx_flex_grid_sizer_set_flexible_direction(sizer, wxVERTICAL())
        // (wx_flex_grid_sizer.f90:48)
        code.Str("call ").Str(fortran_name).NodeName().Comma().Str(expression).EndFunction();
        return;
    }
    if (language == GenLang::julia)
    {
        // set_flexible_direction!(sizer, KwxFFI.VERTICAL()) -- the member keeps its trailing '!'.
        code.Str(snake).Str("!(").NodeName().Comma().Str(expression).EndFunction();
        return;
    }
    if (language == GenLang::rust)
    {
        // sizer.set_flexible_direction(constants::VERTICAL());
        code.NodeName()
            .Str(".")
            .Str(snake)
            .Str("(")
            .Str(expression)
            .Str(")")
            .Str(code.get_traits().stmt_end);
        return;
    }
    // Go/TypeScript: sizer.SetFlexibleDirection(wx.VERTICAL); LuaJIT:
    // sizer:SetFlexibleDirection(wx.VERTICAL)
    code.NodeName().Function(std::string(setter_name) + "(").Str(expression).EndFunction();
}

void GenFfiSizerShowItems(Code& code, bool show)
{
    const GenLang language = code.get_language();
    if (language == GenLang::fortran)
    {
        // call wx_sizer_show_items(sizer, .false.) -- receiver first (wx_sizer.f90:170).
        code.Str("call wx_sizer_show_items(").NodeName().Str(show ? ", .true.)" : ", .false.)");
        return;
    }
    if (language == GenLang::julia)
    {
        // show_items!(sizer, false)
        code.Str("show_items!(").NodeName().Str(show ? ", true)" : ", false)");
        return;
    }
    if (language == GenLang::rust)
    {
        // sizer.show_items(false);
        code.NodeName()
            .Str(".show_items(")
            .Str(show ? "true)" : "false)")
            .Str(code.get_traits().stmt_end);
        return;
    }
    // C++/Python/Ruby keep their own ShowItems() spelling (the True/False literal differs), and
    // Go/TypeScript/LuaJIT take the boolean directly.
    code.NodeName().Function("ShowItems(");
    if (show)
    {
        code.True();
    }
    else
    {
        code.False();
    }
    code.EndFunction();
}

void GenFfiSizerAttachToParent(Code& code)
{
    const GenLang language = code.get_language();
    switch (language)
    {
        case GenLang::fortran:
        case GenLang::go:
        case GenLang::julia:
        case GenLang::luajit:
        case GenLang::rust:
        case GenLang::typescript:
            break;
        default:
            return;
    }

    const Node* parent = code.node()->get_Parent();
    if (parent->is_Sizer() || parent->is_Gen(gen_wxDialog) || parent->is_Gen(gen_PanelForm) ||
        parent->is_Gen(gen_wxPopupTransientWindow))
    {
        // A sizer inside another sizer, or directly under a dialog/panel form, is attached by its
        // parent's own item/children code -- nothing to emit here.
        return;
    }

    if (parent->is_Gen(gen_wxRibbonPanel))
    {
        code.ParentName().Function("SetSizerAndFit(").NodeName().EndFunction();
        return;
    }

    const bool parent_is_form = parent->is_Form();
    // Same rule as the box-sizer emitter: a wxCollapsiblePane owns no sizer slot, so its sizer
    // belongs to the content window GetPane() returns (code.cpp:1209).
    const bool parent_is_collpane = parent->is_Gen(gen_wxCollapsiblePane);
    const bool use_and_fit =
        parent->as_wxSize(prop_size) == wxDefaultSize &&
        (!parent->is_Type(type_frame_form) || !parent->HasProp(prop_set_sizer_and_fit) ||
         parent->as_bool(prop_set_sizer_and_fit));
    // Go, TypeScript and Rust mirror the box-sizer emitter: a form-level sizer takes the plain
    // SetSizer (the form's own size is already fixed by its constructor), and only a newly
    // parented container switches to the fit variant. Fortran, Julia and LuaJIT take the
    // SetSizerAndFit form for a form -- that is what the compiled ports emit.
    const bool attach_and_fit = !parent_is_form && use_and_fit;
    const bool fit_for_language =
        (language == GenLang::go || language == GenLang::typescript || language == GenLang::rust) ?
            attach_and_fit :
            use_and_fit;

    // The caller may have already emitted ShowItems() or the growable setters into this same Code,
    // so the attach statement starts on its own line.
    code.Eol(eol_if_needed);
    if (language == GenLang::fortran)
    {
        // call wx_window_set_sizer_and_fit(form_window, sizer, .true.) (wx_window.f90:2348) or
        // call wx_window_set_sizer(form_window, sizer, .true.) (wx_window.f90:2355).
        code.Str(fit_for_language ? "call wx_window_set_sizer_and_fit(" :
                                    "call wx_window_set_sizer(");
        code.Str(parent_is_form ?
                     GetFortranFormVar(code.node()->get_Form()) :
                     (parent_is_collpane ? GetFfiContentWindowRef(parent, GenLang::fortran) :
                                           FfiLocalName(parent, GenLang::fortran)))
            .Comma()
            .NodeName()
            .Str(", .true.)");
        return;
    }
    if (language == GenLang::julia)
    {
        // set_sizer_and_fit!(frame, sizer, true) / set_sizer!(frame, sizer, true)
        code.Str("set_sizer");
        code.Str(fit_for_language ? "_and_fit!(" : "!(");
        code.Str(parent_is_form ?
                     GetJuliaFormVar(code.node()->get_Form()) :
                     (parent_is_collpane ? GetFfiContentWindowRef(parent, GenLang::julia) :
                                           FfiLocalName(parent, GenLang::julia)))
            .Comma()
            .NodeName()
            .Str(", true)");
        return;
    }
    if (language == GenLang::luajit)
    {
        // frame:SetSizerAndFit(sizer, true) / frame:SetSizer(sizer, true)
        code.Str(parent_is_form ?
                     GetLuaJITFormVar(code.node()->get_Form()) :
                     (parent_is_collpane ? GetFfiContentWindowRef(parent, GenLang::luajit) :
                                           FfiLocalName(parent, GenLang::luajit)));
        code.Function(fit_for_language ? "SetSizerAndFit(" : "SetSizer(");
        code.NodeName().Str(", true)");
        return;
    }
    if (language == GenLang::rust)
    {
        // frame.set_sizer_and_fit(&sizer, true); / frame.set_sizer(&sizer, true);
        code.Str(parent_is_form ?
                     GetRustFormVar(code.node()->get_Form()) :
                     (parent_is_collpane ? GetFfiContentWindowRef(parent, GenLang::rust) :
                                           FfiLocalName(parent, GenLang::rust)));
        code.Str(fit_for_language ? ".set_sizer_and_fit(&" : ".set_sizer(&");
        code.NodeName().Str(", true)").Str(code.get_traits().stmt_end);
        return;
    }
    // Go: state.frame.SetSizerAndFit(sizer.Ptr(), true); TypeScript:
    // frame.SetSizerAndFit(sizer.ptr, true);
    //
    // GetPane() returns the raw unsafe.Pointer in Go, so the content window is re-wrapped through
    // wx.WindowFromPtr() (window_gen.go:11) before the method call; TypeScript uses the
    // null-asserted wrapper object.
    if (parent_is_form)
    {
        code.Str(language == GenLang::go ? GetGoFormReceiver(code.node()->get_Form()) :
                                           GetTypeScriptFormVar(code.node()->get_Form()));
    }
    else if (language == GenLang::go)
    {
        code.Str(parent_is_collpane ?
                     "wx.WindowFromPtr(" + GetFfiContentWindowRef(parent, GenLang::go) + ")" :
                     FfiLocalName(parent, GenLang::go));
    }
    else
    {
        code.Str(parent_is_collpane ? GetFfiContentWindowRef(parent, GenLang::typescript) :
                                      FfiLocalName(parent, GenLang::typescript));
    }
    code.Str(fit_for_language ? ".SetSizerAndFit(" : ".SetSizer(")
        .NodeName()
        .Str(language == GenLang::go ? ".Ptr(), true)" : ".ptr, true)")
        .Str(code.get_traits().stmt_end);
}

void GenFfiGridBagChild(WriteCode* source, GenLang language, Node* sizer, Node* item,
                        bool item_is_sizer)
{
    const std::string sizer_name(FfiLocalName(sizer, language));
    const std::string item_name(FfiLocalName(item, language));
    const std::string flags = BuildFfiSizerItemFlags(item, language);
    const int border_size = item->HasValue(prop_borders) ? item->as_int(prop_border_size) : 0;

    const std::string row = std::to_string(item->as_int(prop_row));
    const std::string col = std::to_string(item->as_int(prop_column));
    const std::string rowspan = std::to_string(item->as_int(prop_rowspan));
    const std::string colspan = std::to_string(item->as_int(prop_colspan));

    Code add_code(item, language);
    if (language == GenLang::fortran)
    {
        // item = wx_grid_bag_sizer_add_window(gbs, window, row, col, rowspan, colspan, flag,
        //     border, c_null_ptr) -- a function whose wxsizeritem_t result cannot be discarded.
        // The fixed `gb_item` local is declared once (gen_fortran.cpp CollectFortranTree).
        add_code
            .Str(item_is_sizer ? "gb_item = wx_grid_bag_sizer_add_sizer(" :
                                 "gb_item = wx_grid_bag_sizer_add_window(")
            .Str(sizer_name)
            .Comma()
            .Str(item_name)
            .Str(", ")
            .Str(row)
            .Str(", ")
            .Str(col)
            .Str(", ")
            .Str(rowspan)
            .Str(", ")
            .Str(colspan)
            .Str(", ")
            .Str(flags.empty() ? "0" : flags)
            .Str(", ")
            .Str(std::to_string(border_size > 0 ? border_size : 0))
            .Str(", c_null_ptr)");
        source->writeLine(add_code);
        return;
    }
    if (language == GenLang::julia)
    {
        // add_window(gbs, window, row, col, rowspan, colspan, flag, border, C_NULL)
        // The grid bag members return a wxSizerItem, so the idiomatic spelling carries no trailing
        // `!` -- unlike wxSizer's add_window!, which returns nothing
        // (kwxJulia/samples/layout/gridbag_sizer_frame.jl:27 vs quick_mainframe.jl:42).
        add_code.Str(item_is_sizer ? "add_sizer(" : "add_window(")
            .Str(sizer_name)
            .Comma()
            .Str(item_name)
            .Str(", ")
            .Str(row)
            .Str(", ")
            .Str(col)
            .Str(", ")
            .Str(rowspan)
            .Str(", ")
            .Str(colspan)
            .Str(", ")
            .Str(flags.empty() ? "0" : flags)
            .Str(", ")
            .Str(std::to_string(border_size > 0 ? border_size : 0))
            .Str(", C_NULL)");
        source->writeLine(add_code);
        return;
    }

    if (language == GenLang::rust)
    {
        // gbs.add_window(&window, row, col, rowspan, colspan, flag, border, std::ptr::null_mut());
        add_code.Str(sizer_name)
            .Str(item_is_sizer ? ".add_sizer(&" : ".add_window(&")
            .Str(item_name)
            .Str(", ")
            .Str(row)
            .Str(", ")
            .Str(col)
            .Str(", ")
            .Str(rowspan)
            .Str(", ")
            .Str(colspan)
            .Str(", ")
            .Str(flags.empty() ? "0" : flags)
            .Str(", ")
            .Str(std::to_string(border_size > 0 ? border_size : 0))
            .Str(", std::ptr::null_mut())")
            .Str(add_code.get_traits().stmt_end);
        source->writeLine(add_code);
        return;
    }

    // Go: gbs.AddWindow(window.Ptr(), row, col, rowspan, colspan, flag, border, nil)
    // TypeScript: gbs.AddWindowAt(window.ptr, row, col, rowspan, colspan, flag, border, null)
    // LuaJIT: gbs:AddWindow(window, row, col, rowspan, colspan, flag, border, nil)
    const std::string_view member = language == GenLang::typescript ?
                                        (item_is_sizer ? "AddSizerAt" : "AddWindowAt") :
                                        (item_is_sizer ? "AddSizer" : "AddWindow");
    add_code.Str(sizer_name).Function(std::string(member) + "(").Str(item_name);
    if (language == GenLang::go)
    {
        add_code.Str(".Ptr()");
    }
    else if (language == GenLang::typescript)
    {
        add_code.Str(".ptr");
    }
    add_code.Str(", ")
        .Str(row)
        .Str(", ")
        .Str(col)
        .Str(", ")
        .Str(rowspan)
        .Str(", ")
        .Str(colspan)
        .Str(", ")
        .Str(flags.empty() ? "0" : flags)
        .Str(", ")
        .Str(std::to_string(border_size > 0 ? border_size : 0))
        .Str(language == GenLang::go || language == GenLang::luajit ? ", nil)" : ", null)")
        .Str(add_code.get_traits().stmt_end);
    source->writeLine(add_code);
}

void GenFfiGridBagSpacer(Code& code)
{
    const GenLang language = code.get_language();
    const Node* node = code.node();
    const std::string sizer_name(FfiLocalName(node->get_Parent(), language));
    const std::string width = std::to_string(node->as_int(prop_width));
    const std::string height = std::to_string(node->as_int(prop_height));
    const std::string row = std::to_string(node->as_int(prop_row));
    const std::string col = std::to_string(node->as_int(prop_column));
    const std::string rowspan = std::to_string(node->as_int(prop_rowspan));
    const std::string colspan = std::to_string(node->as_int(prop_colspan));
    const std::string flags = BuildFfiSizerItemFlags(node, language);
    const int border_size = node->HasValue(prop_borders) ? node->as_int(prop_border_size) : 0;
    const std::string flag_text = flags.empty() ? "0" : flags;
    const std::string border = std::to_string(border_size > 0 ? border_size : 0);

    if (language == GenLang::fortran)
    {
        // item = wx_grid_bag_sizer_add_spacer(gbs, w, h, row, col, rowspan, colspan, flag, border,
        //     c_null_ptr) (wx_grid_bag_sizer.f90:124)
        code.Str("gb_item = wx_grid_bag_sizer_add_spacer(")
            .Str(sizer_name)
            .Str(", ")
            .Str(width)
            .Str(", ")
            .Str(height)
            .Str(", ")
            .Str(row)
            .Str(", ")
            .Str(col)
            .Str(", ")
            .Str(rowspan)
            .Str(", ")
            .Str(colspan)
            .Str(", ")
            .Str(flag_text)
            .Str(", ")
            .Str(border)
            .Str(", c_null_ptr)");
        return;
    }
    if (language == GenLang::julia)
    {
        // add_spacer(gbs, w, h, row, col, rowspan, colspan, flag, border, C_NULL) -- returns a
        // wxSizerItem, so no trailing `!` (kwxJulia/samples/layout/gridbag_sizer_frame.jl:78).
        code.Str("add_spacer(")
            .Str(sizer_name)
            .Str(", ")
            .Str(width)
            .Str(", ")
            .Str(height)
            .Str(", ")
            .Str(row)
            .Str(", ")
            .Str(col)
            .Str(", ")
            .Str(rowspan)
            .Str(", ")
            .Str(colspan)
            .Str(", ")
            .Str(flag_text)
            .Str(", ")
            .Str(border)
            .Str(", C_NULL)");
        return;
    }
    if (language == GenLang::rust)
    {
        // gbs.add_spacer(w, h, row, col, rowspan, colspan, flag, border, std::ptr::null_mut());
        code.Str(sizer_name)
            .Str(".add_spacer(")
            .Str(width)
            .Str(", ")
            .Str(height)
            .Str(", ")
            .Str(row)
            .Str(", ")
            .Str(col)
            .Str(", ")
            .Str(rowspan)
            .Str(", ")
            .Str(colspan)
            .Str(", ")
            .Str(flag_text)
            .Str(", ")
            .Str(border)
            .Str(", std::ptr::null_mut())")
            .Str(code.get_traits().stmt_end);
        return;
    }

    // Go: gbs.AddSpacer(w, h, row, col, rowspan, colspan, flag, border, nil)
    // TypeScript: gbs.AddSpacerAt(w, h, row, col, rowspan, colspan, flag, border, null)
    // LuaJIT: gbs:AddSpacer(w, h, row, col, rowspan, colspan, flag, border, nil)
    code.Str(sizer_name)
        .Function(language == GenLang::typescript ? "AddSpacerAt(" : "AddSpacer(")
        .Str(width)
        .Str(", ")
        .Str(height)
        .Str(", ")
        .Str(row)
        .Str(", ")
        .Str(col)
        .Str(", ")
        .Str(rowspan)
        .Str(", ")
        .Str(colspan)
        .Str(", ")
        .Str(flag_text)
        .Str(", ")
        .Str(border)
        .Str(language == GenLang::go || language == GenLang::luajit ? ", nil)" : ", null)")
        .Str(code.get_traits().stmt_end);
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

    // The six kwxFFI lanes add a tool through the toolbar's own AddTool*/AddLabel/AddSpacer member,
    // all of which return a tool-item wrapper and take the binding's id/kind/bitmap spelling. The
    // C++/Python/Ruby path below (ParentName().Function("AddTool(")) names no callable member in
    // any of those bindings.
    if (code.is_ffi() && node->get_Parent() && node->get_Parent()->is_ToolBar() &&
        (node->is_Gen(gen_auitool) || node->is_Gen(gen_tool)))
    {
        GenFfiAuiToolCode(code);
        return;
    }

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
