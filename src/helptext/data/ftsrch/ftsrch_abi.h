/////////////////////////////////////////////////////////////////////////////
// Purpose:   C ABI contract for the Rust ftsrch provider
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ..\LICENSE
/////////////////////////////////////////////////////////////////////////////

// This header is the contract between the C++ bridge
// (ftsrch_rust_bridge.cpp) and the Rust staticlib.  It must stay plain C:
// no namespace, no C++ types, no repository headers.  The Rust side declares
// the identical signatures with #[unsafe(no_mangle)] extern "C".

#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
extern "C"
{
#endif

    // Opaque index handle.  Created by ftsrch_new/ftsrch_open_path/
    // ftsrch_open_bytes, released with ftsrch_free.
    typedef struct ftsrch_handle ftsrch_handle;

    // 0 = ok; otherwise the ftsrch::Error ordinal 1..5 from types.h:
    // 1 = invalid_argument, 2 = io_error, 3 = corrupt_index,
    // 4 = index_not_finalized, 5 = index_already_finalized.
    typedef uint8_t ftsrch_status;

    // Stemmer trampoline supplied by the C++ side.  Writes at most out_cap
    // bytes to out and returns the required length: a return value greater
    // than out_cap means the caller must retry with a larger buffer.
    typedef size_t (*ftsrch_stem_fn)(void* ctx, const char* word, size_t word_len, char* out,
                                     size_t out_cap);

    ftsrch_handle* ftsrch_new(ftsrch_stem_fn stem, void* stem_ctx);
    void ftsrch_free(ftsrch_handle* handle);
    ftsrch_status ftsrch_add_document(ftsrch_handle* handle, uint32_t doc_id, const char* title,
                                      size_t title_len, const char* text, size_t text_len);
    ftsrch_status ftsrch_save(ftsrch_handle* handle, const char* path_utf8);
    ftsrch_handle* ftsrch_open_path(const char* path_utf8, ftsrch_status* out_status);
    ftsrch_handle* ftsrch_open_bytes(const uint8_t* data, size_t len, ftsrch_status* out_status);

    // One search hit.  title points into the buffer allocated by the search
    // call and stays valid until ftsrch_free_results is called.
    typedef struct
    {
        uint32_t doc_id;
        float score;
        char* title;
        size_t title_len;
    } ftsrch_result;

    ftsrch_status ftsrch_search(const ftsrch_handle* handle, const char* query, size_t query_len,
                                ftsrch_result** out_results, size_t* out_count);
    ftsrch_status ftsrch_search_incremental(const ftsrch_handle* handle, const char* query,
                                            size_t query_len, ftsrch_result** out_results,
                                            size_t* out_count);
    void ftsrch_free_results(ftsrch_result* results, size_t count);

#if defined(__cplusplus)
}
#endif
