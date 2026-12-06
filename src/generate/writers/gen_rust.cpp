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
    // qualified path is the only spelling that names the port's type; recorded in
    // kwxLedger.md Phase 13.
    const std::string return_type = is_dialog ? "wx::dialog::Dialog" : "wx::frame::Frame";

    // The generated form is a module of the hand-written runner, so an inner attribute is
    // legal here. Every wrapper type is imported unconditionally: the emitted node set is not
    // known until GenConstruction() runs, and an unused import must not fail the build.
    m_source->writeLine("#![allow(unused_imports)]");
    m_source->writeLine();
    m_source->writeLine("use std::os::raw::c_void;");
    m_source->writeLine();
    m_source->writeLine("use wx::bitmap::Bitmap;");
    m_source->writeLine("use wx::box_sizer::BoxSizer;");
    m_source->writeLine("use wx::button::Button;");
    m_source->writeLine("use wx::check_box::CheckBox;");
    m_source->writeLine("use wx::closure::Closure;");
    m_source->writeLine("use wx::constants;");
    m_source->writeLine("use wx::dialog::Dialog;");
    m_source->writeLine("use wx::events;");
    m_source->writeLine("use wx::font::Font;");
    m_source->writeLine("use wx::frame::Frame;");
    m_source->writeLine("use wx::gauge::Gauge;");
    // The menu tree (wxMenuBar > wxMenu) and the status bar / rich text control are wrapper types
    // the form constructs by name. The import list is unconditional because the emitted node set
    // is not known until GenConstruction() runs, and `#![allow(unused_imports)]` covers the rest.
    m_source->writeLine("use wx::menu::Menu;");
    m_source->writeLine("use wx::menu_bar::MenuBar;");
    m_source->writeLine("use wx::rich_text_ctrl::RichTextCtrl;");
    m_source->writeLine("use wx::slider::Slider;");
    m_source->writeLine("use wx::status_bar::StatusBar;");
    m_source->writeLine("use wx::static_bitmap::StaticBitmap;");
    m_source->writeLine("use wx::static_text::StaticText;");
    m_source->writeLine("use wx::std_dialog_button_sizer::StdDialogButtonSizer;");
    m_source->writeLine("use wx::support::NO_PARENT;");
    m_source->writeLine("use wx::text_ctrl::TextCtrl;");
    m_source->writeLine();

    m_source->writeLine("pub fn " + entry_name + "(parent: *mut c_void) -> Option<" + return_type +
                        "> {");
    m_source->Indent();
    // The kwxRust constructors take `&impl WxWindow` and expose no public way to wrap a raw
    // parent handle, so the forms are created parentless and the runner keeps the frame as
    // the top window. Filed in kwxFfiIssues.md.
    m_source->writeLine("let _ = parent;");
    m_source->writeLine();

    if (!m_embedded_images.empty())
    {
        WriteImageConstruction(code);
        m_source->writeLine();
    }

    GenConstruction(m_form_node);

    // kwxRust binds through a native closure, exactly as the known-good form does: build a Closure
    // over an `extern "C"` handler, then `frame.bind(ID_ANY(), ID_ANY(), events::EVT_CLOSE_WINDOW(),
    // &closure)`. The binding follows the form that actually declares a handler -- quick.wxui puts
    // it on the dialog, not the frame -- so a form with no handler value emits nothing.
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
        m_source->writeLine("// wxEVT_CLOSE_WINDOW: Skip(true) so wxWidgets runs its default close");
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
