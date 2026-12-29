/////////////////////////////////////////////////////////////////////////////
// Purpose:   Generate Rust code via kwxFFI
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include "gen_rust.h"

#include <string>

#include <wx/utils.h>  // wxGetEnv

#include "base_generator.h"   // BaseGenerator -- Base widget generator class
#include "code.h"             // Code -- Helper class for generating code
#include "comment_blocks.h"   // Shared generated comment blocks
#include "ffi_names.h"        // GetFfiFormInfo
#include "gen_base.h"         // BaseCodeGenerator -- Generate Src and Hdr files for Base Class
#include "gen_common.h"       // Common component functions
#include "image_gen.h"        // Functions for generating embedded images
#include "image_handler.h"    // ImageHandler class
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "write_code.h"       // Write code to Scintilla or file

using namespace GenEnum;

RustCodeGenerator::RustCodeGenerator(Node* form_node) : BaseCodeGenerator(GenLang::rust, form_node)
{
}

void RustCodeGenerator::GenerateClass(GenLang language, PANEL_PAGE panel_type,
                                      wxProgressDialog* /* progress */)
{
    m_language = language;
    m_panel_type = panel_type;
    ASSERT(m_language == GenLang::rust);
    Code code(m_form_node, m_language);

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
    m_source->writeLine(txt_SlashPlainCmtBlock);

    if (m_form_node->is_Gen(gen_Images))
    {
        return;
    }

    const FfiFormInfo info = GetFfiFormInfo(m_form_node, m_language);
    const bool is_dialog = m_form_node->is_Gen(gen_wxDialog);
    const std::string entry_name = "create_" + info.snake;
    const std::string form_receiver = is_dialog ? "dialog" : "frame";
    // C3 spells the result `Option<wx::Frame>`, but the generated crate has no crate-root
    // re-export -- every wrapper type lives in its own module (wx::frame::Frame). The
    // qualified path is the only spelling that names the port's type.
    const std::string return_type = is_dialog ? "wx::dialog::Dialog" : "wx::frame::Frame";

    // The generated form is a module of the hand-written runner, so an inner attribute is
    // legal here. Every wrapper type is imported unconditionally: the emitted node set is not
    // known until GenConstruction() runs, and an unused import must not fail the build.
    m_source->writeLine("#![allow(unused_imports)]");
    m_source->writeLine();
    m_source->writeLine("use std::os::raw::c_void;");
    m_source->writeLine();
    m_source->writeLine("use wx::array_int::ArrayInt;");
    m_source->writeLine("use wx::array_string::ArrayString;");
    // wxArtProvider is the free-function art provider the static-bitmap bundle expression calls
    // (src/art_provider.rs:75, lib.rs:55), and the property-grid trio each live in their own
    // module with no crate-root re-export (lib.rs:552 listbook, :696 property_category,
    // :697 property_grid, :855 string_property).
    m_source->writeLine("use wx::art_provider::ArtProvider;");
    m_source->writeLine("use wx::listbook::Listbook;");
    m_source->writeLine("use wx::property_category::PropertyCategory;");
    m_source->writeLine("use wx::property_grid::PropertyGrid;");
    m_source->writeLine("use wx::string_property::StringProperty;");
    // The eight widget controls the fixture constructs each live in their own module with no
    // crate-root re-export (lib.rs:23 activity_indicator, :30 animation_ctrl, :108 banner_window,
    // :137 calendar_ctrl, :314 file_ctrl, :378 generic_dir_ctrl, :506 html_window,
    // :796 search_ctrl). Without the imports neither `Type::new` nor `Type::new_full` resolves.
    m_source->writeLine("use wx::activity_indicator::ActivityIndicator;");
    m_source->writeLine("use wx::animation_ctrl::AnimationCtrl;");
    m_source->writeLine("use wx::banner_window::BannerWindow;");
    m_source->writeLine("use wx::bitmap::Bitmap;");
    m_source->writeLine("use wx::box_sizer::BoxSizer;");
    m_source->writeLine("use wx::button::Button;");
    m_source->writeLine("use wx::calendar_ctrl::CalendarCtrl;");
    m_source->writeLine("use wx::check_box::CheckBox;");
    // The picker controls and the radio box each live in their own module with no crate-root
    // re-export (lib.rs:241 date_picker_ctrl, :269 dir_picker_ctrl, :334 file_picker_ctrl,
    // :361 font_picker_ctrl, :711 radio_box, :915 time_picker_ctrl; color_picker_ctrl at :168).
    // The quick fixture constructs all seven, and a bare `RadioBox::new_full` does not resolve
    // without the import.
    m_source->writeLine("use wx::color_picker_ctrl::ColorPickerCtrl;");
    m_source->writeLine("use wx::date_picker_ctrl::DatePickerCtrl;");
    m_source->writeLine("use wx::dir_picker_ctrl::DirPickerCtrl;");
    m_source->writeLine("use wx::file_picker_ctrl::FilePickerCtrl;");
    m_source->writeLine("use wx::font_picker_ctrl::FontPickerCtrl;");
    m_source->writeLine("use wx::radio_box::RadioBox;");
    m_source->writeLine("use wx::time_picker_ctrl::TimePickerCtrl;");
    // The list controls each live in their own module with no crate-root re-export
    // (lib.rs:146 check_list_box, :297 editable_list_box, :546 list_box, :550 list_view,
    // :714 rearrange_ctrl, :807 simple_html_list_box).
    m_source->writeLine("use wx::check_list_box::CheckListBox;");
    // The book controls live in their own modules with no crate-root re-export either
    // (lib.rs:150 choicebook, :615 notebook); `Choicebook::new_full` does not resolve without it.
    m_source->writeLine("use wx::choicebook::Choicebook;");
    m_source->writeLine("use wx::closure::Closure;");
    m_source->writeLine("use wx::colour::Colour;");
    // wxCollapsiblePane constructs through `CollapsiblePane::new_full(&parent, id, label, rect,
    // style)` (src/collapsible_pane.rs:63); the wrapper type lives in its own module with no
    // crate-root re-export (lib.rs:166), so the bare name does not resolve without the import.
    m_source->writeLine("use wx::collapsible_pane::CollapsiblePane;");
    // The command link button is constructed as `CommandLinkButton::new(&page, label, note)`; the
    // wrapper type lives in its own module with no crate-root re-export (lib.rs:184).
    m_source->writeLine("use wx::command_link_button::CommandLinkButton;");
    m_source->writeLine("use wx::constants;");
    m_source->writeLine("use wx::dialog::Dialog;");
    m_source->writeLine("use wx::editable_list_box::EditableListBox;");
    m_source->writeLine("use wx::events;");
    m_source->writeLine("use wx::file_ctrl::FileCtrl;");
    m_source->writeLine("use wx::font::Font;");
    m_source->writeLine("use wx::frame::Frame;");
    // The four sizer classes the grid/wrap generators construct each live in their own module with
    // no crate-root re-export (lib.rs: src/grid_sizer.rs, flex_grid_sizer.rs, grid_bag_sizer.rs,
    // wrap_sizer.rs), so `GridSizer::new` does not resolve without the import.
    m_source->writeLine("use wx::flex_grid_sizer::FlexGridSizer;");
    m_source->writeLine("use wx::grid_bag_sizer::GridBagSizer;");
    m_source->writeLine("use wx::grid_sizer::GridSizer;");
    m_source->writeLine("use wx::wrap_sizer::WrapSizer;");
    m_source->writeLine("use wx::gauge::Gauge;");
    // GenericCalendarCtrl is the alternate wxCalendarCtrl variant the class's use_generic flag
    // selects (src/xml/widgets.xml:508); its wrapper module has no crate-root re-export either.
    m_source->writeLine("use wx::generic_calendar_ctrl::GenericCalendarCtrl;");
    m_source->writeLine("use wx::generic_dir_ctrl::GenericDirCtrl;");
    m_source->writeLine("use wx::html_window::HtmlWindow;");
    m_source->writeLine("use wx::list_box::ListBox;");
    m_source->writeLine("use wx::list_view::ListView;");
    // The menu tree (wxMenuBar > wxMenu) and the status bar / rich text control are wrapper types
    // the form constructs by name. The import list is unconditional because the emitted node set
    // is not known until GenConstruction() runs, and `#![allow(unused_imports)]` covers the rest.
    m_source->writeLine("use wx::menu::Menu;");
    m_source->writeLine("use wx::menu_bar::MenuBar;");
    // kwxNotebook and kwxPanel wrap the notebook/page pair the quick fixture builds; without the
    // imports `Notebook::new` / `Panel::new` do not resolve.
    m_source->writeLine("use wx::notebook::Notebook;");
    m_source->writeLine("use wx::panel::Panel;");
    // wx::radio_button::RadioButton has no crate-root re-export; importing it keeps the radio
    // button type available under its bare name in the generated form.
    m_source->writeLine("use wx::radio_button::RadioButton;");
    m_source->writeLine("use wx::rearrange_ctrl::RearrangeCtrl;");
    m_source->writeLine("use wx::rich_text_ctrl::RichTextCtrl;");
    m_source->writeLine("use wx::search_ctrl::SearchCtrl;");
    m_source->writeLine("use wx::simple_html_list_box::SimpleHtmlListBox;");
    m_source->writeLine("use wx::slider::Slider;");
    m_source->writeLine("use wx::status_bar::StatusBar;");
    m_source->writeLine("use wx::static_bitmap::StaticBitmap;");
    m_source->writeLine("use wx::static_text::StaticText;");
    m_source->writeLine("use wx::std_dialog_button_sizer::StdDialogButtonSizer;");
    m_source->writeLine("use wx::support::NO_PARENT;");
    // SystemSettings::get_colour materializes a wxSystemSettings colour into a Colour local.
    m_source->writeLine("use wx::system_settings::SystemSettings;");
    m_source->writeLine("use wx::text_ctrl::TextCtrl;");
    // ToggleButton::new is emitted for wxToggleButton; the module has no crate-root re-export
    // (lib.rs:925).
    m_source->writeLine("use wx::toggle_button::ToggleButton;");
    // The book/page and button pair the context-help/bmp-toggle classes construct. Each wrapper
    // type lives in its own module with no crate-root re-export (lib.rs:110 bitmap, :121
    // bitmap_toggle_button, :193 context_help_button, :808 simplebook, :947 treebook), so a bare
    // `Simplebook::new_full` / `Treebook::new_full` / `ContextHelpButton::new_full` /
    // `BitmapToggleButton::new_full` does not resolve without the import.
    // BitmapButton::create_with_bundle is emitted for the CloseButton node; the wrapper type
    // lives in its own module with no crate-root re-export (lib.rs:116 bitmap_button).
    m_source->writeLine("use wx::bitmap_button::BitmapButton;");
    m_source->writeLine("use wx::bitmap_toggle_button::BitmapToggleButton;");
    m_source->writeLine("use wx::context_help_button::ContextHelpButton;");
    m_source->writeLine("use wx::simplebook::Simplebook;");
    m_source->writeLine("use wx::treebook::Treebook;");
    // The four containers the quick form builds each live in their own module with no crate-root
    // re-export (lib.rs:74 aui_notebook, :414 grid, :834 splitter_window, :934 tree_ctrl), so
    // `AuiNotebook::new_full`, `Grid::new_full`, `SplitterWindow::new_full` and
    // `TreeCtrl::create2` do not resolve without the import.
    m_source->writeLine("use wx::aui_notebook::AuiNotebook;");
    m_source->writeLine("use wx::grid::Grid;");
    m_source->writeLine("use wx::splitter_window::SplitterWindow;");
    m_source->writeLine("use wx::tree_ctrl::TreeCtrl;");
    // The toolbar tree (wxAuiToolBar + its children), wxInfoBar and the bundle type the tool
    // Add* members take each live in their own module with no crate-root re-export, so the
    // emitted `AuiToolBar::new_full`, `InfoBar::new_full` and `BitmapBundle::create_default`
    // do not resolve without the import (lib.rs:92 aui_tool_bar, :110 bitmap_bundle, :523
    // info_bar).
    m_source->writeLine("use wx::aui_tool_bar::AuiToolBar;");
    m_source->writeLine("use wx::bitmap_bundle::BitmapBundle;");
    m_source->writeLine("use wx::info_bar::InfoBar;");
    // The ribbon bar, the ribbon page, the ribbon panel and the two art providers its theme
    // property installs each live in their own module with no crate-root re-export (lib.rs:728
    // ribbon_bar, :739 ribbon_page, :740 ribbon_panel, :727 ribbon_aui_art_provider,
    // :737 ribbon_msw_art_provider), so `RibbonBar::new_full`, `RibbonPage::new_full`,
    // `RibbonPanel::new_full` and `RibbonMSWArtProvider::create_default` do not resolve without the
    // imports.
    // wxRibbonToolBar lives in its own module as well (lib.rs:742 ribbon_tool_bar), so
    // `RibbonToolBar::new_full` does not resolve without the import either.
    m_source->writeLine("use wx::ribbon_bar::RibbonBar;");
    m_source->writeLine("use wx::ribbon_page::RibbonPage;");
    m_source->writeLine("use wx::ribbon_panel::RibbonPanel;");
    m_source->writeLine("use wx::ribbon_tool_bar::RibbonToolBar;");
    // wxRibbonButtonBar and wxRibbonGallery live in their own modules too (lib.rs:730
    // ribbon_button_bar, :734 ribbon_gallery), so `RibbonButtonBar::new_full` and
    // `RibbonGallery::new_full` do not resolve without the imports either.
    m_source->writeLine("use wx::ribbon_button_bar::RibbonButtonBar;");
    m_source->writeLine("use wx::ribbon_gallery::RibbonGallery;");
    m_source->writeLine("use wx::ribbon_aui_art_provider::RibbonAUIArtProvider;");
    m_source->writeLine("use wx::ribbon_msw_art_provider::RibbonMSWArtProvider;");
    m_source->writeLine();

    m_source->writeLine("pub fn " + entry_name + "(parent: *mut c_void) -> Option<" + return_type +
                        "> {");
    m_source->Indent();
    // The kwxRust constructors take `&impl WxWindow` and expose no public way to wrap a raw
    // parent handle, so the forms are created parentless and the runner keeps the frame as
    // the top window.
    m_source->writeLine("let _ = parent;");
    m_source->writeLine();

    if (!m_embedded_images.empty())
    {
        WriteImageConstruction(code);
        m_source->writeLine();
    }

    GenConstruction(m_form_node);

    // kwxRust binds through a native closure, exactly as the known-good form does: build a Closure
    // over an `extern "C"` handler, then `frame.bind(ID_ANY(), ID_ANY(),
    // events::EVT_CLOSE_WINDOW(), &closure)`. The binding follows the form that actually declares a
    // handler -- quick.wxui puts it on the dialog, not the frame -- so a form with no handler value
    // emits nothing.
    const NodeEvent* close_event = m_form_node->get_Event("wxEVT_CLOSE_WINDOW");
    std::string close_handler;
    if (close_event != nullptr && !close_event->get_value().empty())
    {
        close_handler = "on_" + info.snake + "_close";
        m_source->writeLine();
        m_source->writeLine("let close_closure = Closure::new(" + close_handler +
                            " as *mut c_void, std::ptr::null_mut());");
        m_source->writeLine(wxue::string(form_receiver) +
                            ".bind(constants::ID_ANY(), constants::ID_ANY(), "
                            "events::EVT_CLOSE_WINDOW(), &close_closure);");
    }

    m_source->writeLine();
    m_source->writeLine("Some(" + form_receiver + ")");
    m_source->Unindent();
    m_source->writeLine("}");

    if (!close_handler.empty())
    {
        // The handler skips the event so wxWidgets runs its default close handling (Destroy for a
        // frame, EndModal for a dialog), which is exactly what the known-good form's body does.
        m_source->writeLine();
        m_source->writeLine("extern \"C\" fn " + close_handler +
                            "(_closure: *mut c_void, _data: *mut c_void, event: *mut c_void) {");
        m_source->Indent();
        m_source->writeLine(
            "// wxEVT_CLOSE_WINDOW: Skip(true) so wxWidgets runs its default close");
        m_source->writeLine("// handling (Destroy for a frame, EndModal for a dialog).");
        m_source->writeLine("if !event.is_null() {");
        m_source->Indent();
        m_source->writeLine("unsafe { wx::sys::wxEvent_Skip(event, 1); }");
        m_source->Unindent();
        m_source->writeLine("}");
        m_source->Unindent();
        m_source->writeLine("}");
    }

    m_source->ResetIndent();
}
