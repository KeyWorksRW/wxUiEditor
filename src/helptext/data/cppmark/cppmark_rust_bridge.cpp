/////////////////////////////////////////////////////////////////////////////
// Purpose:   Implements cppmark_html.h over the Rust provider's C ABI
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ..\LICENSE
/////////////////////////////////////////////////////////////////////////////

// This translation unit is the C++ side of the Rust cppmark provider. It
// implements the single public entry point of cppmark_html.h by forwarding to
// the C ABI in cppmark_abi.h, which the Rust staticlib exports. Build it
// instead of the twenty-two vendored cmark-gfm sources when WXUI_RUST_CPPMARK
// is ON.
//
// The option bit values are the CMARK_OPT_* constants from cppmark_html.h; the
// crate mirrors the same integers (rust/cppmark/src/options.rs), so the ABI
// takes the integer unchanged and never includes a C++ header.

#include "cppmark_html.h"

#include "cppmark_abi.h"

#include <cstddef>
#include <string>
#include <string_view>

std::string cmark_markdown_to_html(std::string_view text, int options)
{
    // The ABI returns a NUL-terminated buffer whose rendered length is written
    // to out_len; release it with cmark_abi_free using the same out_len. A null
    // return means allocation failed inside the provider.
    std::size_t out_len = 0;
    char* rendered = cmark_abi_markdown_to_html(text.data(), text.size(), options, &out_len);
    if (rendered == nullptr)
    {
        return {};
    }

    // Copy exactly out_len bytes: the buffer has an extra trailing NUL that is
    // not part of the rendered document.
    std::string html(rendered, out_len);
    cmark_abi_free(rendered, out_len);
    return html;
}
