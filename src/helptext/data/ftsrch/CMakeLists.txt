# ftsrch — Full-text search library
# Builds independently of wxWidgets, only depends on snowball + uni-algo.
#
# Two providers are available, selected by WXUI_RUST_FTSRCH (declared in
# cmake/rust_modules.cmake):
#   OFF — the nine C++ sources (the default, and the revert path)
#   ON  — ftsrch_rust_bridge.cpp over the Rust staticlib
# stemmer.cpp is compiled in both branches because the Rust bridge needs
# SnowballStemmer::AsFunction() to feed the Rust dictionary.

# ###################### uni-algo #######################
# Unicode algorithms (header-only) — UTF-8 word segmentation for the tokenizer
FetchContent_Declare(
    uni-algo
    GIT_REPOSITORY https://github.com/uni-algo/uni-algo.git
    GIT_TAG v1.2.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(uni-algo)

if(WXUI_RUST_FTSRCH)
    add_library(ftsrch STATIC
        ftsrch_rust_bridge.cpp
        stemmer.cpp
    )

    # The archive is always the cargo `dev` profile: it is config-independent,
    # so a Release C++ build still links an unoptimized Rust archive. That is
    # deliberate for now — switching on CMAKE_BUILD_TYPE would break the
    # multi-config generator, which has no CMAKE_BUILD_TYPE at configure time.
    wxui_rust_staticlib(WXUI_FTSRCH_RUST_ARCHIVE
        ${CMAKE_CURRENT_LIST_DIR}/../../../../rust
        ftsrch_core
        debug)
    add_dependencies(ftsrch cargo_ftsrch_core)
else()
    add_library(ftsrch STATIC
        collection.cpp
        compressor.cpp
        dictionary.cpp
        ftsrch.cpp
        index_file.cpp
        phrase_table.cpp
        query.cpp
        stemmer.cpp
        tokenizer.cpp
    )
endif()

target_include_directories(ftsrch PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ftsrch PUBLIC
    snowball_stemmer
    uni-algo::uni-algo
)

if(WXUI_RUST_FTSRCH)
    # The Rust archive is a plain static library with no CMake target, so it is
    # linked by path. PUBLIC because a consumer that links ftsrch needs the
    # Rust symbols resolved as well.
    #
    # A Rust staticlib does not carry its Windows import libraries, so the
    # list cargo prints with `--print native-static-libs` must be linked
    # alongside it. Without these the final executable link fails on
    # closesocket / NtReadFile / getaddrinfo and friends.
    target_link_libraries(ftsrch PUBLIC
        ${WXUI_FTSRCH_RUST_ARCHIVE}
        ws2_32
        ntdll
        userenv
        dbghelp
        unwind
    )
endif()

set_target_properties(ftsrch PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# Precompiled headers — headers used by most ftsrch translation units.
target_precompile_headers(ftsrch PRIVATE
    <algorithm>
    <bit>
    <cassert>
    <cstddef>
    <cstdint>
    <cstring>
    <expected>
    <filesystem>
    <memory>
    <optional>
    <span>
    <string>
    <string_view>
    <utility>
    <vector>
)
