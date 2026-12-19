/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxCheckBox generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2022 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/checkbox.h>  // wxCheckBox class interface

#include "code.h"                        // Code -- Helper class for generating code
#include "ffi_names.h"                   // GetGoParentRef
#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "node.h"                        // Node class
#include "project_handler.h"             // ProjectHandler class
#include "utils.h"                       // Utility functions that work with properties
#include "version.h"                     // Version numbers and other constants
#include "wxue_namespace/wxue_string.h"  // wxue::string, wxue::string_view

#include "gen_checkbox.h"

wxObject* CheckBoxGenerator::CreateMockup(Node* node, wxObject* parent)
{
    long style_value = 0;
    if (node->as_string(prop_style).contains("wxALIGN_RIGHT"))
    {
        style_value |= wxALIGN_RIGHT;
    }

    auto* widget = new wxCheckBox(wxStaticCast(parent, wxWindow), wxID_ANY,
                                  node->as_wxString(prop_label), DlgPoint(node, prop_pos),
                                  DlgSize(node, prop_size), style_value | GetStyleInt(node));

    if (node->as_bool(prop_checked))
    {
        widget->SetValue(true);
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool CheckBoxGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (prop->isProp(prop_label))
    {
        wxStaticCast(widget, wxCheckBox)->SetLabel(node->as_wxString(prop_label));
        return true;
    }
    if (prop->isProp(prop_checked))
    {
        wxStaticCast(widget, wxCheckBox)->SetValue(prop->as_bool());
        return true;
    }

    return false;
}

bool CheckBoxGenerator::ConstructionCode(Code& code)
{
    if (code.is_fortran())
    {
        // enable_check = wx_check_box_create(form_window, wxID_ANY(), "Enable", -1, -1, -1, -1,
        //     wxALIGN_RIGHT()) -- (wx_check_box.f90:28).
        code.NodeName().Str(" = wx_check_box_create(").Str(GetFortranParentRef(code.node()));
        code.Comma().Str(GetFortranIdExpression(code.node()));
        code.Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenFortranWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // enable_check = wxCheckBox(frame, KwxFFI.ID_ANY(), "Enable", -1, -1, -1, -1,
        //     KwxFFI.ALIGN_RIGHT())
        code.AddAuto().NodeName().Str(" = wxCheckBox(").Str(GetJuliaParentRef(code.node())).Comma();
        code.Str(GetJuliaIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenJuliaWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local enableCheck = wx_classes.wxCheckBox.Create(frame, wx.ID_ANY, "Enable", -1, -1, -1,
        //     -1, wx.ALIGN_RIGHT) (wxcheckbox_gen.lua:22).
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxCheckBox.Create(")
            .Str(GetLuaJITParentRef(code.node()))
            .Comma();
        code.Str(GetLuaJITIdExpression(code.node())).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenLuaJITWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // enableCheck := wx.NewCheckBox(state.frame.Ptr(), wx.ID_ANY, "Enable", -1, -1, -1, -1,
        //     wx.ALIGN_RIGHT)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxCheckBox"))
            .Str("(")
            .Str(GetGoParentRef(code.node()));
        GenGoWindowIdArg(code);
        code.Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        GenGoWindowPosSizeStyleArgs(code, "0");
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let enable_check = CheckBox::new(&frame, "Enable");
        // CheckBox::new(parent, text) (src/check_box.rs:54) drops the id, size and style, so
        // new_full() is used whenever the node sets any of them (src/check_box.rs:61).
        Node* node = code.node();
        const wxSize size = node->as_wxSize(prop_size);
        const bool has_real_id = code.HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY";
        const std::string style = GetFfiFactoryStyle(code, "0");
        const bool needs_full = size != wxDefaultSize || has_real_id || style != "0";

        code.Str("let ").NodeName();
        code.Str(" = ").Str(GetRustFactoryName("wxCheckBox"));
        code.Str(needs_full ? "::new_full(" : "::new(");
        code.Str(GetRustParentRef(node));
        if (needs_full)
        {
            code.Comma().Str(GetRustIdExpression(node));
        }
        code.Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        if (needs_full)
        {
            code.Comma().Str(GetRustRectFromNode(node));
            code.Comma().Str(style);
        }
        code.Str(")").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // const enableCheck = createWxCheckBox(frame.ptr, ID_ANY, createWxString("Enable").ptr,
        //     -1, -1, -1, -1, ALIGN_RIGHT)!
        code.Str("const ").NodeName();
        code.Str(" = ")
            .Str(GetTypeScriptFactoryName("wxCheckBox"))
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
        code.Str(", createWxString(");
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Str(").ptr");
        GenTypeScriptWindowPosSizeStyleArgs(code, "0");
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
    code.PosSizeFlags(code::allow_scaling, true);

    return true;
}

bool CheckBoxGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_checked))
    {
        if (code.is_julia())
        {
            // set_value!(enable_check, true) -- receiver first, void call carries `!`
            // (wxcheckbox_gen.jl:56).
            code.Str("set_value!(").NodeName().Str(", true").EndFunction();
        }
        else if (code.is_fortran())
        {
            // kwxFortran's wrapper takes an integer, not a logical:
            // `call wx_check_box_set_value(enable_check, 1)` (wx_check_box.f90:89).
            code.Str("call wx_check_box_set_value(").NodeName().Str(", 1").EndFunction();
        }
        else if (code.is_go())
        {
            // kwxGO's CheckBox.SetValue takes an int, not a bool (checkbox_gen.go:65).
            code.NodeName().Function("SetValue(").itoa(1).EndFunction();
        }
        else if (code.is_luajit())
        {
            // kwxLuaJIT: CheckBox:SetValue(value) takes an int (wxcheckbox_gen.lua:52);
            // `_H.from_bool` would also accept true, but the wrapper's C signature is `int`.
            code.NodeName().Function("SetValue(").itoa(1).EndFunction();
        }
        else
        {
            // kwxRust's CheckBox.set_value and every other wrapper's SetValue take a bool
            // (check_box.rs:94); Code::Function() reshapes the Rust member to snake_case.
            code.NodeName().Function("SetValue(").True().EndFunction();
        }
    }
    return true;
}

bool CheckBoxGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                    std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/checkbox.h>", set_src, set_hdr);
    if (node->as_string(prop_validator_variable).size())
    {
        set_src.insert("#include <wx/valgen.h>");
    }
    if (node->HasValue(prop_persist_name) &&
        Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
    {
        set_src.insert("#if wxCHECK_VERSION(3, 3, 1)\n#include <wx/persist/checkbox.h>\n#endif");
    }
    return true;
}

auto CheckBoxGenerator::isLanguagePropSupported(Node* node, GenLang language,
                                                GenEnum::PropName prop)
    -> std::optional<wxue::string>
{
    if (prop == prop_persist_name && language == GenLang::cplusplus &&
        Project.get_LangVersion(GenLang::cplusplus) < CPP_WIDGETS_VERSION_3_3_0)
    {
        return "persist_name requires wxWidgets 3.3.1 or later; no persistence code is generated "
               "for the project's wxWidgets version.";
    }

    return BaseGenerator::isLanguagePropSupported(node, language, prop);
}

int CheckBoxGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCheckBox");

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_checked, "checked")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void CheckBoxGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCheckBoxXmlHandler");
}

//////////////////////////////////////////  Check3StateGenerator
/////////////////////////////////////////////

wxObject* Check3StateGenerator::CreateMockup(Node* node, wxObject* parent)
{
    long style_value = wxCHK_3STATE | GetStyleInt(node);

    auto* widget =
        new wxCheckBox(wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_label),
                       DlgPoint(node, prop_pos), DlgSize(node, prop_size), style_value);

    const auto& state = node->as_string(prop_initial_state);
    if (state == "wxCHK_UNCHECKED")
    {
        widget->Set3StateValue(wxCHK_UNCHECKED);
    }
    else if (state == "wxCHK_CHECKED")
    {
        widget->Set3StateValue(wxCHK_CHECKED);
    }
    else
    {
        widget->Set3StateValue(wxCHK_UNDETERMINED);
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);

    return widget;
}

bool Check3StateGenerator::OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop)
{
    if (prop->isProp(prop_label))
    {
        wxStaticCast(widget, wxCheckBox)->SetLabel(node->as_wxString(prop_label));
        return true;
    }
    if (prop->isProp(prop_initial_state))
    {
        const auto& state = prop->as_string();
        if (state == "wxCHK_UNCHECKED")
        {
            wxStaticCast(widget, wxCheckBox)->Set3StateValue(wxCHK_UNCHECKED);
        }
        else if (state == "wxCHK_CHECKED")
        {
            wxStaticCast(widget, wxCheckBox)->Set3StateValue(wxCHK_CHECKED);
        }
        else
        {
            wxStaticCast(widget, wxCheckBox)->Set3StateValue(wxCHK_UNDETERMINED);
        }
        return true;
    }

    return false;
}

// The four position/size integers every kwxFFI window factory takes. Check3State cannot hand its
// geometry to the Gen*WindowPosSizeStyleArgs() helpers because those take the style as an argument
// and fall back to it only when prop_style is unset; this widget must always carry wxCHK_3STATE, so
// the integers are emitted from here and the style is built separately. The fallbacks match those
// helpers: -1 when unset, and a child control with no declared size falls back to its minimum_size
// so it is not constructed at zero size.
struct Check3StateGeometry
{
    std::string pos_x;
    std::string pos_y;
    std::string size_width;
    std::string size_height;
};

static Check3StateGeometry GetCheck3StateGeometry(Node* node)
{
    Check3StateGeometry geometry;
    const wxPoint position = node->as_wxPoint(prop_pos);
    if (position == wxDefaultPosition)
    {
        geometry.pos_x = "-1";
        geometry.pos_y = "-1";
    }
    else
    {
        geometry.pos_x = std::to_string(position.x);
        geometry.pos_y = std::to_string(position.y);
    }

    wxSize size = node->as_wxSize(prop_size);
    if (size == wxDefaultSize && !node->is_Form())
    {
        size = node->as_wxSize(prop_minimum_size);
    }
    if (size == wxDefaultSize)
    {
        geometry.size_width = "-1";
        geometry.size_height = "-1";
    }
    else
    {
        geometry.size_width = std::to_string(size.x);
        geometry.size_height = std::to_string(size.y);
    }

    return geometry;
}

// "wxCHK_3STATE" plus whatever the node sets. Each lane's flag helper rewrites the combined mask
// into that language's spelling (ior(...) for Fortran, ` | ` for Julia and Rust, ` + ` for LuaJIT),
// so the forced bit cannot be lost. prop_window_style is folded in because CheckBoxGenerator's
// per-lane helpers express it too.
static std::string GetCheck3StateStyleFlags(Node* node)
{
    std::string flags("wxCHK_3STATE");
    for (const PropName prop: { prop_style, prop_window_style })
    {
        if (!node->HasValue(prop))
        {
            continue;
        }
        flags += '|';
        flags += std::string(node->as_string(prop));
    }
    return flags;
}

// The Rect a kwxRust `new_full` builder takes. A declared size is passed through; otherwise
// `Rect::default()` (all four fields -1) lets wxWidgets pick the size. x/y stay -1 because the
// widget is positioned by its sizer, exactly as GenRustFormCtor() spells a form's rect. The type is
// written in full because the generated module does not import `wx::support::Rect`.
static std::string GetRustRectExpression(const Check3StateGeometry& geometry)
{
    if (geometry.size_width == "-1" && geometry.size_height == "-1")
    {
        return "wx::support::Rect::default()";
    }
    return "wx::support::Rect { x: -1, y: -1, width: " + geometry.size_width +
           ", height: " + geometry.size_height + " }";
}

// Applies wxCHK_CHECKED / wxCHK_UNDETERMINED after construction. The operation is the same in every
// lane but is spelled differently, and kwxRust settles on `set3state_value` with no underscore
// between the 3 and `state` (check_box.rs:106) -- Code::Function() would produce
// `set3_state_value`, which no wrapper declares. `wx_constant` is the wx-prefixed name.
static void EmitCheck3StateValue(Code& code, std::string_view wx_constant)
{
    const std::string_view ffi_name = wx_constant.substr(2);
    if (code.is_fortran())
    {
        // wx_check_box_set3state_value(self, state) is a subroutine (wx_check_box.f90:107).
        code.Str("call wx_check_box_set3state_value(")
            .NodeName()
            .Comma()
            .Str(code.FfiConstant(ffi_name))
            .EndFunction();
    }
    else if (code.is_julia())
    {
        // set3state_value!(obj, state) -- receiver first, the void call carries `!`
        // (wxcheckbox_gen.jl:72).
        code.Str("set3state_value!(")
            .NodeName()
            .Comma()
            .Str(code.FfiConstant(ffi_name))
            .EndFunction();
    }
    else if (code.is_rust())
    {
        code.NodeName()
            .Str(".set3state_value(")
            .Str(code.FfiConstant(ffi_name))
            .Str(")")
            .Str(code.get_traits().stmt_end);
    }
    else if (code.is_ffi())
    {
        // Go, LuaJIT and TypeScript spell the member PascalCase and take the value directly.
        code.NodeName().Function("Set3StateValue(").Str(code.FfiConstant(ffi_name)).EndFunction();
    }
    else if (code.is_ruby())
    {
        code.NodeName().Str(".set3state_value(").Add(wx_constant).EndFunction();
    }
    else
    {
        code.NodeName().Function("Set3StateValue(").Add(wx_constant).EndFunction();
    }
}

bool Check3StateGenerator::ConstructionCode(Code& code)
{
    if (!code.is_ffi())
    {
        code.AddAuto().NodeName().CreateClass(false, "wxCheckBox");
        code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
        code.PosSizeForceStyle("wxCHK_3STATE");

        return true;
    }

    // No kwxFFI wrapper has a three-state check box type: the widget is a wxCheckBox carrying
    // wxCHK_3STATE in its style, so every lane calls that class's factory (wx_check_box.f90:28,
    // wxcheckbox_gen.jl:3, wxcheckbox_gen.lua:22, checkbox_gen.go:21, check_box.rs:61,
    // wxCheckBox_gen.ts:65).
    Node* node = code.node();
    const Check3StateGeometry geometry = GetCheck3StateGeometry(node);
    const std::string style_flags = GetCheck3StateStyleFlags(node);

    if (code.is_fortran())
    {
        // checkBox2 = wx_check_box_create(page, wxID_ANY(), "My Checkbox", -1, -1, -1, -1,
        //     wxCHK_3STATE())
        code.NodeName().Str(" = wx_check_box_create(").Str(GetFortranParentRef(node));
        code.Comma().Str(GetFortranIdExpression(node)).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma().Str(geometry.pos_x).Comma().Str(geometry.pos_y);
        code.Comma().Str(geometry.size_width).Comma().Str(geometry.size_height);
        code.Comma().Str(GetFortranFlagExpression(code, style_flags));
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // checkBox2 = wxCheckBox(page, KwxFFI.ID_ANY(), "My Checkbox", -1, -1, -1, -1,
        //     KwxFFI.CHK_3STATE())
        code.AddAuto().NodeName().Str(" = wxCheckBox(").Str(GetJuliaParentRef(node)).Comma();
        code.Str(GetJuliaIdExpression(node)).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma().Str(geometry.pos_x).Comma().Str(geometry.pos_y);
        code.Comma().Str(geometry.size_width).Comma().Str(geometry.size_height);
        code.Comma().Str(GetJuliaFlagExpression(node, style_flags));
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // local checkBox2 = wx_classes.wxCheckBox.Create(page, wx.ID_ANY, "My Checkbox", -1, -1,
        //     -1, -1, wx.CHK_3STATE)
        code.AddAuto()
            .NodeName()
            .Str(" = wx_classes.wxCheckBox.Create(")
            .Str(GetLuaJITParentRef(node))
            .Comma();
        code.Str(GetLuaJITIdExpression(node)).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma().Str(geometry.pos_x).Comma().Str(geometry.pos_y);
        code.Comma().Str(geometry.size_width).Comma().Str(geometry.size_height);
        code.Comma().Str(GetLuaJITFlagExpression(node, style_flags));
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // checkBox2 := wx.NewCheckBox(page.Ptr(), wx.ID_ANY, "My Checkbox", -1, -1, -1, -1,
        //     wx.CHK_3STATE)
        code.NodeName()
            .Str(" := ")
            .Str(GetGoFactoryName("wxCheckBox"))
            .Str("(")
            .Str(GetGoParentRef(node));
        GenGoWindowIdArg(code);
        code.Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma().Str(geometry.pos_x).Comma().Str(geometry.pos_y);
        code.Comma().Str(geometry.size_width).Comma().Str(geometry.size_height);
        code.Comma().Add(style_flags);
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // let check_box2 = CheckBox::new_full(&page, constants::ID_ANY(), "My Checkbox",
        //     wx::support::Rect::default(), constants::CHK_3STATE());
        // The full builder is used because the short `new` hard-codes style 0, which would drop
        // wxCHK_3STATE.
        std::string id_name("ID_ANY");
        if (code.HasValue(prop_id) && node->as_string(prop_id) != "wxID_ANY")
        {
            id_name = std::string(node->as_string(prop_id));
            if (id_name.starts_with("wx"))
            {
                id_name.erase(0, 2);
            }
        }
        code.Str("let ").NodeName().Str(" = ").Str(GetRustFactoryName("wxCheckBox"));
        code.Str("::new_full(").Str(GetRustParentRef(node)).Comma();
        code.Str(code.FfiConstant(id_name)).Comma();
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Comma()
            .Str(GetRustRectExpression(geometry))
            .Comma()
            .Str(GetRustFlagExpression(node, style_flags))
            .Str(")")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_typescript())
    {
        // const checkBox2 = createWxCheckBox(page.ptr, ID_ANY, createWxString("My Checkbox").ptr,
        //     -1, -1, -1, -1, CHK_3STATE)!;
        code.Str("const ").NodeName().Str(" = ").Str(GetTypeScriptFactoryName("wxCheckBox"));
        code.Str("(").Str(GetTypeScriptParentRef(node)).Str(", ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        code.Str(", createWxString(");
        if (code.HasValue(prop_label))
        {
            code.QuotedString(prop_label);
        }
        else
        {
            code.Str("\"\"");
        }
        code.Str(").ptr");
        code.Comma().Str(geometry.pos_x).Comma().Str(geometry.pos_y);
        code.Comma().Str(geometry.size_width).Comma().Str(geometry.size_height);
        code.Comma().Add(style_flags);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    // is_ffi() admits only the six lanes handled above.
    return false;
}

bool Check3StateGenerator::SettingsCode(Code& code)
{
    const wxue::string& state = code.node()->as_string(prop_initial_state);
    if (state == "wxCHK_CHECKED")
    {
        EmitCheck3StateValue(code, "wxCHK_CHECKED");
    }
    else if (state == "wxCHK_UNDETERMINED")
    {
        EmitCheck3StateValue(code, "wxCHK_UNDETERMINED");
    }

    return true;
}

bool Check3StateGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                       std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/checkbox.h>", set_src, set_hdr);
    if (node->HasValue(prop_persist_name) &&
        Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
    {
        set_src.insert("#if wxCHECK_VERSION(3, 3, 1)\n#include <wx/persist/checkbox.h>\n#endif");
    }
    // 3-state checkboxes don't support validators
    return true;
}

int Check3StateGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCheckBox");

    ADD_ITEM_PROP(prop_label, "label")

    if (node->as_string(prop_initial_state) == "wxCHK_CHECKED")
    {
        item.append_child("checked").text().set("1");
    }
    else if (node->as_string(prop_initial_state) == "wxCHK_UNDETERMINED")
    {
        item.append_child("checked").text().set("2");
    }

    wxue::string styles(node->as_string(prop_style));
    if (styles.size())
    {
        styles << '|';
    }
    styles << "wxCHK_3STATE";
    GenXrcPreStylePosSize(node, item, styles);

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void Check3StateGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCheckBoxXmlHandler");
}

auto Check3StateGenerator::isLanguagePropSupported(Node* node, GenLang language,
                                                   GenEnum::PropName prop)
    -> std::optional<wxue::string>
{
    if (prop == prop_persist_name && language == GenLang::cplusplus &&
        Project.get_LangVersion(GenLang::cplusplus) < CPP_WIDGETS_VERSION_3_3_0)
    {
        return "persist_name requires wxWidgets 3.3.1 or later; no persistence code is generated "
               "for the project's wxWidgets version.";
    }

    return BaseGenerator::isLanguagePropSupported(node, language, prop);
}
