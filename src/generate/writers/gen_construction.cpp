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

// True for the six kwxFFI lanes, whose sizer calls are class-specific rather than the
// C++/Python/Ruby `SizerAdd(...)`/`SizerAddWindow(...)` shape.
[[nodiscard]] static bool IsFfiLanguage(GenLang language)
{
    switch (language)
    {
        case GenLang::fortran:
        case GenLang::go:
        case GenLang::julia:
        case GenLang::luajit:
        case GenLang::rust:
        case GenLang::typescript:
            return true;
        default:
            return false;
    }
}

// The kwxFFI splitter's post-child statement. The wrapper's split member takes a mandatory sash
// position (no binding declares the C++ default), so prop_sashpos is always emitted -- -1 and 0
// both mean "let wxWidgets choose", exactly as the compiled ports spell it
// (kwxGO/samples/splitter/main.go:399, kwxJulia/samples/stc/stc_docmap.jl:37):
//   Fortran    ignored_result = wx_splitter_window_split_vertically(sp, w1, w2, n)
//   Julia      split_vertically(sp, w1, w2, n)               (returns Bool, no '!')
//   LuaJIT     sp:SplitVertically(w1, w2, n)
//   Go         sp.SplitVertically(w1.Ptr(), w2.Ptr(), n)
//   Rust       sp.split_vertically(&w1, &w2, n)
//   TypeScript sp.SplitVertically(w1.ptr, w2.ptr, n)
// Initialize(child) uses the same receiver forms (wx_splitter_window_initialize,
// wx_splitter_window.f90:124; initialize!, wxsplitterwindow_gen.jl:64; :Initialize,
// wxsplitterwindow_gen.lua:68; .Initialize, splitterwindow_gen.go:71; .initialize,
// src/splitter_window.rs:114; .Initialize, wxSplitterWindow_gen.ts:58).
static void EmitFfiSplitterAfterChildren(Code& gen_code, Node* node, GenLang language)
{
    const auto window_ref = [&](Node* child) -> std::string
    {
        Code child_code(child, language);
        child_code.NodeName();
        const std::string name(child_code.GetCode().ToStdString());
        if (language == GenLang::go)
        {
            return name + ".Ptr()";
        }
        if (language == GenLang::typescript)
        {
            return name + ".ptr";
        }
        if (language == GenLang::rust)
        {
            return "&" + name;
        }
        return name;
    };

    if (node->get_ChildCount() == 1)
    {
        GenFfiCall(gen_code, { "wxSplitterWindow", "Initialize", "initialize!" },
                   [&](Code& call)
                   {
                       call.Str(window_ref(node->get_Child(0)));
                   });
        return;
    }
    if (node->get_ChildCount() < 2)
    {
        return;
    }

    const bool is_vertical = node->as_string(prop_splitmode) == "wxSPLIT_VERTICAL";
    GenFfiCall(gen_code,
               { "wxSplitterWindow", is_vertical ? "SplitVertically" : "SplitHorizontally",
                 is_vertical ? "split_vertically" : "split_horizontally", "",
                 FfiFortranResult::logical },
               [&](Code& call)
               {
                   call.Str(window_ref(node->get_Child(0)))
                       .Comma()
                       .Str(window_ref(node->get_Child(1)))
                       .Comma()
                       .itoa(node->as_int(prop_sashpos));
               });

    if (const auto* sash_prop = node->get_PropPtr(prop_sashpos); sash_prop)
    {
        if (const auto sash_pos = sash_prop->as_int(); sash_pos != 0 && sash_pos != -1)
        {
            // SetSashPosition(position, redraw) -- the redraw flag is a required second argument
            // in every binding (splitterwindow_gen.go:91, wx_splitter_window.f90:156,
            // wxsplitterwindow_gen.jl:95, wxsplitterwindow_gen.lua:88, src/splitter_window.rs:134,
            // wxSplitterWindow_gen.ts:78).
            gen_code.Eol();
            GenFfiCall(gen_code, { "wxSplitterWindow", "SetSashPosition", "set_sash_position!" },
                       [&](Code& call)
                       {
                           call.Add(prop_sashpos).Comma().True();
                       });
        }
    }
}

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
        // The six kwxFFI lanes may need their own receiver form for Realize() rather than the
        // C++ `rbnToolBar.Realize()` shape (RibbonToolBarGenerator emits `rbnToolBar.Realize()`,
        // `realize(tb)`, `tb:Realize()`, `rbn_tool_bar.realize()`, or
        // `ignored_result = wx_ribbon_tool_bar_realize(tb)` per lane).
        if (!(gen_code.is_ffi() && generator->AfterChildrenCode(gen_code)))
        {
            gen_code.NodeName().Function("Realize(").EndFunction();
        }
        m_source->writeLine(gen_code);
        return;
    }

    if (type == type_ribbongallery)
    {
        RibbonGalleryGenerator::GenerateGalleryItems(node, m_source, m_language);
        gen_code.clear();
        // The six kwxFFI lanes may need their own receiver form for Realize() rather than the
        // C++ `rbnGallery.Realize()` shape (RibbonGalleryGenerator emits `realize(g)`,
        // `g:Realize()`, `rbn_gallery.realize()`, or
        // `ignored_result = wx_ribbon_gallery_realize(g)` per lane).
        if (!(gen_code.is_ffi() && generator->AfterChildrenCode(gen_code)))
        {
            gen_code.NodeName().Function("Realize(").EndFunction();
        }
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
        if (gen_code.is_ffi())
        {
            // The six kwxFFI lanes add a control through the toolbar's own AddControl(control,
            // label) member, which returns the tool-item wrapper. ParentName().Function() has no
            // FFI spelling for this: it produced `auiToolBarAddControl(slider)` in Julia and
            // `auiToolBar_AddControl(slider)` in Fortran -- neither is a wrapper symbol.
            GenFfiToolBarAddControl(gen_code);
            m_source->writeLine(gen_code);
        }
        else if (parent->is_Type(type_toolbar_form) || parent->is_Type(type_aui_toolbar_form))
        {
            gen_code.Str("AddControl(").as_string(prop_var_name).EndFunction();
            m_source->writeLine(gen_code);
        }
        else
        {
            gen_code.ParentName().Function("AddControl(").NodeName().EndFunction();
            m_source->writeLine(gen_code);
        }
    }
    else if (node->get_GenType() == type_widget && parent->is_Gen(gen_wxChoicebook))
    {
        gen_code.clear();
        if (gen_code.is_python())
        {
            gen_code << "# wxPython 4.2.0 does not support wx.Choicebook.GetControlSizer()";
            gen_code.Eol().Str("# so ").NodeName().Str(" cannot be added to the Choicebook.");
        }
        else if (gen_code.is_ffi())
        {
            // A widget parented directly to a wxChoicebook shares the layout slot beside the
            // wxChoice control, so it is appended through the book's control sizer. Every binding
            // exposes that sizer: wx_book_ctrl_base_get_control_sizer (wx_book_ctrl_base.f90:83),
            // get_control_sizer (wxchoicebook_gen.jl:13), GetControlSizer
            // (wxbookctrlbase_gen.lua:29), GetControlSizer -> unsafe.Pointer
            // (bookctrlbase_gen.go:30, re-wrapped by wx.SizerFromPtr: sizer_gen.go:11),
            // get_control_sizer -> Option<Sizer> (book_ctrl_base.rs:74), GetControlSizer
            // (wxBookCtrlBase_gen.ts:32). Each add_window/AddWindow declares
            // (window, option, flag, border, userData); the C++ shape is
            // Add(item, wxSizerFlags().Expand().Border(wxALL)).
            Node* const book_node = node->get_Parent();
            if (gen_code.is_fortran())
            {
                // The sizer accessor returns a type(wxsizer_t) by value, so it is captured in a
                // BLOCK-scoped local before the append -- passing a function result to the
                // polymorphic INTENT(IN) receiver dummy is not portable, and Fortran needs the
                // local declared ahead of the call anyway (same shape as gen_book_page.cpp).
                gen_code.Str("block")
                    .Eol()
                    .Tab()
                    .Str("type(wxsizer_t) :: control_sizer")
                    .Eol()
                    .Tab()
                    .Str("control_sizer = wx_book_ctrl_base_get_control_sizer(")
                    .NodeName(book_node)
                    .Str(")")
                    .Eol()
                    .Tab()
                    .Str("call wx_sizer_add_window(control_sizer, ")
                    .NodeName()
                    .Str(", 0, ior(wxEXPAND(), wxALL()), 5, c_null_ptr)")
                    .Eol()
                    .Str("end block");
            }
            else if (gen_code.is_julia())
            {
                // add_window! is a plain free function, so the accessor nests as its receiver.
                gen_code.Str("add_window!(get_control_sizer(")
                    .NodeName(book_node)
                    .Str("), ")
                    .NodeName()
                    .Str(", 0, KwxFFI.EXPAND() | KwxFFI.ALL(), 5, C_NULL)");
            }
            else if (gen_code.is_luajit())
            {
                // Colon calls chain: the accessor returns the wrapper, AddWindow is called on it.
                gen_code.NodeName(book_node)
                    .Str(":GetControlSizer():AddWindow(")
                    .NodeName()
                    .Str(", 0, wx.EXPAND + wx.ALL, 5, nil)");
            }
            else if (gen_code.is_go())
            {
                // GetControlSizer returns the raw handle; wx.SizerFromPtr re-wraps it as a
                // borrowed *wx.Sizer (sizer_gen.go:11).
                gen_code.Str("wx.SizerFromPtr(")
                    .NodeName(book_node)
                    .Str(".GetControlSizer()).AddWindow(")
                    .NodeName()
                    .Str(".Ptr(), 0, wx.EXPAND|wx.ALL, 5, nil)");
            }
            else if (gen_code.is_rust())
            {
                // get_control_sizer reports failure through Option, so the Some is unwrapped
                // explicitly; the book always owns this sizer once it exists.
                gen_code.NodeName(book_node)
                    .Str(".get_control_sizer().unwrap().add_window(&")
                    .NodeName()
                    .Str(", 0, constants::EXPAND() | constants::ALL(), 5, std::ptr::null_mut())")
                    .Str(gen_code.get_traits().stmt_end);
            }
            else
            {
                // TypeScript: GetControlSizer returns wxSizer | null, so the result is asserted.
                gen_code.NodeName(book_node)
                    .Str(".GetControlSizer()!.AddWindow(")
                    .NodeName()
                    .Str(".ptr, 0, EXPAND | ALL, 5, null)")
                    .Str(gen_code.get_traits().stmt_end);
            }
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

        if (gen_code.is_ffi())
        {
            EmitFfiSplitterAfterChildren(gen_code, node, m_language);
        }
        else if (node->get_ChildCount() == 1)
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
            // A wxGridBagSizer child takes the wrapper's own positional signature
            // (AddWindow/AddSizer/AddWindowAt/AddSizerAt), not the wxSizerFlags form every other
            // sizer uses -- so it is emitted before the generic per-language sizer-item paths,
            // which would otherwise spell `grid_bag_sizer:Add(...)` (LuaJIT),
            // `grid_bag_sizeradd(...)` (Julia) or `wx_GridBagSizer_add(...)` (Fortran), none of
            // which exists.
            if (parent->is_Gen(gen_wxGridBagSizer) && IsFfiLanguage(m_language))
            {
                GenFfiGridBagChild(m_source, m_language, node->get_Parent(), node,
                                   node->is_Sizer());
                return true;
            }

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

    // A child of a wxGridBagSizer is added through the sizer's own positional members, which no
    // other sizer declares; see GenConstruction() above for why this precedes the per-language
    // wrappers.
    if (node->get_Parent()->is_Gen(gen_wxGridBagSizer) && !node->is_Gen(gen_spacer) &&
        IsFfiLanguage(m_language))
    {
        Code after(node, m_language);
        if (generator->AfterChildrenCode(after))
        {
            m_source->writeLine(after);
        }
        GenFfiGridBagChild(m_source, m_language, node->get_Parent(), node, node->is_Sizer());
        return;
    }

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
