# cppmark — C++ adaptation of cmark-gfm (CommonMark + GFM markdown parser)
# Pure C++23, no external dependencies.
#
# Two providers are available, selected by WXUI_RUST_CPPMARK (declared in
# cmake/rust_modules.cmake):
#   OFF — the twenty-two vendored cmark-gfm sources (the default, and the
#         revert path)
#   ON  — cppmark_rust_bridge.cpp over the Rust staticlib

if(WXUI_RUST_CPPMARK)
    add_library(cppmark STATIC
        cppmark_rust_bridge.cpp
    )

    # The archive is always the cargo `dev` profile: it is config-independent,
    # so a Release C++ build still links an unoptimized Rust archive. That is
    # deliberate for now — switching on CMAKE_BUILD_TYPE would break the
    # multi-config generator, which has no CMAKE_BUILD_TYPE at configure time.
    wxui_rust_staticlib(WXUI_CPPMARK_RUST_ARCHIVE
        ${CMAKE_CURRENT_LIST_DIR}/../../../../rust
        cppmark_core
        debug)
    add_dependencies(cppmark cargo_cppmark_core)
else()
    add_library(cppmark STATIC
        src/blocks.cpp
        src/buffer.cpp
        src/chunk.cpp
        src/cmark.cpp
        src/cmark_ctype.cpp
        src/footnotes.cpp
        src/houdini_href_e.cpp
        src/houdini_html_e.cpp
        src/houdini_html_u.cpp
        src/html.cpp
        src/inlines.cpp
        src/iterator.cpp
        src/linked_list.cpp
        src/map.cpp
        src/node.cpp
        src/references.cpp
        src/registry.cpp
        src/render.cpp
        src/scanners.cpp
        src/syntax_extension.cpp
        src/table.cpp
        src/utf8.cpp
    )
endif()

target_include_directories(cppmark PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_include_directories(cppmark PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(WXUI_RUST_CPPMARK)
    # The Rust archive is a plain static library with no CMake target, so it is
    # linked by path. PUBLIC because a consumer that links cppmark needs the
    # Rust symbols resolved as well.
    #
    # A Rust staticlib does not carry its Windows import libraries, so the list
    # cargo prints with `--print native-static-libs` must be linked alongside
    # it. Without these the final executable link fails on the platform runtime.
    target_link_libraries(cppmark PUBLIC
        ${WXUI_CPPMARK_RUST_ARCHIVE}
        ws2_32
        ntdll
        userenv
        dbghelp
        unwind
    )
endif()

set_target_properties(cppmark PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

# Precompiled headers — stdlib headers used by most cppmark translation units.
target_precompile_headers(cppmark PRIVATE
    <array>
    <cassert>
    <climits>
    <cstdint>
    <cstdio>
    <cstdlib>
    <cstring>
    <memory>
    <string>
    <string_view>
)
