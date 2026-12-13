/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxRadioBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <algorithm>  // std::max

#include <wx/arrstr.h>    // wxArrayString
#include <wx/radiobox.h>  // wxRadioBox declaration

#include "ffi_names.h"                   // GetGoParentRef, GetJuliaParentRef, ...
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "mockup/mockup_parent.h"        // MockupParent -- Top-level MockUp Parent window
#include "node.h"                        // Node class
#include "pugixml.hpp"                   // xml read/write/create/process
#include "utils.h"                       // Utility functions that work with properties
#include "wxue_namespace/wxue_string.h"  // wxue::string, wxue::string_view

#include "gen_radio_box.h"

using namespace code;

wxObject* RadioBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    const std::vector<NODEPROP_RADIOBOX_ITEM> items = node->as_radiobox_items(prop_contents);
    wxArrayString choices;
    for (const NODEPROP_RADIOBOX_ITEM& item: items)
    {
        choices.Add(item.label.wx());
    }
    if (!choices.Count())
    {
        choices.Add("at least one choice required");
    }

    auto* widget =
        new wxRadioBox(wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_label),
                       DlgPoint(node, prop_pos), DlgSize(node, prop_size), choices,
                       node->as_int(prop_majorDimension), GetStyleInt(node, "rb_"));

    if (int selection = node->as_int(prop_selection); (to_size_t) selection < choices.Count())
    {
        widget->SetSelection(selection);
    }

    // The wxRadioBox constructor has no per-item state parameter, so each item's state has to be
    // applied after the widget is created.
    unsigned int item_index = 0U;
    for (const NODEPROP_RADIOBOX_ITEM& item: items)
    {
        if (item.enabled != "1")
        {
            widget->Enable(item_index, false);
        }
        if (item.show != "1")
        {
            widget->Show(item_index, false);
        }
        if (!item.tooltip.empty())
        {
            widget->SetItemToolTip(item_index, item.tooltip.wx());
        }
        if (!item.helptext.empty())
        {
            widget->SetItemHelpText(item_index, item.helptext.wx());
        }
        ++item_index;
    }

    // This is the only event generated when a button within the box is clicked
    widget->Bind(wxEVT_RADIOBOX, &RadioBoxGenerator::OnRadioBox, this);

    return widget;
}

bool RadioBoxGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (prop->isProp(prop_label))
    {
        wxStaticCast(widget, wxRadioBox)->SetLabel(node->as_wxString(prop_label));
        return true;
    }

    if (prop->isProp(prop_selection))
    {
        wxStaticCast(widget, wxRadioBox)->SetSelection(prop->as_int());
        return true;
    }

    return false;
}

void RadioBoxGenerator::OnRadioBox(wxCommandEvent& event)
{
    if (auto* window = wxStaticCast(event.GetEventObject(), wxRadioBox); window)
    {
        getMockup()->SelectNode(window);
    }
}

// The trailing style argument: prop_style holds the friendly `columns`/`rows` value, and the
// "rb_" prefix maps it to wsRA_SPECIFY_COLS / wxRA_SPECIFY_ROWS (node_constants.cpp:885).
// wxRadioBox always needs one of the two bits -- wxWidgets forces wxRA_SPECIFY_COLS itself when
// neither is set (radiobox.cpp:178), and the model's default style is `columns`. The flag text is
// handed to GenFfiPickerCtor, which spells it in each language's own form.
static std::string GetFfiRadioBoxStyleFlags(Node* node)
{
    wxue::string flags;
    if (node->HasValue(prop_style))
    {
        // as_constant() fills a scratch member on the property, so the node cannot be const.
        flags = node->as_constant(prop_style, "rb_");
    }
    if (flags.empty())
    {
        flags = "wxRA_SPECIFY_COLS";
    }
    return std::string(flags);
}

// The kwxFFI radio-box factories take the choices as a C string table, not as a wrapper array:
// Go takes []string, Fortran a character array, and Julia/LuaJIT/TypeScript/Rust a raw char**
// pointer (wx_radiobox.cpp:13 reads `((char**) choices)[i]`). Each lane therefore has to marshal
// the labels itself, and the buffers must stay alive until the native call returns.
static void EmitFfiRadioBoxCtor(Code& code, const std::vector<NODEPROP_RADIOBOX_ITEM>& model_items)
{
    Node* node = code.node();

    // wxRadioBox needs at least one item: wxRadioBox::Create() calls
    // SetMajorDim(majorDim == 0 ? n : majorDim), which divides by n (radiocmn.cpp:112), so an empty
    // box would divide by zero. CreateMockup() substitutes this same placeholder for the C++
    // preview; every FFI lane needs it too.
    std::vector<NODEPROP_RADIOBOX_ITEM> fallback_items;
    if (model_items.empty())
    {
        NODEPROP_RADIOBOX_ITEM placeholder;
        placeholder.label = "at least one choice required";
        fallback_items.push_back(placeholder);
    }
    const std::vector<NODEPROP_RADIOBOX_ITEM>& items =
        model_items.empty() ? fallback_items : model_items;

    const std::string count = std::to_string(items.size());
    const std::string dimension = node->as_string(prop_majorDimension).empty() ?
                                      std::string("0") :
                                      std::string(node->as_string(prop_majorDimension));
    const std::string style_flags = GetFfiRadioBoxStyleFlags(node);

    if (code.is_go())
    {
        // radioBox := wx.NewRadioBox(page.Ptr(), wx.ID_ANY, "My Radio Box", -1, -1, -1, -1,
        //     []string{"Radio Button "}, 0, wx.RA_SPECIFY_COLS)  (radiobox_gen.go:46)
        // Go takes the labels as a []string, so its factory marshals them itself.
        const FfiPickerCtorOptions options;
        GenFfiPickerCtor(
            code, "wxRadioBox", FfiPickerArgs::labelled_after_size,
            [&](Code& emit)
            {
                emit.Str(", []string{");
                bool first = true;
                for (const NODEPROP_RADIOBOX_ITEM& item: items)
                {
                    if (!first)
                    {
                        emit.Comma();
                    }
                    emit.QuotedString(item.label);
                    first = false;
                }
                emit.Str("}, ").Str(dimension);
            },
            style_flags, options);
        return;
    }

    if (code.is_fortran())
    {
        // radioBox = wx_radio_box_create(page, wxID_ANY(), "My Radio Box", -1, -1, -1, -1,
        //     [character(len=12) :: "Radio Button "], 0, wxRA_SPECIFY_COLS())
        // (wx_radio_box.f90:106; the style dummy is integer(c_int) there, so no c_long cast).
        FfiPickerCtorOptions options;
        options.fortran_style_width = FfiStyleWidth::int_width;
        GenFfiPickerCtor(
            code, "wxRadioBox", FfiPickerArgs::labelled_after_size,
            [&](Code& emit)
            {
                size_t max_len = 1;
                for (const NODEPROP_RADIOBOX_ITEM& item: items)
                {
                    max_len = std::max(max_len, item.label.size());
                }
                // An array constructor requires a type spec, and Fortran requires
                // every element of a character array to share one length parameter, so
                // the longest label sets it. The elements follow `::` separated by
                // commas with no leading comma: `[character(len=13) :: "a", "b"]`.
                emit.Comma().Str("[character(len=").Str(std::to_string(max_len)).Str(") :: ");
                bool first_item = true;
                for (const NODEPROP_RADIOBOX_ITEM& item: items)
                {
                    if (!first_item)
                    {
                        emit.Comma();
                    }
                    emit.QuotedString(item.label);
                    first_item = false;
                }
                emit.Str("], ").Str(dimension);
            },
            style_flags, options);
        return;
    }

    if (code.is_julia())
    {
        // The kwxJulia factory takes `strings::Ptr{Cvoid}` pointing at a NUL-terminated char**
        // (wxradiobox_gen.jl:3). The buffers and the pointer vector have to stay reachable across
        // the call, so they are locals that GC.@preserve roots for the factory expression -- the
        // same shape the compiled port builds (kwxJulia/samples/wizard/wizard_helpers.jl:17-39).
        const std::string stem = FfiLocalName(node, GenLang::julia);
        // Every identifier is emitted by ONE Str() call. Str() runs CheckLineLength(), which can
        // insert a newline before the fragment it is handed, so writing `stem` and its
        // `_items`/`_bufs`/`_ptrs`/`_index`/`_bytes` suffix as two calls let the wrapper break the
        // name in half and Julia parsed the halves as juxtaposed identifiers
        // (quick_mainframe.jl:58).
        const std::string items_var = stem + "_items";
        const std::string bufs_var = stem + "_bufs";
        const std::string ptrs_var = stem + "_ptrs";
        const std::string index_var = stem + "_index";
        const std::string bytes_var = stem + "_bytes";

        FfiPickerCtorOptions options;
        // The binding statement is one string: a break inserted between `radioBox` and ` = ` would
        // leave the assignment target alone on its line, and a break inside the GC.@preserve
        // argument list would end the macro call early. Both are syntax errors.
        options.julia_prefix = ("GC.@preserve " + bufs_var + " " + ptrs_var + " ");
        options.emit_preamble = [&](Code& preamble)
        {
            preamble.Eol(eol_if_needed);
            preamble.Str(items_var + " = [");
            bool first = true;
            for (const NODEPROP_RADIOBOX_ITEM& item: items)
            {
                if (!first)
                {
                    preamble.Comma();
                }
                preamble.QuotedString(item.label);
                first = false;
            }
            preamble.Str("]").Eol();
            preamble.Str(bufs_var + " = Vector{Vector{UInt8}}(undef, length(" + items_var + "))")
                .Eol();
            preamble.Str(ptrs_var + " = Vector{Ptr{UInt8}}(undef, length(" + items_var + "))")
                .Eol();
            preamble.Str("for " + index_var + " in eachindex(" + items_var + ")").Eol();
            preamble.Tab()
                .Str(bytes_var + " = Vector{UInt8}(codeunits(" + items_var + "[" + index_var +
                     "]))")
                .Eol();
            preamble.Tab().Str("push!(" + bytes_var + ", 0x00)").Eol();
            preamble.Tab().Str(bufs_var + "[" + index_var + "] = " + bytes_var).Eol();
            preamble.Tab().Str(ptrs_var + "[" + index_var + "] = pointer(" + bytes_var + ")").Eol();
            preamble.Str("end").Eol();
        };

        GenFfiPickerCtor(
            code, "wxRadioBox", FfiPickerArgs::labelled_after_size,
            [&](Code& emit)
            {
                emit.Comma()
                    .Str("length(" + items_var + "), isempty(" + ptrs_var +
                         ") ? C_NULL : convert(Ptr{Cvoid}, pointer(" + ptrs_var + "))")
                    .Comma()
                    .Str(dimension);
            },
            style_flags, options);
        return;
    }

    if (code.is_luajit())
    {
        // wxRadioBox_Create reads the choices through ((char**) choices)[i], so the array must be
        // a `const char*[]` cdata and its strings must stay anchored (kwxLuaJIT/samples/notebook/
        // notebook.lua:256-272). `radioBoxChoices` holds the Lua strings for the whole block and
        // `radioBoxHeld` anchors the cdata casts, exactly as the compiled port does.
        const std::string stem = FfiLocalName(node, GenLang::luajit);

        FfiPickerCtorOptions options;
        options.emit_preamble = [&](Code& preamble)
        {
            preamble.Eol(eol_if_needed);
            preamble.Str("local ").Str(stem).Str("Choices = {");
            bool first = true;
            for (const NODEPROP_RADIOBOX_ITEM& item: items)
            {
                if (!first)
                {
                    preamble.Comma();
                }
                preamble.QuotedString(item.label);
                first = false;
            }
            preamble.Str("}").Eol();
            preamble.Str("local ")
                .Str(stem)
                .Str("Strings = ffi.new(\"const char*[?]\", math.max(1, #")
                .Str(stem)
                .Str("Choices))")
                .Eol();
            preamble.Str("local ").Str(stem).Str("Held = {}").Eol();
            preamble.Str("for ").Str(stem).Str("Index = 1, #").Str(stem).Str("Choices do").Eol();
            preamble.Tab()
                .Str(stem)
                .Str("Held[")
                .Str(stem)
                .Str("Index] = ffi.cast(\"const char*\", ")
                .Str(stem)
                .Str("Choices[")
                .Str(stem)
                .Str("Index])")
                .Eol();
            preamble.Tab()
                .Str(stem)
                .Str("Strings[")
                .Str(stem)
                .Str("Index - 1] = ")
                .Str(stem)
                .Str("Held[")
                .Str(stem)
                .Str("Index]")
                .Eol();
            preamble.Str("end").Eol();
        };

        GenFfiPickerCtor(
            code, "wxRadioBox", FfiPickerArgs::labelled_after_size,
            [&](Code& emit)
            {
                emit.Comma()
                    .Str("#" + stem + "Choices, " + stem + "Strings")
                    .Comma()
                    .Str(dimension);
            },
            style_flags, options);
        return;
    }

    if (code.is_rust())
    {
        // Both builders take `strings: *mut c_void` -- a char** of NUL-terminated strings
        // (radio_box.rs:92). The Vec<CString> owns the buffers; the pointer vector borrows them and
        // lives until the statement ends, exactly as the compiled port does
        // (kwxRust/samples/widgets/src/helpers_utilc.rs:100-115). The item array carries an
        // explicit type so an empty list still infers (&str cannot be inferred from a bare `[]`).
        const std::string stem = FfiLocalName(node, GenLang::rust);

        FfiPickerCtorOptions options;
        // RadioBox::new_full's style dummy is a plain i32, so no c_long cast.
        options.rust_style_width = FfiStyleWidth::int_width;
        options.rust_rect_geometry = true;
        options.emit_preamble = [&](Code& preamble)
        {
            preamble.Eol(eol_if_needed);
            preamble.Str("let ").Str(stem).Str("_items: [&str; ").Str(count).Str("] = [");
            bool first = true;
            for (const NODEPROP_RADIOBOX_ITEM& item: items)
            {
                if (!first)
                {
                    preamble.Comma();
                }
                preamble.QuotedString(item.label);
                first = false;
            }
            preamble.Str("]").Str(code.get_traits().stmt_end).Eol();
            preamble.Str("let ")
                .Str(stem)
                .Str("_choices: Vec<std::ffi::CString> = ")
                .Str(stem)
                .Str("_items")
                .Eol();
            preamble.Tab().Str(".iter()").Eol();
            preamble.Tab().Str(".map(|s| std::ffi::CString::new(*s).unwrap_or_default())").Eol();
            preamble.Tab().Str(".collect()").Str(code.get_traits().stmt_end).Eol();
            preamble.Str("let mut ")
                .Str(stem)
                .Str("_pointers: Vec<*mut std::os::raw::c_char> = ")
                .Str(stem)
                .Str("_choices.iter().map(|s| s.as_ptr() as *mut _).collect()")
                .Str(code.get_traits().stmt_end)
                .Eol();
        };

        GenFfiPickerCtor(
            code, "wxRadioBox", FfiPickerArgs::labelled_after_size,
            [&](Code& emit)
            {
                emit.Comma()
                    .Str(count)
                    .Comma()
                    .Str(stem + "_pointers.as_mut_ptr() as *mut c_void")
                    .Comma()
                    .Str(dimension);
            },
            style_flags, options);
        return;
    }

    // TypeScript: createWxRadioBox(parent, id, text, left, top, width, height, n, strings,
    // dimension, style) takes `strings: Pointer` (wxRadioBox_gen.ts:200). The `char**` is a
    // BigUint64Array of UTF-8 buffer addresses; the buffers stay referenced by the local array
    // until the call returns (the shape kwxTypeScript/samples/widgets/button.kwxts:103-133 uses).
    const std::string stem = FfiLocalName(node, GenLang::typescript);

    FfiPickerCtorOptions options;
    // createWxRadioBox declares `text: string | Pointer` and `style: number` -- the picker dummies
    // declare `style: bigint`.
    options.typescript_wrapped_label = true;
    options.typescript_bigint_style = false;
    options.emit_preamble = [&](Code& preamble)
    {
        preamble.Eol(eol_if_needed);
        preamble.Str("const ").Str(stem).Str("Choices = [");
        bool first = true;
        for (const NODEPROP_RADIOBOX_ITEM& item: items)
        {
            if (!first)
            {
                preamble.Comma();
            }
            preamble.QuotedString(item.label);
            first = false;
        }
        preamble.Str("]").Str(code.get_traits().stmt_end).Eol();
        preamble.Str("const ")
            .Str(stem)
            .Str("Buffers = ")
            .Str(stem)
            .Str("Choices.map((s) => new TextEncoder().encode(s + \"\\0\"))")
            .Str(code.get_traits().stmt_end)
            .Eol();
        preamble.Str("const ")
            .Str(stem)
            .Str("Pointers = new BigUint64Array(")
            .Str(stem)
            .Str("Buffers.length)")
            .Str(code.get_traits().stmt_end)
            .Eol();
        preamble.Str("for (let i = 0; i < ").Str(stem).Str("Buffers.length; ++i) {").Eol();
        preamble.Tab().Str("const address = pointerOf(").Str(stem).Str("Buffers[i]);").Eol();
        preamble.Tab().Str(stem).Str("Pointers[i] = address === null ? 0n : address;").Eol();
        preamble.Str("}").Eol();
    };

    GenFfiPickerCtor(
        code, "wxRadioBox", FfiPickerArgs::labelled_after_size,
        [&](Code& emit)
        {
            emit.Comma()
                .Str(stem + "Choices.length, pointerOf(" + stem + "Pointers)")
                .Comma()
                .Str(dimension);
        },
        style_flags, options);
}

bool RadioBoxGenerator::ConstructionCode(Code& code)
{
    const std::vector<NODEPROP_RADIOBOX_ITEM> items = code.node()->as_radiobox_items(prop_contents);

    // The kwxFFI lanes have no per-class constructor expression: the wrapper factories take the
    // full positional list, and the C++ shape `wxRadioBox(page, id, label, ...)` names nothing
    // callable there (radiobox_gen.go:46, wx_radio_box.f90:106).
    if (code.is_ffi())
    {
        EmitFfiRadioBoxCtor(code, items);
        return true;
    }

    wxue::string choice_name;
    if (code.is_cpp() && items.size())
    {
        choice_name = (code.node()->get_NodeName());
        if (choice_name.starts_with("m_"))
        {
            choice_name.erase(0, 2);
        }
        choice_name << "_choices";
        code.Str("wxString ") << choice_name << "[] = {";
        for (const NODEPROP_RADIOBOX_ITEM& item: items)
        {
            code.Eol().Tab().QuotedString(item.label) += ",";
        }
        code.GetCode().pop_back();  // remove the last comma
        code.Eol().Str("};").Eol();
    }

    // The note explains the trailing space this fixture's labels carry; only C++/Python/Ruby reach
    // this point. `#` is a syntax error in Go, Rust and TypeScript and is not a comment in Fortran
    // (which uses `!`) or LuaJIT (which uses `--`), which is why the kwxFFI lanes return above.
    code.AddComment("Trailing spaces added to avoid clipping", true);
    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
    code.Comma().Pos().Comma().WxSize().Comma();
    if (code.is_cpp())
    {
        code.itoa(items.size()).Comma();
        if (items.size())
        {
            code.Str(choice_name);
        }
        else
        {
            code.Str("nullptr");
        }
    }
    else
    {
        code.Str("[");
        for (const NODEPROP_RADIOBOX_ITEM& item: items)
        {
            code.QuotedString(item.label) += ",";
        }
        code.GetCode().pop_back();  // remove the last comma
        code << "]";
    }
    code.Comma().CheckLineLength(3).as_string(prop_majorDimension);
    code.Comma().Style("rb_");
    if (code.HasValue(prop_window_name))
    {
        code.Comma().Str("wxDefaultValidator").Comma().QuotedString(prop_window_name);
    }
    code.EndFunction();

    return true;
}

bool RadioBoxGenerator::SettingsCode(Code& code)
{
    if (const int selection_index = code.IntValue(prop_selection); selection_index > 0)
    {
        if (code.is_fortran())
        {
            // call wx_radio_box_set_selection(radioBox, n) -- receiver first, a subroutine
            // (wx_radio_box.f90:223).
            code.Str("call wx_radio_box_set_selection(")
                .NodeName()
                .Comma()
                .as_string(prop_selection)
                .EndFunction();
        }
        else if (code.is_julia())
        {
            // set_selection!(obj, n) -- the void call carries `!` (wxradiobox_gen.jl:64).
            code.Str("set_selection!(").NodeName().Comma().as_string(prop_selection).EndFunction();
        }
        else
        {
            // Go/TypeScript: .SetSelection(n); LuaJIT: :SetSelection(n); Rust: .set_selection(n).
            code.NodeName().Function("SetSelection(").as_string(prop_selection).EndFunction();
        }
    }

    if (!code.is_cpp())
    {
        return true;
    }

    const std::vector<NODEPROP_RADIOBOX_ITEM> items = code.node()->as_radiobox_items(prop_contents);
    size_t item_index = 0U;
    for (const NODEPROP_RADIOBOX_ITEM& item: items)
    {
        if (item.enabled != "1")
        {
            code.Eol(eol_if_empty)
                .NodeName()
                .Function("Enable(")
                .itoa(item_index)
                .Comma()
                .False()
                .EndFunction();
        }
        if (item.show != "1")
        {
            code.Eol(eol_if_empty)
                .NodeName()
                .Function("Show(")
                .itoa(item_index)
                .Comma()
                .False()
                .EndFunction();
        }
        if (!item.tooltip.empty())
        {
            code.Eol(eol_if_empty)
                .NodeName()
                .Function("SetItemToolTip(")
                .itoa(item_index)
                .Comma()
                .QuotedString(item.tooltip)
                .EndFunction();
        }
        if (!item.helptext.empty())
        {
            code.Eol(eol_if_empty)
                .NodeName()
                .Function("SetItemHelpText(")
                .itoa(item_index)
                .Comma()
                .QuotedString(item.helptext)
                .EndFunction();
        }
        ++item_index;
    }

    return true;
}

bool RadioBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/radiobox.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }

    return true;
}

// ../../wxSnapShot/src/xrc/xh_radbx.cpp
// ../../../wxWidgets/src/xrc/xh_radbx.cpp

int RadioBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxRadioBox");

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_PROP(prop_majorDimension, "dimension")
    ADD_ITEM_PROP(prop_selection, "selection")

    if (node->HasValue(prop_contents))
    {
        auto content = item.append_child("content");
        // XRC has no support for per-item state, so only the label is written.
        const std::vector<NODEPROP_RADIOBOX_ITEM> items = node->as_radiobox_items(prop_contents);
        for (const NODEPROP_RADIOBOX_ITEM& entry: items)
        {
            content.append_child("item").text().set(entry.label);
        }
    }

    GenXrcPreStylePosSize(node, item,
                          (node->as_string(prop_style) == "columns") ? "wxRA_HORIZONTAL" :
                                                                       "wxRA_VERTICAL");
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void RadioBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxRadioBoxXmlHandler");
}
