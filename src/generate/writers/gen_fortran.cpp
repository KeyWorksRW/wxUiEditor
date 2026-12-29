/////////////////////////////////////////////////////////////////////////////
// Purpose:   Generate Fortran code via kwxFFI
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "gen_fortran.h"

#include <array>
#include <map>
#include <set>
#include <string>
#include <string_view>

#include <wx/utils.h>  // wxGetEnv

#include "base_generator.h"   // BaseGenerator -- Base widget generator class
#include "code.h"             // Code -- Helper class for generating code
#include "comment_blocks.h"   // Shared generated comment blocks
#include "ffi_names.h"        // GetFfiFormInfo, MakeIdentifier, GetFfiClassName
#include "ffi_roles.h"        // GetFfiRoleOwner
#include "gen_common.h"       // Common component functions
#include "image_gen.h"        // Functions for generating embedded images
#include "image_handler.h"    // ImageHandler class
#include "language_traits.h"  // LanguageStrategy::ClassTypeName
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "write_code.h"       // Write code to Scintilla or file

using namespace GenEnum;

// True when the node's construction emits a Fortran local that the body assigns to. A form is
// declared separately as `form_window`; a menu item is appended straight to its menu (no wrapper
// object); a spacer emits nothing for Fortran. A submenu emits `submenu = wx_menu_create(...)`.
// A pseudo toolbar child (auitool, toolSeparator, auitool_stretchable, ...) is not a wxWidgets
// class at all: it emits a single call on its parent toolbar, so it declares no wrapper local. The
// same holds for the pseudo wxInfoBar child (`infobar_btn`): it emits one
// wx_info_bar_add_button() call on the parent bar, and kwxFortran has no `infobar_btn` module
// nor an `infobar_btn_t` derived type to declare. The pseudo ribbon children (`ribbonButton`,
// `ribbonGalleryItem`) are the same kind of non-class: each emits an AddButton()/Append() call on
// its parent bar or gallery, so `use ribbon_button` / `use ribbon_gallery_item` and
// `type(ribbonbutton_t)` cannot resolve -- kwxFortran has no such module (the build failed with
// "Cannot open module file 'ribbon_button.mod' for reading").
[[nodiscard]] static bool NeedsFortranLocal(Node* node)
{
    if (node->is_Form() || node->is_Gen(gen_wxMenuItem) || node->is_Gen(gen_separator) ||
        node->is_Gen(gen_spacer) || IsFfiToolBarChild(node) || IsFfiInfoBarChild(node) ||
        IsFfiRibbonChild(node))
    {
        return false;
    }
    return true;
}

// The scratch locals the emitted body assigns to, discovered by walking the tree. Grouped because
// the collector accumulates three of them and a long bool& tail is hard to read at the call site.
struct FortranScratchLocals
{
    bool needs_menu_append_result { false };
    bool needs_ignored_logical { false };
    // wxSimpleHtmlListBox.Append returns integer(c_int) (wx_simple_html_list_box.f90:103) and the
    // class exposes no append_string subroutine, so the discarded result needs its own local.
    bool needs_ignored_integer { false };
    bool needs_font_info { false };
    // wx_grid_bag_sizer_add_window/add_sizer/add_spacer are functions returning a wxsizeritem_t
    // (wx_grid_bag_sizer.f90:96/110/124); Fortran cannot discard that, so the result lands in a
    // single fixed local that each add reassigns.
    bool needs_grid_bag_item { false };
    // wx_box_sizer_add_spacer() returns a wxsizeritem_t (wx_box_sizer.f90:40), which Fortran cannot
    // discard, so a spacer with proportion 0 is captured in a fixed local.
    bool needs_spacer_item { false };
    // Every wxAuiToolBar / wxToolBar Add* member returns the tool-item wrapper (wxauitoolbaritem_t
    // / wxtoolbartoolbase_t), a derived type Fortran cannot discard. One fixed local per container
    // class holds each returned item, plus the bitmap handles the Add* member needs.
    bool needs_aui_item { false };
    bool needs_aui_bundle { false };
    bool needs_aui_disabled_bundle { false };
    bool needs_toolbar_item { false };
    bool needs_toolbar_bundle { false };
    bool needs_toolbar_disabled_bundle { false };
    // A wxRibbonToolBar child (ribbonTool) adds itself with wx_ribbon_tool_bar_add_tool(), which
    // returns type(wxribbontoolbartoolbase_t) -- a derived type Fortran cannot discard -- and
    // takes two class(wxbitmap_t) dummies. The result lands in the ribbon_item scratch local
    // (FFI_FORTRAN_RIBBON_ITEM_LOCAL) and the handles in ribbon_item_bmp /
    // ribbon_item_disabled_bmp.
    bool needs_ribbon_item { false };
    // wx_aui_tool_bar_add_tool_bundle / wx_tool_bar_add_tool_bundle take a `class(wxobject_t)`
    // client-data dummy, which c_null_ptr cannot satisfy -- a wxobject_t local with a null ptr is
    // what the compiled port passes (kwxFortran/samples/aui/aui.f90:3651-3658).
    bool needs_no_client_data { false };
    // A ribbonButton adds itself with wx_ribbon_button_bar_add_button(), which takes four
    // class(wxbitmap_t) dummies and returns type(wxribbonbuttonbarbuttonbase_t) -- neither a
    // function result nor c_null_ptr can satisfy those dummies (wx_ribbon_button_bar.f90:205).
    // The handles land in <local>_bmp / <local>_null_bmp and the result in <local>.
    bool needs_ribbon_button_item { false };
    // A ribbonGalleryItem adds itself with wx_ribbon_gallery_append(), which takes one
    // class(wxbitmap_t) dummy and returns type(wxribbongalleryitem_t) (wx_ribbon_gallery.f90:181).
    bool needs_ribbon_gallery_item { false };
};

// A `use` import and, when the set is non-empty, the `only:` list that restricts it. A bare `use`
// re-exports every public entity of the module through the using module, so an import the collector
// synthesizes -- one whose calling symbols it already knows -- records them and the emission writes
// `use <mod>, only: <sym>[, <sym>]`. wx_free_functions needs this: it also publishes
// wx_init_all_image_handlers and wx_shutdown (wx_free_functions.f90:2759/3231), which wx_app
// publishes as well (wx_app.f90:458/265), and the generated module is `use`d by an entry point that
// imports both, so a bare import made both names ambiguous there (quick_main.f90:81/89). Every
// module discovered from a node's class keeps an empty set and therefore emits a bare `use`: its
// surface is the class's own wrapped API, which is not enumerable here.
using FortranImports = std::map<std::string, std::set<std::string>>;

// Free functions the generated body may call whose declaring module no node class names. They all
// live in wx_free_functions, which is imported with an `only:` list rather than bare (see
// FortranImports), so a called name that is missing from that list is a hard `implicit none` error.
// The list is filled by scanning the generated body instead of by per-emitter conditions: a
// condition that drifts from the emitter it mirrors reinstates exactly that error, which is how
// wxFileSelectorDefaultWildcardStr came to be called but not imported (quick_mainframe.f90:102).
static constexpr std::array<std::string_view, 14> s_fortran_free_functions {
    "kwx_system_settings_get_colour",    // EmitFfiColourSetting() (code_gen.cpp)
    "wxFileSelectorDefaultWildcardStr",  // FilePickerGenerator::ConstructionCode()
                                         // (gen_file_picker.cpp) and gen_file_ctrl.cpp
    "wxDirDialogDefaultFolderStr",       // GenericDirCtrlGenerator::ConstructionCode()
                                         // (gen_dir_ctrl.cpp)
    // GenFfiPropertyGridAppend() (gen_common.cpp) passes the property name argument as
    // wxPG_LABEL(). The function is a wx_free_functions member, so a property-grid form that
    // omitted it from the `only:` list failed to compile with "Function 'wxpg_label' at (1) has no
    // IMPLICIT type" (quick_mainframe.f90:95).
    "wxPG_LABEL",  // GenFfiPropertyGridAppend() (gen_common.cpp)
    // Code::GenerateARTBundle() (image_gen.cpp) spells the static-bitmap art bundle as
    // wx_art_provider_get_bitmap_bundle(wxART_TIP(), wxART_OTHER(), width, height). Both art ids
    // are wx_free_functions members, so a static bitmap taken from the art provider failed to
    // compile with "Function 'wxart_tip' at (1) has no IMPLICIT type" (quick_mainframe.f90:96).
    // The art id comes from the form's bitmap property, so any other wxART_* id a .wxui names needs
    // its own entry here -- the scan imports only the names this array lists.
    "wxART_TIP",    // Code::GenerateARTBundle() art id (image_gen.cpp)
    "wxART_OTHER",  // Code::GenerateARTBundle() default art client (image_gen.cpp)
    // A wxAuiToolBar / wxToolBar tool's bitmap property names an art id that becomes an argument of
    // wx_art_provider_get_bitmap_bundle(); wxART_TOOLBAR is the client the toolbar samples pass
    // (kwxFortran/samples/aui/aui.f90:3490).
    "wxART_TOOLBAR",
    // The ribbon-bitmap art ids the quick fixture's ribbonTool (`wxART_FOLDER_OPEN`), ribbonButton
    // (`wxART_GO_BACK`) and ribbonGalleryItem (`wxART_QUESTION` | `wxART_MESSAGE_BOX`) properties
    // name: each becomes an argument of wx_art_provider_get_bitmap() and is a wx_free_functions
    // member, so it needs its own entry here.
    "wxART_FOLDER_OPEN",
    "wxART_GO_BACK",
    "wxART_QUESTION",
    "wxART_MESSAGE_BOX",
    // wxBitmapToggleButtonGenerator::SettingsCode() applies its bitmap properties through
    // wx_any_button_set_*, whose argument comes from Code::GenerateARTBundle(); a wxART_* id the
    // .wxui names is a wx_free_functions member, so it needs its own entry.
    "wxART_FILE_OPEN",
    "wxART_CLOSE",
    // CloseButtonGenerator::ConstructionCode() passes these two art ids to
    // wx_art_provider_get_bitmap_bundle(). wxART_CLOSE is listed above; wxART_BUTTON is its
    // client id.
    "wxART_BUTTON",
};

// Walks the form's node tree and collects the `use` modules, the local declarations and the scratch
// locals the emitted body needs. Modules come from the class each node constructs (wxButton ->
// wx_button) plus the classes that own the generic operations the body calls.
//
// `needs_font_info` is set whenever a node carries a non-default font: GenFont() then emits
// `wx_font_info_create` plus at least one `wx_font_info_set_*` call, and Fortran requires the
// `font_info` derived-type local to be declared before the first executable statement.
static void CollectFortranTree(Node* node, LanguageStrategy* strategy, FortranImports& modules,
                               std::set<std::string>& declarations, FortranScratchLocals& scratch)
{
    if (node == nullptr)
    {
        return;
    }

    // The class the node actually constructs, not its declaration name: a book page is a
    // wxPanel (CreateMockup() builds one and AddPage()s it) and kwxFortran has neither a
    // `book_page` module nor a `bookpage_t` derived type, so the raw decl name made the generated
    // file `use book_page` and `type(bookpage_t)`, which cannot resolve.
    const std::string class_name(GetFfiDeclClass(node));

    // A spacer emits no wrapper object and has no wrapper module of its own (`use spacer` does
    // not exist in kwxFortran); its statement is emitted by SpacerGenerator::ConstructionCode().
    // A proportion-0 spacer lands in the `spacer_item` scratch local through
    // wx_box_sizer_add_spacer(), declared in wx_box_sizer (wx_box_sizer.f90:40).
    if (node->is_Gen(gen_spacer))
    {
        if (node->as_int(prop_proportion) == 0 && node->get_Parent() &&
            !node->get_Parent()->is_Gen(gen_wxGridBagSizer))
        {
            scratch.needs_spacer_item = true;
            modules.try_emplace("wx_box_sizer");
        }
    }

    // A property-grid item/category has no module of its own: the wrapper module is derived from a
    // wx class name, so `propGridCategory`/`propGridItem` produced `use prop_grid_category` and
    // `use prop_grid_item`, neither of which exists (the Fortran build failed with "Cannot open
    // module file 'prop_grid_category.mod'"). Their creators live in wx_property_category and
    // wx_string_property, imported where the append statement needs them.
    //
    // A pseudo toolbar child (auitool, toolSeparator, auitool_stretchable, ...) is the same kind of
    // non-class: it emits a call on its parent toolbar, so the meta name would produce `use
    // auitool` and `type(auitool_t)` -- neither of which exists (the build failed with "Cannot open
    // module file 'auitool.mod'"). The toolbar's own module is collected from the toolbar node
    // itself.
    //
    // The pseudo wxInfoBar child (`infobar_btn`) is the same kind of non-class: its meta name
    // produced `use infobar_btn` and `type(infobar_btn_t)` -- neither of which exists in
    // kwxFortran. The wx_info_bar module its call needs is already collected from the parent
    // wxInfoBar node.
    //
    // The pseudo ribbon children (`ribbonButton`, `ribbonGalleryItem`) are the same kind of
    // non-class: their meta names produced `use ribbon_button` and `use ribbon_gallery_item` --
    // neither module exists in kwxFortran (the build failed with "Cannot open module file
    // 'ribbon_button.mod' for reading"). The wx_ribbon_button_bar / wx_ribbon_gallery modules the
    // calls need are collected from the parent bar and gallery nodes.
    if (!node->is_Gen(gen_propGridCategory) && !node->is_Gen(gen_propGridItem) &&
        !node->is_Gen(gen_spacer) && !IsFfiToolBarChild(node) && !IsFfiInfoBarChild(node) &&
        !IsFfiRibbonChild(node))
    {
        modules.try_emplace(MakeIdentifier(GetFfiClassName(class_name), GenLang::fortran));
    }

    // A toolbar child's Add* member returns the tool-item wrapper, which Fortran assigns to a
    // fixed scratch local. This covers BOTH the pseudo toolbar children (auitool, toolSeparator,
    // auitool_stretchable, ...) AND a real control parented to the toolbar (wxSlider, wxSpinCtrl
    // -- GenConstruction() emits `AddControl` for those, and that member returns the item too).
    // The local's type (and module) depends on the container class: wxauitoolbaritem_t from
    // wx_aui_tool_bar_item for a wxAuiToolBar child, or wxtoolbartoolbase_t from
    // wx_tool_bar_tool_base for a wxToolBar child. The bitmap handle the Add* member takes is a
    // class(wxbitmapbundle_t) wrapper that needs its own declared local (a function result cannot
    // satisfy a polymorphic dummy).
    if (node->get_Parent() && node->get_Parent()->is_ToolBar())
    {
        const bool toolbar_parent =
            node->get_Parent()->is_Gen(gen_wxToolBar) || node->get_Parent()->is_Gen(gen_ToolBar);
        modules.try_emplace(toolbar_parent ? "wx_tool_bar" : "wx_aui_tool_bar");
        // The item wrapper a member returns is the CONTAINER's class: every wxAuiToolBar Add*
        // returns wxAuiToolBarItem, every wxToolBar Add* returns wxToolBarToolBase.
        if (toolbar_parent)
        {
            scratch.needs_toolbar_item = true;
            modules.try_emplace("wx_tool_bar_tool_base");
        }
        else
        {
            scratch.needs_aui_item = true;
            modules.try_emplace("wx_aui_tool_bar_item");
        }
        // The bitmap-handle locals follow the CONTAINER class, because GenFfiAuiToolCode() names
        // them after the item local it picked from the container too. The disabled-face bundle is
        // needed only when the emitted member's signature takes one (every Add* member except the
        // AUI AddToolByLabelBundle, which is emitted when the container is an AUI toolbar and the
        // long-help property is unset).
        const bool takes_bitmap = node->is_Gen(gen_auitool) || node->is_Gen(gen_tool);
        if (takes_bitmap)
        {
            const bool needs_disabled = toolbar_parent || node->HasValue(prop_statusbar);
            if (toolbar_parent)
            {
                scratch.needs_toolbar_bundle = true;
                scratch.needs_toolbar_disabled_bundle = needs_disabled;
            }
            else
            {
                scratch.needs_aui_bundle = true;
                scratch.needs_aui_disabled_bundle = needs_disabled;
            }
            scratch.needs_no_client_data = scratch.needs_no_client_data || needs_disabled;
            modules.try_emplace("wx_bitmap_bundle");
            if (node->as_string(prop_bitmap).contains("Art"))
            {
                // A tool's art-provider bitmap is built by wx_art_provider_get_bitmap_bundle()
                // (wx_art_provider.f90:63), a module no node class names.
                modules.try_emplace("wx_art_provider");
            }
        }
        // A tool whose initial state is not normal is followed by
        // wx_aui_tool_bar_item_set_state(item, state) -- declared in wx_aui_tool_bar_item, a module
        // no node class names (and which the pseudo toolbar children already pull in).
        if (node->is_Gen(gen_auitool) && node->HasProp(prop_initial_state) &&
            node->as_string(prop_initial_state) != "wxAUI_BUTTON_STATE_NORMAL")
        {
            modules.try_emplace("wx_aui_tool_bar_item");
        }
    }

    // A ribbonTool adds itself to its parent wxRibbonToolBar through the six-argument AddTool(),
    // whose result is a wxribbontoolbartoolbase_t Fortran cannot discard and whose two bitmap
    // dummies are class(wxbitmap_t) (wx_ribbon_tool_bar.f90:169). The handles are materialized
    // in declared locals, and the two modules are collected here because the ribbonTool node
    // class name ("ribbonTool") resolves to nothing importable in kwxFortran.
    if (node->is_Gen(gen_ribbonTool))
    {
        scratch.needs_ribbon_item = true;
        modules.try_emplace("wx_ribbon_tool_bar");
        modules.try_emplace("wx_bitmap");
        if (node->HasValue(prop_bitmap) && node->as_string(prop_bitmap).contains("Art"))
        {
            // The art-provider bitmap is built by wx_art_provider_get_bitmap()
            // (wx_art_provider.f90:38), a module no node class names.
            modules.try_emplace("wx_art_provider");
        }
    }

    // A ribbonButton adds itself to its parent wxRibbonButtonBar through the six-argument
    // AddButton(), whose result is a wxribbonbuttonbarbuttonbase_t Fortran cannot discard and
    // whose four bitmap dummies are class(wxbitmap_t) (wx_ribbon_button_bar.f90:205). The handles
    // are materialized in declared locals, and the modules are collected here because the
    // ribbonButton node class name ("ribbonButton") resolves to nothing importable in kwxFortran.
    if (node->is_Gen(gen_ribbonButton))
    {
        scratch.needs_ribbon_button_item = true;
        modules.try_emplace("wx_ribbon_button_bar");
        modules.try_emplace("wx_bitmap");
        if (node->HasValue(prop_bitmap) && node->as_string(prop_bitmap).contains("Art"))
        {
            modules.try_emplace("wx_art_provider");
        }
    }

    // A ribbonGalleryItem adds itself to its parent wxRibbonGallery through the two-argument
    // Append(), whose result is a wxribbongalleryitem_t Fortran cannot discard and whose bitmap
    // dummy is class(wxbitmap_t) (wx_ribbon_gallery.f90:181).
    if (node->is_Gen(gen_ribbonGalleryItem))
    {
        scratch.needs_ribbon_gallery_item = true;
        modules.try_emplace("wx_ribbon_gallery");
        modules.try_emplace("wx_bitmap");
        if (node->HasValue(prop_bitmap) && node->as_string(prop_bitmap).contains("Art"))
        {
            modules.try_emplace("wx_art_provider");
        }
    }

    // A wxRibbonGallery's AfterChildrenCode() emits wx_ribbon_control_realize(): kwxFortran's
    // wx_ribbon_gallery module declares no realize -- the wrapper is the base class procedure
    // (wx_ribbon_control.f90:100), which no node class names.
    if (node->is_Gen(gen_wxRibbonGallery))
    {
        modules.try_emplace("wx_ribbon_control");
    }

    // A static box sizer creates the wxStaticBox handle `<sizer>_box` first
    // (StaticBoxSizerGenerator::ConstructionCode()); the box factory lives in wx_static_box,
    // a module no node class names.
    if (node->is_Gen(gen_wxStaticBoxSizer))
    {
        modules.try_emplace("wx_static_box");
        if (NeedsFortranLocal(node))
        {
            declarations.insert("type(wxstaticbox_t) :: " + FfiLocalName(node, GenLang::fortran) +
                                "_box");
        }
    }

    // A book page is added through wx_book_ctrl_base_add_page(), which is declared in a module no
    // node class names (wx_book_ctrl_base.f90:254). Only BookPage emits that call today, so the
    // import can be restricted to it instead of re-exporting the whole module.
    if (node->is_Gen(gen_BookPage))
    {
        modules["wx_book_ctrl_base"].insert("wx_book_ctrl_base_add_page");
    }

    // A TreePage is added through the owning wxTreebook's own member -- add_page for a top-level
    // page, add_sub_page for one nested in another TreePage (wx_treebook.f90:55/68). Neither is
    // declared in wx_panel, which is the only module the node's class name resolves to, so both are
    // imported explicitly.
    if (node->is_Gen(gen_TreePage))
    {
        // A wxTreebook node names this module too, and its own bare `use` would otherwise be
        // narrowed to the `only:` list this insert creates -- losing wx_treebook_create. Listing it
        // explicitly keeps both call sites resolvable even when only one of them is present.
        std::set<std::string>& treebook_symbols = modules["wx_treebook"];
        treebook_symbols.insert("wx_treebook_create");
        if (node->get_Parent() && node->get_Parent()->is_Type(type_treepage))
        {
            treebook_symbols.insert("wx_treebook_add_sub_page");
        }
        else
        {
            treebook_symbols.insert("wx_treebook_add_page");
        }

        // AfterChildrenCode() expands a page that has sub-pages and is marked expanded.
        if (node->as_bool(prop_expanded))
        {
            treebook_symbols.insert("wx_treebook_expand_node");
        }
    }

    // A widget parented directly to a wxChoicebook is appended through the book's control sizer
    // (gen_construction.cpp), whose accessor is declared in a module no node class names
    // (wx_book_ctrl_base.f90:83).
    if (node->get_GenType() == type_widget && node->get_Parent() &&
        node->get_Parent()->is_Gen(gen_wxChoicebook))
    {
        modules["wx_book_ctrl_base"].insert("wx_book_ctrl_base_get_control_sizer");
    }

    // A wxCollapsiblePane's children and their sizer belong to the content window
    // wx_collapsible_pane_get_pane() returns (wx_collapsible_pane.f90:65); a function result cannot
    // be passed to the polymorphic `class(wxwindow_t)` parent dummy, so SettingsCode() assigns it
    // to this local before the first child is constructed. Fortran requires the declaration before
    // the first executable statement, so it is collected here with the name the emitter spells.
    if (node->is_Gen(gen_wxCollapsiblePane) && node->get_ChildCount() > 0)
    {
        declarations.insert("type(wxwindow_t) :: " + FfiLocalName(node, GenLang::fortran) +
                            "_content");
    }

    // A wxRibbonBar's art provider is materialized in a declared local: the
    // wx_ribbon_bar_set_art_provider dummy is `class(wxribbonartprovider_t)`
    // (wx_ribbon_bar.f90:395), which a function result cannot satisfy. GenFfiRibbonArtProvider()
    // (gen_common.cpp) names the local `<local>_art_provider` and calls the creator in the
    // provider's own module, which no node class names. wxRibbonDefaultArtProvider is an L0 typedef
    // (wx/ribbon/art.h:1088), so the Default theme installs the MSW provider -- the substitution
    // the compiled port makes (kwxFortran/samples/ribbon/ribbon.f90:2171).
    // A wxRibbonPage's icon dummy is `class(wxbitmap_t)`, which a function result cannot
    // satisfy (wx_ribbon_page.f90:103), so RibbonPageGenerator::ConstructionCode() materializes the
    // bitmap in the declared local `<local>_icon` and releases it after the constructor copies it.
    // wxRibbonPanel declares the same dummy (wx_ribbon_panel.f90:168) and its generator does the
    // same, so both nodes take this declaration and the wx_bitmap import.
    // An absent bitmap uses wx_bitmap_create_default(), a module no node class names.
    if (node->is_Gen(gen_wxRibbonPage) || node->is_Gen(gen_wxRibbonPanel))
    {
        declarations.insert("type(wxbitmap_t) :: " + FfiLocalName(node, GenLang::fortran) +
                            "_icon");
        modules.try_emplace("wx_bitmap");
        if (node->HasValue(prop_bitmap) && node->as_string(prop_bitmap).contains("Art"))
        {
            modules.try_emplace("wx_art_provider");
        }
    }

    if (node->is_Gen(gen_wxRibbonBar))
    {
        const std::string provider_class(GetFfiRibbonArtProviderClass(node->as_string(prop_theme)));
        if (!provider_class.empty())
        {
            declarations.insert("type(" + strategy->ClassTypeName(provider_class) +
                                ") :: " + FfiLocalName(node, GenLang::fortran) + "_art_provider");
            modules.try_emplace(GetFfiFortranRibbonArtProviderModule(provider_class));
        }
    }

    // A colour property emits wx_colour_create_utf8 / wx_colour_delete (module wx_colour).
    // Neither is a node class, so the tree walk cannot discover them.
    if (node->HasValue(prop_foreground_colour) || node->HasValue(prop_background_colour))
    {
        std::set<std::string>& colour_symbols = modules["wx_colour"];
        colour_symbols.insert("wx_colour_create_utf8");
        colour_symbols.insert("wx_colour_delete");
    }

    if (NeedsFortranLocal(node))
    {
        // FfiLocalName() is what Code::NodeName() writes into the construction statement, so the
        // declaration and the body agree even when two nodes share the default var_name (every
        // wxStaticText is `m_staticText`).
        //
        // A property-grid item/category local receives the wxpgproperty_t that
        // wx_property_grid_append() returns (wx_property_grid.f90:988) -- not the item's own
        // derived type -- so it must be declared as the base type or the assignment is a type
        // mismatch. The same two nodes need the module that owns the creator function.
        if (node->is_Gen(gen_propGridCategory) || node->is_Gen(gen_propGridItem))
        {
            declarations.insert("type(wxpgproperty_t) :: " + FfiLocalName(node, GenLang::fortran));
            if (node->is_Gen(gen_propGridCategory) ||
                (node->is_Gen(gen_propGridItem) && node->as_string(prop_type) == "Category"))
            {
                // The creator is wx_property_category_create_with_name
                // (wx_property_category.f90:27).
                modules.try_emplace("wx_property_category");
            }
            else
            {
                // Every other property class follows the generated naming contract:
                // wx<Type>Property -> module wx_<type>_property, creator `..._create` --
                // wx_string_property_create (wx_string_property.f90:25), wx_int_property_create
                // (kwxFortran/samples/propgrid/propgrid.f90:2649).
                std::string property_class("wx");
                property_class += node->as_string(prop_type);
                property_class += "Property";
                modules.try_emplace(MakeIdentifier(property_class, GenLang::fortran));
            }
        }
        else
        {
            declarations.insert("type(" + strategy->ClassTypeName(class_name) +
                                ") :: " + FfiLocalName(node, GenLang::fortran));
        }

        // A wxStaticBitmap with a bitmap is built through the bundle overload, which needs the
        // bundle in a declared local: its bitmap dummy is `class(wxbitmapbundle_t)` and a function
        // result cannot satisfy a polymorphic dummy (wx_static_bitmap.f90:41). An art-provider
        // bundle is produced by wx_art_provider_get_bitmap_bundle() (wx_art_provider.f90:63), a
        // module no node class names.
        if (node->is_Gen(gen_wxStaticBitmap) && node->HasValue(prop_bitmap))
        {
            declarations.insert(
                "type(wxbitmapbundle_t) :: " + FfiLocalName(node, GenLang::fortran) + "_bundle");
            if (node->as_string(prop_bitmap).contains("Art"))
            {
                modules.try_emplace("wx_art_provider");
                // The art-provider bundle is owned and released after the constructor copies it.
                modules.try_emplace("wx_bitmap_bundle");
            }
            // An SVG/XPM/embedded bundle decodes through the raw C interface
            // (wxBitmapBundle_CreateFromSVGBase64 / wxBitmap_CreateFromBase64), which the module
            // already imports unconditionally as `use kwxffi` (kwxffi_gen.f90:4).
        }

        // CloseButton builds its art-provider bundle with wx_art_provider_get_bitmap_bundle()
        // (wx_art_provider.f90:63) and passes it to wx_bitmap_button_create_with_bundle(), whose
        // bitmap dummy is `class(wxbitmapbundle_t)` (wx_bitmap_button.f90:53) -- a function result
        // cannot satisfy that dummy, so the handle is materialized in `<local>_bundle` and released
        // with wx_bitmap_bundle_delete() (wx_bitmap_bundle.f90:55) once the constructor copied it.
        // class_name is wxBitmapButton via GetFfiDeclClass(), so neither wx_art_provider nor
        // wx_bitmap_bundle is discovered from the node's class and both are imported here.
        if (node->is_Gen(gen_CloseButton))
        {
            modules.try_emplace("wx_art_provider");
            modules.try_emplace("wx_bitmap_bundle");
            declarations.insert(
                "type(wxbitmapbundle_t) :: " + FfiLocalName(node, GenLang::fortran) + "_bundle");
        }

        // wxBitmapToggleButton takes a real wxBitmap in its constructor (its dummy is
        // `class(wxbitmap_t)`, wx_bitmap_toggle_button.f90:23), so the default bitmap has to be
        // materialized in a declared local -- a function result cannot satisfy the dummy. Each
        // bitmap property's bundle is also assigned to a local before the wx_any_button_set_*
        // call, because those dummies are `class(wxbitmapbundle_t)` too (wx_any_button.f90:91).
        if (node->is_Gen(gen_wxBitmapToggleButton))
        {
            const std::string local(FfiLocalName(node, GenLang::fortran));
            declarations.insert("type(wxbitmap_t) :: " + local + "_null_bitmap");
            modules.try_emplace("wx_bitmap");
            // The setters are declared on wxAnyButton, a module no node class names.
            modules.try_emplace("wx_any_button");

            for (const PropName bitmap_prop:
                 { prop_bitmap, prop_disabled_bmp, prop_pressed_bmp, prop_focus_bmp, prop_current })
            {
                if (!node->HasValue(bitmap_prop))
                {
                    continue;
                }
                const std::string suffix = bitmap_prop == prop_bitmap       ? "bitmap" :
                                           bitmap_prop == prop_disabled_bmp ? "disabled" :
                                           bitmap_prop == prop_pressed_bmp  ? "pressed" :
                                           bitmap_prop == prop_focus_bmp    ? "focus" :
                                                                              "current";
                declarations.insert("type(wxbitmapbundle_t) :: " + local + "_" + suffix);
                if (node->as_string(bitmap_prop).contains("Art"))
                {
                    modules.try_emplace("wx_art_provider");
                    modules.try_emplace("wx_bitmap_bundle");
                }
            }
        }
    }

    // The same condition GenFont() uses to choose the wxFontInfo path rather than the
    // wxSystemSettings.GetFont() one (code_gen.cpp: FontProperty::isDefGuiFont()). Every property
    // GenFont() is called with must be listed: wxAuiNotebook passes the two tab fonts and wxGrid
    // passes prop_label_font and prop_cell_font (gen_aui_notebook.cpp SettingsCode(),
    // gen_grid.cpp GenFfiGridSettings()), and each of those emits the same font_info construction
    // plus a wxFontInfo setter.
    for (const PropName font_prop: { prop_font, prop_selected_tab_font, prop_non_selected_tab_font,
                                     prop_label_font, prop_cell_font })
    {
        if (!node->HasProp(font_prop) || FontProperty(node->get_PropPtr(font_prop)).isDefGuiFont())
        {
            continue;
        }
        scratch.needs_font_info = true;
        // wx_window_set_font() returns logical (wx_window.f90:2257).
        scratch.needs_ignored_logical = true;
        break;
    }

    if (node->get_Parent() && node->get_Parent()->is_Gen(gen_wxMenuBar))
    {
        scratch.needs_menu_append_result = true;
    }

    // A wxGridBagSizer child or spacer is added through a function returning a wxsizeritem_t.
    if (node->get_Parent() && node->get_Parent()->is_Gen(gen_wxGridBagSizer) && !node->is_Form())
    {
        scratch.needs_grid_bag_item = true;
    }

    // The list controls emit wrapper calls whose Fortran result cannot be discarded. Their
    // SettingsCode() uses the same conditions.
    if (node->is_Gen(gen_wxSimpleHtmlListBox) && node->HasValue(prop_contents))
    {
        scratch.needs_ignored_integer = true;
    }
    if (node->is_Gen(gen_wxCheckListBox) && node->HasValue(prop_selection_string))
    {
        scratch.needs_ignored_logical = true;
    }

    // The empty array arguments the generated factories pass are real wrapper objects.
    if (node->is_Gen(gen_wxEditableListBox) && node->HasValue(prop_contents))
    {
        modules["wx_array_string"].insert("wx_array_string_create");
        modules["wx_array_string"].insert("wx_array_string_add");
    }

    // A wxGridBagSizer's growable rows/columns are set through the wxFlexGridSizer module
    // (wx_grid_bag_sizer.f90 declares no such member; the compiled port calls
    // wx_flex_grid_sizer_add_growable_row on the grid bag sizer -- kwxFortran/samples/layout/
    // layout.f90:1015). The module is not the node's own class, so the tree walk cannot find it.
    if (node->is_Gen(gen_wxGridBagSizer) &&
        (node->HasValue(prop_growablecols) || node->HasValue(prop_growablerows)))
    {
        modules.try_emplace("wx_flex_grid_sizer");
    }
    if (node->is_Gen(gen_wxRearrangeCtrl))
    {
        modules["wx_array_string"].insert("wx_array_string_create");
        modules["wx_array_int"].insert("wx_array_int_create");
        // The two array handles gen_common.cpp assigns above wx_rearrange_ctrl_create are named
        // from the node, so several rearrange controls in one form cannot collide.
        const std::string node_name(FfiLocalName(node, GenLang::fortran));
        declarations.insert("type(wxarrayint_t) :: " + node_name + "_order");
        declarations.insert("type(wxarraystring_t) :: " + node_name + "_items");
    }

    // The pickers that take an initial value materialize a wrapper local before the factory call
    // (gen_font_picker.cpp, gen_clr_picker.cpp, gen_date_picker.cpp, gen_time_picker.cpp), because
    // their kwxFFI dummies are a derived type rather than a nullable handle. Fortran requires the
    // declaration before the first executable statement, so it is collected here with the same name
    // the emitter spells.
    //
    // wx_font and wx_date_time are imported bare (try_emplace, empty symbol set): both modules also
    // publish entry points the tree walk cannot enumerate -- the font_info path calls
    // wx_font_create_from_info, and a bare `use` is the only way to keep it available when a form
    // has both a custom font and a font picker.
    if (node->is_Gen(gen_wxFontPickerCtrl))
    {
        modules.try_emplace("wx_font");
        declarations.insert("type(wxfont_t) :: " + FfiLocalName(node, GenLang::fortran) + "_font");
    }
    else if (node->is_Gen(gen_wxColourPickerCtrl))
    {
        // Merges into the set the colour-property branch above may already have created.
        modules["wx_colour"].insert("wx_colour_create_by_name");
        modules["wx_colour"].insert("wx_colour_delete");
        declarations.insert("type(wxcolour_t) :: " + FfiLocalName(node, GenLang::fortran) +
                            "_colour");
    }
    else if (node->is_Gen(gen_wxDatePickerCtrl) || node->is_Gen(gen_wxTimePickerCtrl))
    {
        modules.try_emplace("wx_date_time");
        declarations.insert("type(wxdatetime_t) :: " + FfiLocalName(node, GenLang::fortran) +
                            "_date");
    }
    else if (node->is_Gen(gen_wxCalendarCtrl))
    {
        // gen_calendar_ctrl.cpp materializes a wxDateTime local because wx_calendar_ctrl_create's
        // date dummy is `class(wxdatetime_t)` and cannot be null (wx_calendar_ctrl.f90:45).
        modules.try_emplace("wx_date_time");
        declarations.insert("type(wxdatetime_t) :: " + FfiLocalName(node, GenLang::fortran) +
                            "_date");
    }

    if (node->as_bool(prop_disabled) || node->as_bool(prop_hidden) ||
        (node->is_Gen(gen_wxRichTextCtrl) && node->HasValue(prop_hint)))
    {
        scratch.needs_ignored_logical = true;
    }

    // The splitter's split member returns logical (wx_splitter_window.f90:178) and
    // GenConstruction() discards it, so the capture local must be declared. An AuiNotebook page
    // tooltip (wx_aui_notebook.f90:402) and wxGrid's native-header / drag-column toggles
    // (wx_grid.f90:2238, :2271) return logical too. Initialize() is a subroutine, so a one-child
    // splitter needs nothing.
    if (node->is_Gen(gen_wxSplitterWindow) && node->get_ChildCount() > 1)
    {
        scratch.needs_ignored_logical = true;
    }
    if (node->is_Gen(gen_wxAuiNotebook))
    {
        // AfterChildrenCode() emits wx_aui_notebook_set_page_tool_tip (a logical-returning
        // function, wx_aui_notebook.f90:402) once for every page that carries a tooltip.
        for (const auto& child_node: node->get_ChildNodePtrs())
        {
            if (child_node->HasValue(prop_tooltip))
            {
                scratch.needs_ignored_logical = true;
                break;
            }
        }
    }
    if (node->is_Gen(gen_wxAuiToolBar) || node->is_Gen(gen_wxToolBar) ||
        node->is_Gen(gen_wxRibbonToolBar) || node->is_Gen(gen_wxRibbonButtonBar) ||
        node->is_Gen(gen_wxRibbonGallery))
    {
        // AfterChildrenCode() emits wx_aui_tool_bar_realize / wx_tool_bar_realize /
        // wx_ribbon_tool_bar_realize / wx_ribbon_button_bar_realize / wx_ribbon_control_realize,
        // which return logical (wx_aui_tool_bar.f90:311, wx_tool_bar.f90:374,
        // wx_ribbon_tool_bar.f90:448, wx_ribbon_button_bar.f90:495, wx_ribbon_control.f90:100);
        // Fortran cannot discard it.
        scratch.needs_ignored_logical = true;
    }
    if (node->is_Gen(gen_wxGrid) &&
        (node->as_bool(prop_native_col_header) || node->as_bool(prop_drag_col_move)))
    {
        scratch.needs_ignored_logical = true;
    }

    // wx_search_ctrl_set_hint returns logical (wx_search_ctrl.f90:403) and
    // wx_animation_ctrl_play returns logical (wx_animation_ctrl.f90:132); both results are
    // discarded by the emitters, so Fortran needs the capture local.
    if ((node->is_Gen(gen_wxSearchCtrl) && node->HasValue(prop_hint)) ||
        (node->is_Gen(gen_wxAnimationCtrl) && node->as_bool(prop_play)))
    {
        scratch.needs_ignored_logical = true;
    }

    // wx_html_window_set_page returns integer(c_int) (wx_html_window.f90:202) and
    // wx_html_window_load_page returns logical (wx_html_window.f90:162); gen_html_window.cpp
    // discards both.
    if (node->is_Gen(gen_wxHtmlWindow))
    {
        if (node->HasValue(prop_html_content))
        {
            scratch.needs_ignored_integer = true;
        }
        if (node->HasValue(prop_html_url))
        {
            scratch.needs_ignored_logical = true;
        }
    }

    for (const auto& child: node->get_ChildNodePtrs())
    {
        CollectFortranTree(child.get(), strategy, modules, declarations, scratch);
    }
}

// The scratch writer replays the constructed body after the declarations, because Fortran requires
// every local to be declared before the first executable statement.
class FortranScratchWriter : public WriteCode
{
public:
    void Clear() override { m_text.clear(); }
    [[nodiscard]] const std::string& GetText() const { return m_text; }

protected:
    void doWrite(std::string_view text) override { m_text.append(text); }

private:
    std::string m_text;
};

FortranCodeGenerator::FortranCodeGenerator(Node* form_node) :
    BaseCodeGenerator(GenLang::fortran, form_node)
{
}

void FortranCodeGenerator::GenerateClass(GenLang language, PANEL_PAGE panel_type,
                                         wxProgressDialog* /* progress */)
{
    m_language = language;
    m_panel_type = panel_type;
    ASSERT(m_language == GenLang::fortran);
    m_embedded_images.clear();
    SetImagesForm();
    std::set<std::string> img_include_set;
    CollectImageHeaders(m_form_node, img_include_set);
    ParseImageProperties(m_form_node);

    if (m_header)
    {
        m_header->Clear();
    }
    m_source->Clear();
    SetLanguageIndent(m_source, m_language);
    m_source->SetLastLineBlank();

    // File header comment
    m_source->writeLine(txt_FortranCmtBlock);

    if (m_form_node->is_Gen(gen_Images))
    {
        return;
    }

    const FfiFormInfo info = GetFfiFormInfo(m_form_node, m_language);
    const std::string subroutine = "create_" + info.snake;
    const std::string module = info.basename + "_mod";

    // Fortran requires every local declared before the first executable statement, so the tree is
    // walked once to collect the module import list and every local the body will assign to. The
    // construction body itself is then generated into a scratch writer and replayed after the
    // declarations.
    FortranImports modules { { "kwx_types", {} }, { "kwxffi", {} } };
    // The generic operations the body emits are receiver-first, so the module that declares them is
    // the receiver's class, not the node's: wxWindow (wx_window.f90) and wxTopLevelWindow
    // (wx_top_level_window.f90).
    modules.try_emplace("wx_window");
    modules.try_emplace("wx_top_level_window");
    // Every sizer item is appended through a wxSizer member; the role table names that owner.
    if (const std::string_view sizer_owner = GetFfiRoleOwner("add_window"); !sizer_owner.empty())
    {
        modules.try_emplace(MakeIdentifier(sizer_owner, GenLang::fortran));
    }
    std::set<std::string> declarations;
    FortranScratchLocals scratch_locals;
    CollectFortranTree(m_form_node, get_strategy(), modules, declarations, scratch_locals);

    // The font path calls wx_font_info_create / wx_font_info_set_* (module wx_font_info) and
    // wx_font_create_from_info (module wx_font). Neither is a node class, so the tree walk cannot
    // discover them -- they are owned by the emitted statement, not by a constructed object.
    if (scratch_locals.needs_font_info)
    {
        modules.try_emplace("wx_font");
        modules.try_emplace("wx_font_info");
    }

    FortranScratchWriter scratch;
    scratch.SetTabToSpaces(GetLanguageIndentSize(m_language),
                           GetLanguageIndentWithTabs(m_language));

    WriteCode* const saved_source = m_source;
    m_source = &scratch;
    GenConstruction(m_form_node);
    m_source = saved_source;

    const std::string body_text = scratch.GetText();

    // Now that the body exists, name every free function it actually calls in the wx_free_functions
    // `only:` list. The set keeps the list duplicate-free when several nodes call the same one, and
    // an import is only created when something is referenced -- a bare `use` would re-export
    // wx_shutdown and wx_init_all_image_handlers (see FortranImports). Fortran spells each of these
    // as a call, so the parenthesized form cannot match a longer identifier.
    for (const std::string_view free_function: s_fortran_free_functions)
    {
        if (body_text.contains(std::string(free_function) + '('))
        {
            modules["wx_free_functions"].insert(std::string(free_function));
        }
    }

    m_source->writeLine("module " + module);
    m_source->Indent();
    // The intrinsic module comes first (gfortran requires it before any other `use`), then the
    // wrapper modules in sorted order so the file is stable across runs. A module carrying an
    // `only:` list exposes nothing else through this module -- see FortranImports.
    m_source->writeLine("use, intrinsic :: iso_c_binding");
    for (const auto& [used_module, only_symbols]: modules)
    {
        std::string use_statement = "use " + used_module;
        bool is_first_symbol = true;
        for (const std::string& symbol: only_symbols)
        {
            use_statement += is_first_symbol ? ", only: " : ", ";
            use_statement += symbol;
            is_first_symbol = false;
        }
        m_source->writeLine(use_statement);
    }
    m_source->writeLine("implicit none");
    m_source->Unindent();
    m_source->writeLine("contains");
    m_source->writeLine();
    m_source->Indent();
    m_source->writeLine("subroutine " + subroutine + "(parent, form)");
    m_source->Indent();
    m_source->writeLine("type(c_ptr), intent(in) :: parent");
    m_source->writeLine("type(c_ptr), intent(out) :: form");

    // C3 fixes the entry's signature to two c_ptr arguments, but every kwxFortran wrapper takes
    // and returns derived-type handles. Bridge the two shapes with one local of each kind: the
    // body constructs `form_window` from `parent_window`, and `form` receives form_window%ptr.
    const std::string form_class(GetFfiDeclClass(m_form_node));
    m_source->writeLine("type(wxwindow_t) :: parent_window");
    m_source->writeLine("type(" + get_strategy()->ClassTypeName(form_class) + ") :: form_window");
    for (const std::string& declaration: declarations)
    {
        m_source->writeLine(declaration);
    }
    if (scratch_locals.needs_font_info)
    {
        // GenFont() writes `font_info = wx_font_info_create(...)` and `call
        // wx_font_info_set_*`; both take the declared derived type (wx_font_info.f90:191).
        m_source->writeLine("type(wxfontinfo_t) :: font_info");
    }
    if (scratch_locals.needs_menu_append_result)
    {
        // wx_menu_bar_append() is a function; Fortran cannot discard its integer result.
        m_source->writeLine("integer(c_int) :: menu_index");
    }
    if (scratch_locals.needs_ignored_logical)
    {
        // wx_window_enable()/wx_window_hide() return a logical; Fortran cannot discard it.
        m_source->writeLine("logical :: ignored_result");
    }
    if (scratch_locals.needs_ignored_integer)
    {
        // wx_simple_html_list_box_append() returns integer(c_int); Fortran cannot discard it.
        m_source->writeLine("integer(c_int) :: ignored_int");
    }
    if (scratch_locals.needs_grid_bag_item)
    {
        // The wx_grid_bag_sizer_add_* functions return a wxsizeritem_t that the generated form
        // discards, one add at a time.
        m_source->writeLine("type(wxsizeritem_t) :: gb_item");
    }
    if (scratch_locals.needs_spacer_item)
    {
        // wx_box_sizer_add_spacer() returns a wxsizeritem_t that each spacer reassigns.
        m_source->writeLine("type(wxsizeritem_t) :: spacer_item");
    }
    if (scratch_locals.needs_aui_item)
    {
        // Every wxAuiToolBar Add* member (add_tool_by_label_bundle, add_control, add_separator,
        // add_label, add_spacer, add_stretch_spacer) returns a wxAuiToolBarItem; Fortran cannot
        // discard it, so each call reassigns this fixed local.
        m_source->writeLine(std::string("type(wxauitoolbaritem_t) ::") + " " +
                            std::string(FFI_FORTRAN_AUI_ITEM_LOCAL));
    }
    if (scratch_locals.needs_aui_bundle)
    {
        // The AUI tool's bitmap dummy is class(wxbitmapbundle_t), which a function result cannot
        // satisfy, so the handle is materialized in this local first.
        m_source->writeLine(std::string("type(wxbitmapbundle_t) ::") + " " +
                            std::string(FFI_FORTRAN_AUI_ITEM_LOCAL) + "_bundle");
    }
    if (scratch_locals.needs_aui_disabled_bundle)
    {
        // The AUI tool's add_tool_bundle member takes a disabled-bitmap dummy as well; an empty
        // bundle stands in for wxNullBitmap.
        m_source->writeLine(std::string("type(wxbitmapbundle_t) ::") + " " +
                            std::string(FFI_FORTRAN_AUI_ITEM_LOCAL) + "_disabled_bundle");
    }
    if (scratch_locals.needs_toolbar_item)
    {
        // A wxToolBar Add* member returns a wxToolBarToolBase; Fortran cannot discard it.
        m_source->writeLine(std::string("type(wxtoolbartoolbase_t) ::") + " " +
                            std::string(FFI_FORTRAN_TOOLBAR_ITEM_LOCAL));
    }
    if (scratch_locals.needs_toolbar_bundle)
    {
        m_source->writeLine(std::string("type(wxbitmapbundle_t) ::") + " " +
                            std::string(FFI_FORTRAN_TOOLBAR_ITEM_LOCAL) + "_bundle");
    }
    if (scratch_locals.needs_toolbar_disabled_bundle)
    {
        m_source->writeLine(std::string("type(wxbitmapbundle_t) ::") + " " +
                            std::string(FFI_FORTRAN_TOOLBAR_ITEM_LOCAL) + "_disabled_bundle");
    }
    if (scratch_locals.needs_no_client_data)
    {
        // The add_tool_bundle client-data dummy is `class(wxobject_t)`, which c_null_ptr cannot
        // satisfy; a wxobject_t local with a null ptr is what the compiled port passes
        // (kwxFortran/samples/aui/aui.f90:3651-3658).
        m_source->writeLine("type(wxobject_t) :: no_client_data");
    }
    if (scratch_locals.needs_ribbon_item)
    {
        // wx_ribbon_tool_bar_add_tool() returns a wxRibbonToolBarToolBase (a derived type Fortran
        // cannot discard) and takes two class(wxbitmap_t) dummies, which a function result cannot
        // satisfy (wx_ribbon_tool_bar.f90:169-182).
        m_source->writeLine(std::string("type(wxribbontoolbartoolbase_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_ITEM_LOCAL));
        m_source->writeLine(std::string("type(wxbitmap_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_ITEM_LOCAL) + "_bmp");
        m_source->writeLine(std::string("type(wxbitmap_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_ITEM_LOCAL) + "_disabled_bmp");
    }
    if (scratch_locals.needs_ribbon_button_item)
    {
        // wx_ribbon_button_bar_add_button() returns a wxRibbonButtonBarButtonBase (a derived type
        // Fortran cannot discard) and takes four class(wxbitmap_t) dummies, which neither a
        // function result nor c_null_ptr can satisfy (wx_ribbon_button_bar.f90:205).
        m_source->writeLine(std::string("type(wxribbonbuttonbarbuttonbase_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_BUTTON_ITEM_LOCAL));
        m_source->writeLine(std::string("type(wxbitmap_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_BUTTON_ITEM_LOCAL) + "_bmp");
        m_source->writeLine(std::string("type(wxbitmap_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_BUTTON_ITEM_LOCAL) + "_null_bmp");
    }
    if (scratch_locals.needs_ribbon_gallery_item)
    {
        // wx_ribbon_gallery_append() returns a wxRibbonGalleryItem (a derived type Fortran cannot
        // discard) and takes one class(wxbitmap_t) dummy (wx_ribbon_gallery.f90:181).
        m_source->writeLine(std::string("type(wxribbongalleryitem_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_GALLERY_ITEM_LOCAL));
        m_source->writeLine(std::string("type(wxbitmap_t) ::") + " " +
                            std::string(FFI_FORTRAN_RIBBON_GALLERY_ITEM_LOCAL) + "_bmp");
    }

    if (!m_embedded_images.empty())
    {
        Code scratch_code(m_form_node, m_language);
        WriteImageConstruction(scratch_code);
    }
    m_source->writeLine();
    m_source->writeLine("parent_window%ptr = parent");
    if (scratch_locals.needs_no_client_data)
    {
        // The client-data object starts out null, which is what the C++ path passes as nullptr.
        m_source->writeLine("no_client_data%ptr = c_null_ptr");
        m_source->writeLine("no_client_data%owned = .false.");
    }

    size_t body_start = 0;
    while (body_start <= body_text.size())
    {
        const size_t body_end = body_text.find('\n', body_start);
        const std::string line = body_text.substr(
            body_start, body_end == std::string::npos ? std::string::npos : body_end - body_start);
        if (!line.empty())
        {
            m_source->writeLine(line);
        }
        if (body_end == std::string::npos)
        {
            break;
        }
        body_start = body_end + 1;
    }

    m_source->writeLine("form = form_window%ptr");

    m_source->Unindent();
    m_source->writeLine("end subroutine " + subroutine);
    m_source->Unindent();

    m_source->ResetIndent();
    m_source->writeLine();
    m_source->writeLine("end module " + module);
}
