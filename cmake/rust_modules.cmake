# rust_modules.cmake — shared Rust provider options for the ftsrch and cppmark
# static libraries.
#
# Both top-level projects (the root CMakeLists.txt and
# tools/build_resources/CMakeLists.txt) include this file BEFORE they add the
# ftsrch and cppmark subdirectories, so the two trees can never disagree about
# which provider is active.
#
# This file is self-contained: `cmake -P cmake/rust_modules.cmake` must succeed
# as a syntax check, so it references no project variables outside
# `if(DEFINED ...)` guards and it never touches the build graph at file scope.
# cargo is only ever invoked from inside a custom target, and only when one of
# the provider options is ON.

option(WXUI_RUST_FTSRCH "Provide ftsrch from the Rust crate" OFF)
option(WXUI_RUST_CPPMARK "Provide cppmark from the Rust crate" OFF)

if(WXUI_RUST_FTSRCH OR WXUI_RUST_CPPMARK)
    if(MSVC)
        message(FATAL_ERROR
            "WXUI_RUST_FTSRCH/WXUI_RUST_CPPMARK: the Rust provider requires the GNU/MinGW ABI "
            "that this build uses. Turn the Rust provider option off for an MSVC build.")
    endif()

    find_program(WXUI_CARGO_EXECUTABLE cargo)
    if(NOT WXUI_CARGO_EXECUTABLE)
        message(FATAL_ERROR
            "WXUI_RUST_FTSRCH/WXUI_RUST_CPPMARK is enabled but no 'cargo' executable was found "
            "on PATH. Install a Rust toolchain or turn the Rust provider option off.")
    endif()
endif()

# ###################### Rust target triple #######################
# A cache string always wins so a build can be pinned with
# -DWXUI_RUST_TARGET=<triple>. Otherwise the triple is derived from the
# platform. On Windows the C++ side is built with clang64/MinGW, so the default
# is the LLVM-runtime triple x86_64-pc-windows-gnullvm; x86_64-pc-windows-gnu is
# the documented fallback if the linker rejects compiler-rt objects.

set(WXUI_RUST_TARGET "" CACHE STRING
    "Rust target triple for the cargo provider (empty = auto-detect)")

if("${WXUI_RUST_TARGET}" STREQUAL "")
    if(WIN32)
        set(WXUI_RUST_TARGET "x86_64-pc-windows-gnullvm")
    elseif(APPLE)
        if(DEFINED CMAKE_SYSTEM_PROCESSOR AND CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
            set(WXUI_RUST_TARGET "aarch64-apple-darwin")
        else()
            set(WXUI_RUST_TARGET "x86_64-apple-darwin")
        endif()
    elseif(DEFINED CMAKE_SYSTEM_PROCESSOR AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        set(WXUI_RUST_TARGET "aarch64-unknown-linux-gnu")
    else()
        set(WXUI_RUST_TARGET "x86_64-unknown-linux-gnu")
    endif()
endif()

# ###################### cargo static library helper #######################
# wxui_rust_staticlib(<out_var> <crate_path> <crate_name> <profile>)
#
# crate_path  — the cargo workspace root that owns Cargo.toml (its default
#               target directory is therefore <crate_path>/target).
# crate_name  — the Rust library name, e.g. ftsrch_core.
# profile     — "debug" or "release"; this is the cargo output directory name.
#
# Resolves <crate_path>/target/<WXUI_RUST_TARGET>/<profile>/lib<crate_name>.a,
# creates the custom target cargo_<crate_name> that builds it (never run at
# configure time), and returns the archive path in <out_var>.
#
# Note: "debug" maps to cargo's built-in "dev" profile, which is what writes the
# debug/ output directory.

function(wxui_rust_staticlib out_var crate_path crate_name profile)
    if(NOT WXUI_CARGO_EXECUTABLE)
        message(FATAL_ERROR
            "wxui_rust_staticlib(${crate_name}) was called but no cargo toolchain is configured. "
            "Enable WXUI_RUST_FTSRCH or WXUI_RUST_CPPMARK before calling this helper - the "
            "provider options are what locate cargo.")
    endif()

    if(profile STREQUAL "debug")
        set(cargo_profile dev)
    else()
        set(cargo_profile "${profile}")
    endif()

    set(archive
        "${crate_path}/target/${WXUI_RUST_TARGET}/${profile}/lib${crate_name}.a")

    add_custom_target(cargo_${crate_name}
        COMMAND ${WXUI_CARGO_EXECUTABLE} build
            --manifest-path "${crate_path}/Cargo.toml"
            --target "${WXUI_RUST_TARGET}"
            --profile "${cargo_profile}"
        WORKING_DIRECTORY "${crate_path}"
        BYPRODUCTS "${archive}"
        COMMENT "Building Rust static library ${crate_name} for ${WXUI_RUST_TARGET} (${cargo_profile})"
        VERBATIM
        USES_TERMINAL
    )

    set(${out_var} "${archive}" PARENT_SCOPE)
endfunction()
