/////////////////////////////////////////////////////////////////////////////
// Purpose:   Implements ftsrch.h over the Rust provider's C ABI
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ..\LICENSE
/////////////////////////////////////////////////////////////////////////////

// This translation unit is the C++ side of the Rust provider. It implements
// the whole public surface of ftsrch.h by forwarding to the C ABI in
// ftsrch_abi.h, which the Rust staticlib exports. Build it instead of the nine
// C++ sources in this directory when WXUI_RUST_FTSRCH is ON.
//
// stemmer.cpp stays compiled in both provider branches because the bridge
// needs SnowballStemmer::AsFunction() to feed the Rust dictionary.

#include "ftsrch.h"

#include "ftsrch_abi.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ftsrch
{

    // -----------------------------------------------------------------------
    //  Stemmer trampoline
    // -----------------------------------------------------------------------

    // The Rust dictionary calls back through ftsrch_stem_fn for every word it
    // lowercases. `ctx` is a std::function<std::string(std::string_view)>*,
    // which is what Index::stem_holder owns.
    //
    // The ABI contract is: write at most out_cap bytes to `out`, return the
    // required length, and let the caller retry with a larger buffer when the
    // return value exceeds out_cap. The Rust side performs that retry, so this
    // trampoline only has to copy what fits and report the true length.

    static size_t stem_trampoline(void* ctx, const char* word, size_t word_len, char* out,
                                  size_t out_cap)
    {
        if (ctx == nullptr || word == nullptr)
        {
            return 0;
        }

        // The Rust side never passes a null stemmer context, so this cast is
        // valid by construction of CreateIndex.
        const std::function<std::string(std::string_view)>& stemmer =
            *static_cast<const std::function<std::string(std::string_view)>*>(ctx);

        const std::string stemmed = stemmer(std::string_view(word, word_len));
        const size_t required = stemmed.size();

        if (out != nullptr && out_cap > 0)
        {
            const size_t copy_length = (required < out_cap) ? required : out_cap;
            stemmed.copy(out, copy_length);
        }

        return required;
    }

    // -----------------------------------------------------------------------
    //  Index
    // -----------------------------------------------------------------------

    class Index
    {
    public:
        ftsrch_handle* handle = nullptr;

        // Keeps the caller's std::function alive for as long as the Rust
        // handle can call back into it. Declared after `handle` so it is
        // destroyed after the handle is released (see IndexDeleter).
        std::unique_ptr<std::function<std::string(std::string_view)>> stem_holder;
    };

    void IndexDeleter::operator()(Index* ptr) const noexcept
    {
        if (ptr == nullptr)
        {
            return;
        }

        // Release the Rust handle first: it may still hold the stemmer
        // context pointer, which stem_holder owns.
        if (ptr->handle != nullptr)
        {
            ftsrch_free(ptr->handle);
            ptr->handle = nullptr;
        }
        delete ptr;
    }

    // Maps a ftsrch_status ordinal back to ftsrch::Error. The ordinals are
    // the hard contract documented in ftsrch_abi.h.
    static Error ToError(ftsrch_status status)
    {
        switch (status)
        {
            case 1:
                return Error::invalid_argument;
            case 2:
                return Error::io_error;
            case 3:
                return Error::corrupt_index;
            case 4:
                return Error::index_not_finalized;
            case 5:
                return Error::index_already_finalized;
            default:
                return Error::none;
        }
    }

    // Converts a std::filesystem::path to the UTF-8, NUL-terminated form
    // ftsrch_save and ftsrch_open_path expect.
    //
    // path::u8string() yields std::u8string, whose char8_t code units are
    // a distinct type; they are narrowed explicitly rather than cast.
    static std::string PathToUtf8(const std::filesystem::path& file_path)
    {
        const std::u8string utf8_path = file_path.u8string();
        std::string narrowed_path;
        narrowed_path.reserve(utf8_path.size());
        for (const char8_t code_unit: utf8_path)
        {
            narrowed_path.push_back(static_cast<char>(code_unit));
        }
        return narrowed_path;
    }

    IndexPtr CreateIndex(IndexOptions options)
    {
        IndexPtr index(new Index());

        ftsrch_stem_fn stem_callback = nullptr;
        void* stem_context = nullptr;

        if (options.stemmer)
        {
            index->stem_holder = std::make_unique<std::function<std::string(std::string_view)>>(
                std::move(options.stemmer));
            stem_callback = &stem_trampoline;
            stem_context = index->stem_holder.get();
        }

        index->handle = ftsrch_new(stem_callback, stem_context);
        if (index->handle == nullptr)
        {
            // Allocation failed inside the Rust provider; the caller sees an
            // empty IndexPtr and no further calls are possible.
            return IndexPtr {};
        }

        return index;
    }

    std::expected<void, Error> AddDocument(Index& index, DocId doc_id, std::string_view title,
                                           std::string_view text)
    {
        if (index.handle == nullptr)
        {
            return std::unexpected(Error::invalid_argument);
        }

        const ftsrch_status status = ftsrch_add_document(index.handle, doc_id, title.data(),
                                                         title.size(), text.data(), text.size());
        if (status != 0)
        {
            return std::unexpected(ToError(status));
        }
        return {};
    }

    std::expected<void, Error> SaveIndex(Index& index, const std::filesystem::path& file_path)
    {
        if (index.handle == nullptr)
        {
            return std::unexpected(Error::invalid_argument);
        }

        const std::string utf8_path = PathToUtf8(file_path);
        const ftsrch_status status = ftsrch_save(index.handle, utf8_path.c_str());
        if (status != 0)
        {
            return std::unexpected(ToError(status));
        }
        return {};
    }

    std::expected<IndexPtr, Error> OpenIndex(const std::filesystem::path& file_path)
    {
        const std::string utf8_path = PathToUtf8(file_path);

        ftsrch_status status = 0;
        ftsrch_handle* handle = ftsrch_open_path(utf8_path.c_str(), &status);
        if (handle == nullptr)
        {
            return std::unexpected(ToError(status));
        }

        IndexPtr index(new Index());
        index->handle = handle;
        return index;
    }

    std::expected<IndexPtr, Error> OpenIndex(std::span<const std::byte> data)
    {
        ftsrch_status status = 0;
        ftsrch_handle* handle =
            ftsrch_open_bytes(std::bit_cast<const uint8_t*>(data.data()), data.size(), &status);
        if (handle == nullptr)
        {
            return std::unexpected(ToError(status));
        }

        IndexPtr index(new Index());
        index->handle = handle;
        return index;
    }

    // Converts the ABI result array into QueryResult values and releases
    // the array (including its title buffers) on every path.
    static std::vector<QueryResult> ConvertResults(ftsrch_result* results, size_t count)
    {
        std::vector<QueryResult> output;
        output.reserve(count);

        for (size_t result_index = 0; result_index < count; ++result_index)
        {
            const ftsrch_result& raw_result = results[result_index];
            std::string title;
            if (raw_result.title != nullptr && raw_result.title_len > 0)
            {
                title.assign(raw_result.title, raw_result.title_len);
            }
            output.push_back({ raw_result.doc_id, raw_result.score, std::move(title) });
        }

        ftsrch_free_results(results, count);
        return output;
    }

    static std::expected<std::vector<QueryResult>, Error>
        RunSearch(const Index& index, std::string_view query, bool incremental)
    {
        if (index.handle == nullptr)
        {
            return std::unexpected(Error::invalid_argument);
        }

        ftsrch_result* results = nullptr;
        size_t count = 0;

        const ftsrch_status status =
            incremental ? ftsrch_search_incremental(index.handle, query.data(), query.size(),
                                                    &results, &count) :
                          ftsrch_search(index.handle, query.data(), query.size(), &results, &count);

        if (status != 0)
        {
            // The Rust entry points zero both out-parameters on failure,
            // so there is nothing to release here.
            return std::unexpected(ToError(status));
        }

        return ConvertResults(results, count);
    }

    std::expected<std::vector<QueryResult>, Error> Search(const Index& index,
                                                          std::string_view query)
    {
        return RunSearch(index, query, false);
    }

    std::expected<std::vector<QueryResult>, Error> SearchIncremental(const Index& index,
                                                                     std::string_view partial_query)
    {
        return RunSearch(index, partial_query, true);
    }

}  // namespace ftsrch
