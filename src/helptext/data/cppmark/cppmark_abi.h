/////////////////////////////////////////////////////////////////////////////
// Purpose:   C ABI contract for the Rust cppmark provider
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ..\LICENSE
/////////////////////////////////////////////////////////////////////////////

// This header is the contract between the C++ bridge
// (cppmark_rust_bridge.cpp) and the Rust staticlib.  It must stay plain C:
// no namespace, no C++ types, no repository headers.  The option bit values
// are mirrored in the crate, so this header never includes cppmark_html.h.

#pragma once

#include <stddef.h>

#if defined(__cplusplus)
extern "C"
{
#endif

    // Renders UTF-8 Markdown to UTF-8 HTML.  `options` carries the
    // CMARK_OPT_* bit values from cppmark_html.h.  The returned buffer is
    // NUL-terminated at out_len and must be released with cmark_abi_free using
    // the same out_len.  Returns NULL on allocation failure.
    char* cmark_abi_markdown_to_html(const char* text, size_t text_len, int options,
                                     size_t* out_len);

    // Frees a buffer returned by cmark_abi_markdown_to_html.  The length must
    // be the out_len reported by that call.
    void cmark_abi_free(char* ptr, size_t len);

#if defined(__cplusplus)
}
#endif
