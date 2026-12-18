/////////////////////////////////////////////////////////////////////////////
// Purpose:   Functions for generating embedded images
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-30-2026]

#include <wx/artprov.h>
#include <wx/file.h>
#include <wx/mstream.h>
#include <wx/zstream.h>

#include <array>
#include <format>
#include <mutex>
#include <span>
#include <tuple>
#include <vector>

#include <frozen/map.h>

#include "image_gen.h"

#include "code.h"             // Code -- Helper class for generating code
#include "gen_base.h"         // BaseCodeGenerator -- Generate Src and Hdr files for Base Class
#include "gen_common.h"       // Common component functions
#include "gen_enums.h"        // Enumerations for generators
#include "image_handler.h"    // ImageHandler class
#include "mainapp.h"          // Main application class
#include "project_handler.h"  // ProjectHandler class
#include "utils.h"            // Utility functions that work with properties
#include "write_code.h"       // Write code to Scintilla or file
#include "wxue_namespace/wxue_string.h"         // wxue::string
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector

// Mask to extract the actual array size from the low 32 bits (high 32 bits store SVG dimensions)
constexpr size_t ARRAY_SIZE_MASK = 0xFFFFFFFF;
constexpr int SVG_SIZE_SHIFT = 32;

// Total overhead for base64-encoded lines: the line prefix (indent + opening quote) plus
// the line suffix (closing quote + continuation operator). Subtracting this from the
// language's *_line_length property keeps every emitted line within the property.
constexpr size_t PYTHON_PREFIX_SIZE = 7;      // 4 for tab, 2 for quotes, 1 for 'b' prefix
constexpr size_t RUBY_PREFIX_SIZE = 6;        // 2 for spaces, 2 for quotes, 2 for " \" suffix
constexpr size_t FORTRAN_PREFIX_SIZE = 9;     // 2 for spaces, 1 for quote, 6 for " // & suffix
constexpr size_t GO_PREFIX_SIZE = 5;          // 1 for tab, 1 for quote, 3 for " + suffix
constexpr size_t JULIA_PREFIX_SIZE = 8;       // 4 for spaces, 1 for quote, 3 for " * suffix
constexpr size_t LUAJIT_PREFIX_SIZE = 7;      // 2 for spaces, 1 for quote, 4 for " .. suffix
constexpr size_t TYPESCRIPT_PREFIX_SIZE = 5;  // 1 for tab, 1 for quote, 3 for " + suffix
constexpr size_t RUST_PREFIX_SIZE = 5;        // 1 for tab, 1 for quote, 2 for "," suffix, 1 spare
constexpr size_t RESERVE_PADDING = 4;

// Base64 encoding: 3 input bytes produce 4 output characters
constexpr size_t BASE64_INPUT_GROUP = 3;
constexpr size_t BASE64_OUTPUT_GROUP = 4;

// Default SVG fallback size when the SVG has no intrinsic dimensions recorded
constexpr int FFI_DEFAULT_IMG_SIZE = 32;

// Name of the base64 data constant for an embedded image. TypeScript prefixes the name so the
// generated local is never mistaken for a kwx import by CollectImportNames() (the array name
// derives from the filename and commonly starts with "wx").
static wxue::string FfiBase64ConstantName(const EmbeddedImage* embed, GenLang language)
{
    wxue::string name;
    if (language == GenLang::typescript)
    {
        name << "img_";
    }
    name << embed->base_image().array_name << "_b64";
    return name;
}

// Name of the uncompressed SVG text constant for a TypeScript embedded SVG. The TypeScript path
// passes raw SVG text to wxBitmapBundle_FromSVG() because kwxFFI's base64 SVG helper only
// gunzips while wxUiEditor stores the SVG data zlib-compressed.
static wxue::string FfiSvgConstantName(const EmbeddedImage* embed, GenLang language)
{
    wxue::string name;
    if (language == GenLang::typescript)
    {
        name << "img_";
    }
    name << embed->base_image().array_name << "_svg";
    return name;
}

// Decompresses the zlib-compressed SVG text stored in an embedded SVG image. Returns an empty
// string when the embedded array does not contain valid compressed SVG text.
static wxue::string DecompressEmbeddedSvg(const ImageInfo& image)
{
    const size_t compressed_size = static_cast<size_t>(image.array_size & ARRAY_SIZE_MASK);
    const size_t original_size = static_cast<size_t>(image.array_size >> SVG_SIZE_SHIFT);
    if (compressed_size == 0 || original_size == 0 || image.array_data.empty())
    {
        return {};
    }

    std::vector<char> buffer(original_size);
    wxMemoryInputStream stream_in(image.array_data.data(), compressed_size);
    wxZlibInputStream zlib_strm(stream_in);
    const size_t bytes_read = zlib_strm.Read(buffer.data(), original_size).LastRead();
    if (bytes_read == 0)
    {
        return {};
    }

    wxue::string svg_text(buffer.data(), bytes_read);
    while (!svg_text.empty() && svg_text.back() == '\0')
    {
        svg_text.pop_back();
    }
    return svg_text;
}

// Converts the kwxFFI constant function name ffi_bitmap_type_name() returns
// ("expwxBITMAP_TYPE_PNG()") into the bare constant name the TypeScript bindings export
// ("BITMAP_TYPE_PNG").
static wxue::string ffi_bitmap_type_ts(const wxue::string& bitmap_type)
{
    if (bitmap_type.starts_with("expwx") && bitmap_type.ends_with("()"))
    {
        return bitmap_type.substr(5, bitmap_type.size() - 7);
    }
    return bitmap_type;
}

// Caches the contents of the project's common_art_header file. Only read when the
// property value changes, so repeated checks during code generation don't re-read the
// file. Guarded by a mutex because CollectImageHeaders()/ParseImageProperties() run on
// worker threads while the main thread is generating a form.
static wxue::string& common_art_header_cache()
{
    static wxue::string cached_contents;
    return cached_contents;
}

static wxue::string& common_art_header_cache_path()
{
    static wxue::string cached_path;
    return cached_path;
}

static std::mutex& common_art_header_mutex()
{
    static std::mutex cache_mutex;
    return cache_mutex;
}

// Resolves the project's common_art_header property to an absolute, forward-slash path.
// Returns an empty string if the property isn't set. Never changes the current working
// directory, so it is safe to call from worker threads.
//
// The header is usually generated by an Images form into the project's C++ base directory
// (e.g. base_directory="cpp" produces cpp/quick_images.h). A relative path is therefore
// first resolved against the base directory so a bare filename like "quick_images.h" is
// found correctly. If that file doesn't exist, the project directory is tried, which
// matches the project-level file picker convention used by other file properties.
static wxue::string CommonArtHeaderAbsolutePath()
{
    wxue::string path = Project.as_string(prop_common_art_header);
    if (path.empty())
    {
        return path;
    }

    wxFileName header_path(path.wx());
    if (header_path.IsRelative())
    {
        // The header is usually generated by an Images form into the project's C++ base
        // directory (e.g. base_directory="cpp" produces cpp/quick_images.h), so try that
        // location first.
        const wxue::string base_dir = Project.as_string(prop_base_directory);
        if (!base_dir.empty())
        {
            wxFileName base_path(base_dir);
            if (base_path.IsRelative())
            {
                base_path.MakeAbsolute(Project.get_ProjectPath().wx());
            }
            wxFileName test_path(path.wx());
            test_path.MakeAbsolute(base_path.GetFullPath());
            if (test_path.FileExists())
            {
                return wxue::string(test_path.GetFullPath().utf8_string()).backslashestoforward();
            }
        }

        // Fall back to resolving relative to the project directory, which is the
        // convention used by the property grid file picker.
        header_path.MakeAbsolute(Project.get_ProjectPath().wx());
    }
    return wxue::string(header_path.GetFullPath().utf8_string()).backslashestoforward();
}

// Returns the contents of the project's common_art_header file, or an empty string if
// the property isn't set or the file doesn't exist.
//
// The caller must already hold common_art_header_mutex().
static const wxue::string& LoadCommonArtHeader()
{
    const wxue::string path = CommonArtHeaderAbsolutePath();
    if (path.empty())
    {
        common_art_header_cache().clear();
        common_art_header_cache_path().clear();
        return common_art_header_cache();
    }

    if (path == common_art_header_cache_path())
    {
        return common_art_header_cache();
    }

    common_art_header_cache().clear();
    common_art_header_cache_path() = path;

    if (path.file_exists())
    {
        wxFile file;
        if (file.Open(path.wx()))
        {
            const wxFileOffset file_size = file.Length();
            if (file_size > 0)
            {
                wxue::string contents;
                contents.resize(to_size_t(file_size));
                if (file.Read(contents.data(), to_size_t(file_size)) == file_size)
                {
                    common_art_header_cache() = std::move(contents);
                }
            }
        }
    }

    return common_art_header_cache();
}

// Returns true if the project's common_art_header file contains either an extern
// declaration or a bundle function for the given embedded image.
bool CommonArtHeaderProvidesImage(const EmbeddedImage* embed)
{
    if (!embed || embed->base_image().array_name.empty())
    {
        return false;
    }

    const std::lock_guard<std::mutex> lock(common_art_header_mutex());
    if (LoadCommonArtHeader().empty())
    {
        return false;
    }

    // Look for either an extern const array declaration (`extern const unsigned char
    // wxMenuBar_svg[...`) or a bundle function (`wxBitmapBundle bundle_wxMenuBar_svg(`)
    // matching the image's array name.
    const wxue::string array_declaration =
        "extern const unsigned char " + embed->base_image().array_name + "[";
    const wxue::string bundle_function = "bundle_" + embed->base_image().array_name + "(";

    const wxue::string& contents = common_art_header_cache();
    return contents.contains(array_declaration) || contents.contains(bundle_function);
}

// Returns the #include statement for the project's common_art_header file, relative to the
// form's output directory.
wxue::string GetCommonArtHeaderInclude(Node* form_node)
{
    wxue::string path;
    {
        const std::lock_guard<std::mutex> lock(common_art_header_mutex());
        if (LoadCommonArtHeader().empty())
        {
            return wxue::string();
        }
        path = CommonArtHeaderAbsolutePath();
    }

    if (path.empty())
    {
        return wxue::string();
    }

    const wxue::string base_dir = Project.get_BaseDirectory(form_node).make_absolute();
    const wxue::string absolute_path = CommonArtHeaderAbsolutePath();
    const wxue::string relative_path =
        wxue::string(absolute_path).make_relative(base_dir).backslashestoforward();

    return wxue::string("#include \"") + relative_path + "\"";
}

// Returns the bundle function call for the image described by parts if the project's
// common_art_header declares it, otherwise an empty string.
wxue::string CommonArtHeaderBundleName(const wxue::StringVector* parts)
{
    wxue::string name;
    if (parts->size() <= IndexImage || (*parts)[IndexImage].empty())
    {
        return name;
    }

    if (auto* embed = ProjectImages.GetEmbeddedImage((*parts)[IndexImage]); embed)
    {
        if (CommonArtHeaderProvidesImage(embed))
        {
            wxSize svg_size { -1, -1 };
            if (parts->size() > IndexSize && !(*parts)[IndexSize].empty())
            {
                svg_size = GetSizeInfo((*parts)[IndexSize]);
            }

            if (embed->base_image().type == wxBITMAP_TYPE_SVG)
            {
                name << "wxue_img::bundle_" << embed->base_image().array_name << "(";
                name << svg_size.x << ", " << svg_size.y << ")";
            }
            else
            {
                name << "wxue_img::bundle_" << embed->base_image().array_name << "()";
            }
        }
    }

    return name;
}

// Returns the kwxFFI `expwxBITMAP_TYPE_*()` function name for the given bitmap type.
// These are runtime constants exposed by the kwxFFI C API (see src/kwx_defs.cpp).
static wxue::string ffi_bitmap_type_name(wxBitmapType type)
{
    switch (type)
    {
        case wxBITMAP_TYPE_BMP:
            return "expwxBITMAP_TYPE_BMP()";

        case wxBITMAP_TYPE_ICO:
            return "expwxBITMAP_TYPE_ICO()";

        case wxBITMAP_TYPE_CUR:
            return "expwxBITMAP_TYPE_CUR()";

        case wxBITMAP_TYPE_XPM:
            return "expwxBITMAP_TYPE_XPM()";

        case wxBITMAP_TYPE_GIF:
            return "expwxBITMAP_TYPE_GIF()";

        case wxBITMAP_TYPE_JPEG:
            return "expwxBITMAP_TYPE_JPEG()";

        case wxBITMAP_TYPE_PNM:
            return "expwxBITMAP_TYPE_PNM()";

        case wxBITMAP_TYPE_ANI:
            return "expwxBITMAP_TYPE_ANI()";

        case wxBITMAP_TYPE_WEBP:
            return "expwxBITMAP_TYPE_WEBP()";

        case wxBITMAP_TYPE_TIFF:
            return "expwxBITMAP_TYPE_TIFF()";

        default:
            return "expwxBITMAP_TYPE_PNG()";
    }
}

// Generate code after the constructor for embedded images not defined in the gen_Images node.
void BaseCodeGenerator::WriteImageConstruction(Code& code)
{
    code.clear();

    bool is_namespace_written = false;
    bool image_handlers_emitted = false;
    // -12 to account for 8 indent + max 3 chars for number + comma
    const size_t cpp_line_length = (Project.as_size_t(prop_cpp_line_length) > 12) ?
                                       Project.as_size_t(prop_cpp_line_length) - 12 :
                                       80;

    for (const auto* iter_array: m_embedded_images)
    {
        // The images form contains global images, so no need to generate code for them here.
        // TypeScript has no generated images module, so an image declared in the Images form is
        // emitted into each form that references it.
        const bool is_images_form = iter_array->get_Form()->is_Gen(gen_Images);
        if (iter_array->get_Form() != m_form_node && !(code.is_typescript() && is_images_form))
        {
            continue;
        }

        // If the common_art_header declares this image, then the header file provides the
        // array and any bundle functions. Skip embedding it here -- the caller adds the
        // header to the include set instead. This only applies to C++, since the property
        // is C++ only.
        if (code.is_cpp() && CommonArtHeaderProvidesImage(iter_array))
        {
            continue;
        }

        if (code.is_cpp())
        {
            if (!is_namespace_written)
            {
                is_namespace_written = true;
                code.Eol().Str("namespace wxue_img").OpenBrace();
            }

            // SVG images store the original size in the high 32 bits
            const size_t max_pos = (iter_array->base_image().array_size & ARRAY_SIZE_MASK);

            if (!iter_array->base_image().filename.empty())
            {
                code.Eol(eol_if_needed).Str("// ").Str(iter_array->base_image().filename);
            }
            code.Eol();
            code.Str("const unsigned char ").Str(iter_array->base_image().array_name);
            code.Str("[").itoa(max_pos).Str("] {");
            m_source->writeLine(code);
            code.clear();
            // Since we don't call Eol() in the following loop, the indentation is not processed.
            code.Tab(2);

            size_t pos = 0;
            while (pos < max_pos)
            {
                for (; pos < max_pos && code.size() < cpp_line_length; ++pos)
                {
                    code.itoa(iter_array->base_image().array_data[pos]) += ",";
                }
                if (pos >= max_pos && code.GetCode().back() == ',')
                {
                    code.GetCode().pop_back();
                }
                m_source->writeLine(code);
                code.clear();
                // Since we don't call Eol() in this loop, the indentation is not processed.
                code.Tab(2);
            }
            if (code.GetCode().back() == '\t')
            {
                code.pop_back();
            }
            code += "};\n";
        }
        else if (code.is_python())
        {
            if (iter_array->get_Form()->is_Gen(gen_Images))
            {
                continue;
            }
            if (!iter_array->base_image().filename.empty())
            {
                code.Eol().Str("# ").Str(iter_array->base_image().filename);
            }
            code.Eol().Str(iter_array->base_image().array_name);
            if (iter_array->base_image().type == wxBITMAP_TYPE_SVG)
            {
                code.Str(" = (");
            }
            else
            {
                code.Str(" = PyEmbeddedImage(");
            }
            m_source->writeLine(code);
            code.clear();
            std::vector<std::string> encoded = base64_encode(
                iter_array->base_image().array_data.data(),
                iter_array->base_image().array_size & ARRAY_SIZE_MASK, GenLang::python);
            if (!encoded.empty())
            {
                encoded.back() += ")";
                m_source->writeLine(encoded);
            }
        }
        else if (code.is_ruby())
        {
            if (iter_array->get_Form()->is_Gen(gen_Images))
            {
                continue;
            }
            if (!iter_array->base_image().filename.empty())
            {
                code.Eol().Str("# ").Str(iter_array->base_image().filename);
            }
            code.Eol().Str("$").Str(iter_array->base_image().array_name);
            if (iter_array->base_image().type == wxBITMAP_TYPE_SVG)
            {
                code.Str(" = (");
            }
            else
            {
                code.Str(" = Base64.decode64(");
            }
            m_source->writeLine(code);
            code.clear();
            std::vector<std::string> encoded =
                base64_encode(iter_array->base_image().array_data.data(),
                              iter_array->base_image().array_size & ARRAY_SIZE_MASK, GenLang::ruby);
            if (!encoded.empty())
            {
                // Remove the trailing " \" suffix
                if (encoded.back().size() >= 2)
                {
                    encoded.back().pop_back();
                    encoded.back().pop_back();
                }
                encoded.back() += ")";
                m_source->writeLine(encoded);
            }
        }
        else if (code.is_ffi())
        {
            if (iter_array->get_Form()->is_Gen(gen_Images) && !code.is_typescript())
            {
                continue;
            }

            if (code.is_typescript() && iter_array->base_image().type == wxBITMAP_TYPE_SVG)
            {
                // kwxFFI's wxBitmapBundle_CreateFromSVGBase64() only gunzips, while wxUiEditor
                // stores SVG data zlib-compressed. Emit the decompressed SVG text and call
                // wxBitmapBundle_FromSVG(), which accepts NUL-terminated text.
                if (!iter_array->base_image().filename.empty())
                {
                    code.Eol()
                        .Str(GetLanguageTraits(m_language)->line_comment)
                        .Str(iter_array->base_image().filename);
                    m_source->writeLine(code);
                    code.clear();
                }
                const wxue::string svg_name = FfiSvgConstantName(iter_array, m_language);
                const wxue::string svg_text = DecompressEmbeddedSvg(iter_array->base_image());
                code.Str("const ").Str(svg_name).Str(" = new TextEncoder().encode(");
                code.QuotedString(svg_text);
                // Turn the closing quote into a NUL escape so the native FromSVG(const char*)
                // sees a terminated string.
                if (!code.empty() && code.back() == '"')
                {
                    code.pop_back();
                    code.Str("\\0\"");
                }
                code.Str(");");
                m_source->writeLine(code);
                code.clear();
                m_source->writeLine();
                continue;
            }

            if (code.is_typescript() && !image_handlers_emitted)
            {
                // Decoding embedded raster images needs the standard image handlers installed.
                m_source->writeLine(wxue::string_view("wxInitAllImageHandlers();"));
                m_source->writeLine();
                image_handlers_emitted = true;
            }

            // Base64 constant for FFI languages. The decode + apply happens later in
            // GenerateSVGBundle / GenerateEmbedBundle / GenerateXpmBitmap, which reference
            // this constant by name (`<array_name>_b64`).
            const wxue::string b64_name = FfiBase64ConstantName(iter_array, m_language);

            if (!iter_array->base_image().filename.empty())
            {
                code.Eol()
                    .Str(GetLanguageTraits(m_language)->line_comment)
                    .Str(iter_array->base_image().filename);
            }

            std::vector<std::string> encoded =
                base64_encode(iter_array->base_image().array_data.data(),
                              iter_array->base_image().array_size & ARRAY_SIZE_MASK, m_language);

            std::string_view suffix_to_strip;
            // Go's assignment line carries the first literal so gofmt keeps it as one line.
            std::string deferred_header;
            if (code.is_fortran())
            {
                code.Eol()
                    .Str("character(kind=c_char, len=:), allocatable, target :: ")
                    .Str(b64_name);
                m_source->writeLine(code);
                code.clear();
                // Assignment with Fortran `&` continuation: the base64_encode data lines
                // use a trailing " // &" continuation, stripped from the final line.
                code.Eol().Str(b64_name).Str(" = &");
                suffix_to_strip = " // &";
            }
            else if (code.is_go())
            {
                deferred_header = "const " + std::string(b64_name) + " = ";
                suffix_to_strip = " +";
            }
            else if (code.is_typescript())
            {
                // The generated form passes the data as a byte array so pointerOf() can hand the
                // native call a Pointer (kwx/platform). TextEncoder encodes the base64 ASCII.
                deferred_header = "const " + std::string(b64_name) + " = new TextEncoder().encode(";
                suffix_to_strip = " +";
            }
            else if (code.is_rust())
            {
                // Rust: adjacent literals do not concatenate; concat!() is required.
                code.Eol().Str("const ").Str(b64_name).Str(": &str = concat!(");
                suffix_to_strip = ",";
            }
            else if (code.is_julia())
            {
                // Julia's generated form emits the constant inside the entry function, and Julia
                // rejects a `const` declaration on a local variable.
                code.Eol().Str(b64_name).Str(" = ");
                suffix_to_strip = " *";
            }
            else if (code.is_luajit())
            {
                code.Eol().Str("local ").Str(b64_name).Str(" = ");
                suffix_to_strip = " ..";
            }

            if (!encoded.empty())
            {
                // Join the final continuation onto the header/assignment so the constant is a
                // single logical statement.
                if (!suffix_to_strip.empty() && encoded.back().ends_with(suffix_to_strip))
                {
                    encoded.back().erase(encoded.back().size() - suffix_to_strip.size());
                    if (code.is_typescript())
                    {
                        encoded.back() += ");";
                    }
                }

                // Rust: close the concat!(...) invocation on the final literal line. The
                // trailing comma was stripped above, so this yields `"...");`.
                if (code.is_rust())
                {
                    encoded.back() += ");";
                }
            }
            else if (code.is_rust())
            {
                // No base64 data was produced -- still close the concat!() invocation so the
                // emitted constant remains valid Rust.
                code.Str("\"\")");
            }
            if (!deferred_header.empty())
            {
                // Write the comment line by itself, then the assignment with the first literal
                // appended, so the statement keeps gofmt's single-line shape.
                if (!code.empty())
                {
                    m_source->writeLine(code);
                    code.clear();
                }
                if (encoded.empty())
                {
                    m_source->writeLine(deferred_header +
                                        (code.is_typescript() ? "\"\");" : "\"\""));
                }
                else
                {
                    std::string first_fragment = std::move(encoded.front());
                    encoded.erase(encoded.begin());
                    if (!first_fragment.empty() && first_fragment.front() == '\t')
                    {
                        first_fragment.erase(0, 1);
                    }
                    std::vector<std::string> lines;
                    lines.push_back(deferred_header + first_fragment);
                    lines.insert(lines.end(), encoded.begin(), encoded.end());
                    m_source->writeLine(lines);
                }
            }
            else
            {
                m_source->writeLine(code);
                code.clear();
                m_source->writeLine(encoded);
            }
            m_source->writeLine();
        }
    }

    if (code.is_cpp() && is_namespace_written)
    {
        code.ResetBraces();
        code.Eol() += "}";
    }

    if (!code.empty())
    {
        m_source->writeLine(code);
    }
}

// clang-format off

constexpr frozen::map<GenLang, GenEnum::PropName, 9> map_lang_to_prop = frozen::make_map<GenLang, GenEnum::PropName>({
    { GenLang::cplusplus,  prop_cpp_line_length        },
    { GenLang::python,     prop_python_line_length     },
    { GenLang::ruby,       prop_ruby_line_length       },
    { GenLang::fortran,    prop_fortran_line_length    },
    { GenLang::go,         prop_go_line_length         },
    { GenLang::julia,      prop_julia_line_length      },
    { GenLang::luajit,     prop_lua_line_length        },
    { GenLang::rust,       prop_rust_line_length       },
    { GenLang::typescript, prop_typescript_line_length },
});

// clang-format on

std::vector<std::string> base64_encode(unsigned char const* data, size_t data_size,
                                       GenLang language)
{
    size_t tab_quote_prefix = PYTHON_PREFIX_SIZE;
    switch (language)
    {
        case GenLang::ruby:
            tab_quote_prefix = RUBY_PREFIX_SIZE;
            break;

        case GenLang::fortran:
            tab_quote_prefix = FORTRAN_PREFIX_SIZE;
            break;

        case GenLang::go:
            tab_quote_prefix = GO_PREFIX_SIZE;
            break;

        case GenLang::julia:
            tab_quote_prefix = JULIA_PREFIX_SIZE;
            break;

        case GenLang::luajit:
            tab_quote_prefix = LUAJIT_PREFIX_SIZE;
            break;

        case GenLang::typescript:
            tab_quote_prefix = TYPESCRIPT_PREFIX_SIZE;
            break;

        case GenLang::rust:
            tab_quote_prefix = RUST_PREFIX_SIZE;
            break;

        default:
            break;
    }
    GenEnum::PropName prop = prop_python_line_length;
    if (const auto result = map_lang_to_prop.find(language); result != map_lang_to_prop.end())
    {
        prop = result->second;
    }

    const size_t line_length = (Project.as_size_t(prop) > tab_quote_prefix + BASE64_OUTPUT_GROUP) ?
                                   Project.as_size_t(prop) - tab_quote_prefix :
                                   76;

    constexpr auto base64_chars = std::to_array(
        { 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
          'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', 'a', 'b', 'c', 'd', 'e', 'f',
          'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v',
          'w', 'x', 'y', 'z', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '/' });

    std::vector<std::string> result;

    std::string line;
    line.reserve(line_length + RESERVE_PADDING);
    std::array<unsigned char, 3> char_array_3 {};
    std::array<unsigned char, 4> char_array_4 {};

    constexpr unsigned char MASK_FC = 0xfc;
    constexpr unsigned char MASK_03 = 0x03;
    constexpr unsigned char MASK_F0 = 0xf0;
    constexpr unsigned char MASK_0F = 0x0f;
    constexpr unsigned char MASK_C0 = 0xc0;
    constexpr unsigned char MASK_3F = 0x3f;
    constexpr int SHIFT_2 = 2;
    constexpr int SHIFT_4 = 4;
    constexpr int SHIFT_6 = 6;

    auto a3_to_a4 = [&]()
    {
        char_array_4[0] = (char_array_3[0] & MASK_FC) >> SHIFT_2;
        char_array_4[1] =
            ((char_array_3[0] & MASK_03) << SHIFT_4) + ((char_array_3[1] & MASK_F0) >> SHIFT_4);
        char_array_4[2] =
            ((char_array_3[1] & MASK_0F) << SHIFT_2) + ((char_array_3[2] & MASK_C0) >> SHIFT_6);
        char_array_4[3] = char_array_3[2] & MASK_3F;
    };

    std::string_view line_begin;
    std::string_view line_end;
    switch (language)
    {
        case GenLang::python:
            line_begin = "\tb\"";
            line_end = "\"";
            break;

        case GenLang::ruby:
            line_begin = "  '";
            line_end = "' \\";
            break;

        case GenLang::fortran:
            line_begin = "  \"";
            line_end = "\" // &";
            break;

        case GenLang::go:
        case GenLang::typescript:
            line_begin = "\t\"";
            line_end = "\" +";
            break;

        case GenLang::julia:
            line_begin = "    \"";
            line_end = "\" *";
            break;

        case GenLang::luajit:
            line_begin = "  \"";
            line_end = "\" ..";
            break;

        case GenLang::rust:
            // Rust: adjacent literals do not concatenate; concat!() is required.
            line_begin = "\t\"";
            line_end = "\",";
            break;

        default:
            break;
    }

    line = line_begin;
    size_t line_pos = line_begin.size();
    size_t a3_pos = 0;
    for (const unsigned char byte: std::span<const unsigned char>(data, data_size))
    {
        char_array_3.at(a3_pos) = byte;
        ++a3_pos;
        if (a3_pos == BASE64_INPUT_GROUP)
        {
            a3_to_a4();

            line += base64_chars.at(char_array_4.at(0));
            line += base64_chars.at(char_array_4.at(1));
            line += base64_chars.at(char_array_4.at(2));
            line += base64_chars.at(char_array_4.at(3));

            a3_pos = 0;
            line_pos += BASE64_OUTPUT_GROUP;
            if (line_pos + BASE64_OUTPUT_GROUP > line_length)
            {
                line += line_end;
                result.emplace_back(line);
                line_pos = line_begin.size();
                line.resize(line_pos);
            }
        }
    }

    if (a3_pos)
    {
        for (size_t index = a3_pos; index < BASE64_INPUT_GROUP; ++index)
        {
            char_array_3.at(index) = '\0';
        }

        a3_to_a4();

        for (size_t a4_pos = 0; a4_pos < a3_pos + 1; ++a4_pos)
        {
            line += base64_chars.at(char_array_4.at(a4_pos));
        }
        while (a3_pos++ < BASE64_INPUT_GROUP)
        {
            line += '=';
        }
    }
    if (line.size() > line_begin.size())
    {
        line += line_end;
        result.emplace_back(line);
    }

    return result;
}

// ******************************* Bundle Code Generation *******************************
//
// Call GenerateBundleParameter() to generate the code to create a wxBitmapBundle, or
// optionally a wxBitmap.
//
// **************************************************************************************

void Code::GenerateSVGBundle(const wxue::StringVector& parts, bool get_bitmap,
                             const wxSize& svg_size_def)
{
    wxSize svg_size { -1, -1 };
    if (!parts[IndexSize].empty())
    {
        svg_size = GetSizeInfo(parts[IndexSize]);
    }
    // wxBitmapBundle rasterizes an SVG at the bundle's default size, so a control that
    // stretches the image (Scale_Fill) needs the control's size here to stay sharp.
    if (svg_size_def.x > 0 && svg_size_def.y > 0)
    {
        svg_size = svg_size_def;
    }

    if (is_cpp())
    {
        wxue::string function_name;
        if (wxue::string images_name = ProjectImages.GetBundleFuncName(&parts);
            !images_name.empty())
        {
            function_name = std::move(images_name);
        }
        else
        {
            // If the project's common_art_header declares this image, then its bundle
            // function is in that header, so use that instead of generating code that
            // references a local array.
            function_name = CommonArtHeaderBundleName(&parts);
        }
        if (!function_name.empty())
        {
            // The function name includes the size, but we need to replace the size with a DIP
            // version.
            function_name.erase_from("(");
            Eol().Tab().Str(function_name);
            if (get_bitmap)
            {
                Str("(FromDIP(").itoa(svg_size.x).Str("), FromDIP(").itoa(svg_size.y) += "))";
                Str(".").Add("GetBitmap(").Add("wxDefaultSize)");
                return;
            }
            // For SVG files, just provide the default size, and wxWidgets will scale it
            // before converting it to a bitmap for rendering.
            Str("(").itoa(svg_size.x).Str(", ").itoa(svg_size.y) += ")";
            return;
        }
    }

    EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]);
    if (!embed)
    {
        MSG_WARNING(wxue::string() << parts[IndexImage] << " not embedded!");
        Add("wxNullBitmap");
        return;
    }

    if (is_cpp())
    {
        const wxue::string name = "wxue_img::" + embed->base_image().array_name;
        Eol() << "\twxueBundleSVG(" << name << ", "
              << (to_size_t) (embed->base_image().array_size & ARRAY_SIZE_MASK) << ", ";
        itoa((to_size_t) (embed->base_image().array_size >> SVG_SIZE_SHIFT)).Comma();
        if (get_bitmap)
        {
            FormFunction("FromDIP(").Add("wxSize(").itoa(svg_size.x).Comma().itoa(svg_size.y) +=
                ")))";
            Str(".").Add("GetBitmap(").Add("wxDefaultSize)");
        }
        else
        {
            Add("wxSize(").itoa(svg_size.x).Comma().itoa(svg_size.y) += "))";
        }
        return;
    }
    if (is_python())
    {
        wxue::string svg_name;

        if (embed->get_Form() != node()->get_Form())
        {
            svg_name = embed->get_Form()->as_string(prop_python_file).filename();
            svg_name.remove_extension();
            svg_name << '.' << embed->base_image().array_name;
        }
        else
        {
            svg_name = embed->base_image().array_name;
        }
        insert(0, wxue::string("_svg_string_ = zlib.decompress(base64.b64decode(")
                      << svg_name << "))\n");
        Eol() += "\twx.BitmapBundle.FromSVG(_svg_string_";
    }
    else if (is_ruby())
    {
        wxue::string svg_name;
        svg_name = "$" + embed->base_image().array_name;
        insert(0, wxue::string("_svg_string_ = Zlib::Inflate.inflate(Base64.decode64(")
                      << svg_name << "))\n");
        *this += "Wx::BitmapBundle.from_svg(_svg_string_";
        Comma().Str("Wx::Size.new(").itoa(svg_size.x).Comma().itoa(svg_size.y) += "))";
    }
    else if (is_ffi())
    {
        // The embedded SVG is stored as gzip-compressed array_data, base64-encoded to
        // <array_name>_b64. kwxFFI's wxBitmapBundle_CreateFromSVGBase64() base64-decodes,
        // gzip-decompresses, and builds the vector bundle.
        const wxue::string b64_name = FfiBase64ConstantName(embed, m_language);
        const int default_w = (svg_size.x > 0) ? svg_size.x : FFI_DEFAULT_IMG_SIZE;
        const int default_h = (svg_size.y > 0) ? svg_size.y : FFI_DEFAULT_IMG_SIZE;

        if (is_fortran())
        {
            Str("wxBitmapBundle_CreateFromSVGBase64(c_loc(")
                .Str(b64_name)
                .Str("), int(len(")
                .Str(b64_name)
                .Str(", kind=c_size_t), kind=c_size_t), ")
                .itoa(default_w)
                .Comma()
                .itoa(default_h) += ")";
        }
        else if (is_go())
        {
            Str("wx.NewBitmapBundleFromSVGBase64(unsafe.Pointer(unsafe.StringData(")
                .Str(b64_name)
                .Str(")), len(")
                .Str(b64_name)
                .Str("), ")
                .itoa(default_w)
                .Str(", ")
                .itoa(default_h) += ")";
        }
        else if (is_julia())
        {
            Str("BitmapBundle(; base64=")
                .Str(b64_name)
                .Str(", width=")
                .itoa(default_w)
                .Str(", height=")
                .itoa(default_h) += ")";
        }
        else if (is_luajit())
        {
            Str("ffi.C.wxBitmapBundle_CreateFromSVGBase64(")
                .Str(b64_name)
                .Str(", #")
                .Str(b64_name)
                .Str(", ")
                .itoa(default_w)
                .Str(", ")
                .itoa(default_h) += ")";
        }
        else if (is_typescript())
        {
            const wxue::string svg_name = FfiSvgConstantName(embed, m_language);
            Str("wxBitmapBundle_FromSVG(pointerOf(")
                .Str(svg_name)
                .Str("), ")
                .itoa(default_w)
                .Str(", ")
                .itoa(default_h)
                .Str(")!");
            if (get_bitmap)
            {
                Str(".GetBitmap(").itoa(default_w).Str(", ").itoa(default_h).Str(")!.ptr");
            }
            else
            {
                Str(".ptr");
            }
        }
        return;
    }

    if (get_bitmap)
    {
        if (!is_ruby())
        {
            Comma().CheckLineLength(
                sizeof("FromDIP(wx::Size.new(32, 32))).GetBitmap(wxDefaultSize)"));
            FormFunction("FromDIP(").Add("wxSize(");
            itoa(svg_size.x).Comma().itoa(svg_size.y) += ")))";
        }
        VariableMethod("GetBitmap(").AddType("wxDefaultSize").Str(")");
    }
    else
    {
        // wxSize already added above
        if (!is_ruby())
        {
            Comma().Add("wxSize(");
            itoa(svg_size.x).Comma().itoa(svg_size.y) += "))";
        }
    }
}

void Code::GenerateARTBundle(const wxue::StringVector& parts, bool get_bitmap)
{
    if (is_ffi())
    {
        // Every kwxFFI binding exposes the art provider as a free/static function whose size is two
        // plain integers, not a wxSize object. Emitting `wxArtProvider.GetBitmapBundle(a, b,
        // wxSize(w, h))` is what broke Go (`too many arguments in conversion to wx.Size` and
        // `wx.ArtProvider.GetBitmapBundle undefined`) and TypeScript (`typeof wxSize is not
        // callable`). The per-language spellings below are the compiled-call forms:
        //   Go         wx.ArtProvider_GetBitmapBundle(id, client, w, h)
        //   TypeScript wxArtProvider_GetBitmapBundle(id, client, w, h)
        //   Rust       ArtProvider::get_bitmap_bundle(id, client, Size { .. })
        //   Julia      wxArtProvider_GetBitmapBundle(id, client, w, h)
        //   Fortran    wx_art_provider_get_bitmap_bundle(id, client, w, h)
        //   LuaJIT     wx_classes.wxArtProvider.GetBitmapBundle(id, client, w, h)
        // Sources: artprovider_gen.go:43, kwx_free_functions_gen.ts:4806, src/art_provider.rs:75,
        // wxartprovider_gen.jl:24, wx_art_provider.f90:63, wxartprovider_gen.lua:38.
        wxue::string art_id(parts[IndexArtID]);
        wxue::string art_client;
        if (const size_t pos = art_id.find('|'); wxue::is_found(pos))
        {
            art_client = art_id.subview(pos + 1);
            art_id.erase(pos);
        }
        if (art_client.empty())
        {
            // The free-function form declares the client as a required argument, unlike the C++
            // overload; wxART_OTHER is the default client every sample passes.
            art_client = "wxART_OTHER";
        }

        int width = -1;
        int height = -1;
        if (parts.size() > IndexSize && !parts[IndexSize].empty())
        {
            const wxSize size = GetSizeInfo(parts[IndexSize]);
            if (size != wxDefaultSize)
            {
                width = size.x;
                height = size.y;
            }
        }

        auto strip_wx = [](std::string_view name)
        {
            return std::string(name.starts_with("wx") ? name.substr(2) : name);
        };
        const std::string art_constant = FfiConstant(strip_wx(art_id));
        const std::string client_constant = FfiConstant(strip_wx(art_client));

        // The function name differs only in the GetBitmap/GetBitmapBundle pair, and each lane has
        // exactly one spelling for each.
        std::string function;
        switch (m_language)
        {
            case GenLang::go:
                function =
                    get_bitmap ? "wx.ArtProvider_GetBitmap(" : "wx.ArtProvider_GetBitmapBundle(";
                break;
            case GenLang::typescript:
                function =
                    get_bitmap ? "wxArtProvider_GetBitmap(" : "wxArtProvider_GetBitmapBundle(";
                break;
            case GenLang::rust:
                function =
                    get_bitmap ? "ArtProvider::get_bitmap(" : "ArtProvider::get_bitmap_bundle(";
                break;
            case GenLang::julia:
                function =
                    get_bitmap ? "wxArtProvider_GetBitmap(" : "wxArtProvider_GetBitmapBundle(";
                break;
            case GenLang::fortran:
                function = get_bitmap ? "wx_art_provider_get_bitmap(" :
                                        "wx_art_provider_get_bitmap_bundle(";
                break;
            default:  // GenLang::luajit
                function = get_bitmap ? "wx_classes.wxArtProvider.GetBitmap(" :
                                        "wx_classes.wxArtProvider.GetBitmapBundle(";
                break;
        }

        // Rust is the only lane that takes a Size value instead of two integers, and returns an
        // Option the emitter unwraps (the same treatment every other Rust factory result gets).
        if (m_language == GenLang::rust)
        {
            Str(function)
                .Str(art_constant)
                .Comma()
                .Str(client_constant)
                .Str(", wx::support::Size { width: ")
                .itoa(width)
                .Str(", height: ")
                .itoa(height)
                .Str(" }).unwrap()");
            return;
        }

        Str(function)
            .Str(art_constant)
            .Comma()
            .Str(client_constant)
            .Comma()
            .itoa(width)
            .Comma()
            .itoa(height)
            .Str(m_language == GenLang::typescript ? ")!" : ")");
        if (m_language == GenLang::typescript && get_bitmap)
        {
            // The bitmap variant returns wxBitmap | null, so the caller needs the native pointer.
            Str(".ptr");
        }
        return;
    }

    Class("wxArtProvider");
    if (get_bitmap)
    {
        ClassMethod("GetBitmap(");
    }
    else
    {
        ClassMethod("GetBitmapBundle(");
    }

    wxue::string art_id(parts[IndexArtID]);
    wxue::string art_client;
    if (const size_t pos = art_id.find('|'); wxue::is_found(pos))
    {
        art_client = art_id.subview(pos + 1);
        art_id.erase(pos);
    }

    if (is_cpp())
    {
        Str(art_id);
    }
    else
    {
        Add(art_id);
    }

    // Note that current documentation states that the client is required, but the header file
    // says otherwise
    if (!art_client.empty())
    {
        Comma();
        if (is_cpp())
        {
            Str(art_client);
        }
        else
        {
            Add(art_client);
        }
    }
    if (parts.size() > IndexSize)
    {
        Comma();
        CheckLineLength(sizeof("wxSize(999, 999)))"));
        const wxSize size = GetSizeInfo(parts[IndexSize]);
        WxSize(size, code::no_scaling);
    }
    *this << ')';
}

void Code::GenerateEmbedBundle(const wxue::StringVector& parts, bool get_bitmap)
{
    if (is_cpp())
    {
        wxue::string function_name;
        if (wxue::string images_name = ProjectImages.GetBundleFuncName(&parts);
            !images_name.empty())
        {
            function_name = std::move(images_name);
        }
        else
        {
            // If the project's common_art_header declares this image, then its bundle
            // function is in that header, so use that instead of generating code that
            // references a local array.
            function_name = CommonArtHeaderBundleName(&parts);
        }
        if (!function_name.empty())
        {
            Str(function_name);
            if (get_bitmap)
            {
                // BUGBUG: [Randalphwa - 09-19-2023] This is not correct. We need to get the
                // size of the embedded image and use that to get the bitmap including
                // rescaling it if it is a single image.
                Str(".").Add("GetBitmap(").Add("wxDefaultSize)");
            }
            return;
        }
    }

    const ImageBundle* bundle = ProjectImages.GetPropertyImageBundle(&parts);
    if (!bundle || bundle->lst_filenames.empty())
    {
#if defined(_DEBUG)
        const std::string msg =
            std::format("Missing bundle for {} in {}:{} ({})", std::string_view(parts[IndexImage]),
                        m_node->get_Form()->as_view(prop_class_name),
                        m_node->as_view(prop_var_name), GenLangToString(m_language));
        wxGetApp().DebugOutput(msg);
        MSG_WARNING(msg);
#endif  // _DEBUG
        Add("wxNullBitmap");
        return;
    }

    EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[0]);
    if (!embed)
    {
        FAIL_MSG(wxue::string("Missing embed for ") << bundle->lst_filenames[0]);
        Add("wxNullBitmap");
        return;
    }

    if (is_ruby())
    {
        // Ruby has a single function that will create a bundle from 1 to 3 images
        Str("wxue_get_bundle(").Str("$").Str(embed->base_image().array_name);
        if (bundle->lst_filenames.size() > 1)
        {
            if (EmbeddedImage* embed2 = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[1]);
                embed2)
            {
                Comma().Str("$").Str(embed2->base_image().array_name);
            }
            if (bundle->lst_filenames.size() > 2)
            {
                if (EmbeddedImage* embed3 =
                        ProjectImages.GetEmbeddedImage(bundle->lst_filenames[2]);
                    embed3)
                {
                    Comma().Str("$").Str(embed3->base_image().array_name);
                }
            }
        }
        *this += ')';

        if (get_bitmap)
        {
            Str(".get_bitmap(").Eol().Tab(2).Str("Wx::Size.new(");
            *this << ("from_dip(") << embed->get_wxSize().x << "), from_dip("
                  << embed->get_wxSize().y << ")))";
            // TODO: [Randalphwa - 09-19-2023] If it's a single image, then it may need to be
            // rescaled using wxIMAGE_QUALITY_BILINEAR rather than letting the wxBitmapBundle do
            // it. However, the only embedded images we support are bundles, so this probably
            // isn't practical.
        }
        return;
    }

    if (is_ffi())
    {
        // FFI-language bundles are emitted as a single expression. For a multi-resolution
        // bundle, decode the first (base) image through the base64 API; kwxFFI's bundle is
        // a value type that wxWidgets copies into the widget setter. Emitting a full
        // wxBitmapBundleBuilder sequence would require statement-level code, which does not
        // fit the inline expression model used by GenerateBundleParameter.
        const wxue::string b64_name = FfiBase64ConstantName(embed, m_language);
        const wxue::string bitmap_type = ffi_bitmap_type_name(embed->base_image().type);
        if (get_bitmap)
        {
            EmitFfiBitmapFromBase64(b64_name, bitmap_type);
            return;
        }
        EmitFfiBundleFromBase64(b64_name, bitmap_type);
        return;
    }

    wxue::string path;
    if (is_python())
    {
        path = MakePythonPath(node());
    }

    wxue::string name(bundle->lst_filenames[0]);
    name.make_absolute();
    name.make_relative(path);
    name.backslashestoforward();

    if (is_cpp() && get_bitmap)
    {
        // An ICO/CUR file holds multiple icon sizes while a wxImage only loads one of them.
        const bool is_icon_file = (embed->base_image().type == wxBITMAP_TYPE_ICO ||
                                   embed->base_image().type == wxBITMAP_TYPE_CUR);
        if (is_icon_file)
        {
            Eol().Tab() << "wxueIconBundle(";

            name = "wxue_img::" + embed->base_image().array_name;

            *this << name << ", sizeof(" << name << "))";
            *this << ".GetBitmap(wxDefaultSize)";
        }
        else
        {
            Eol().Tab() << "wxueImage(";

            name = "wxue_img::" + embed->base_image().array_name;

            *this << name << ", sizeof(" << name << "))";
            *this << ".Rescale(";
            Eol() << "\tFromDIP(" << embed->get_wxSize().x << "), FromDIP(" << embed->get_wxSize().y
                  << "), wxIMAGE_QUALITY_BILINEAR)";
        }
    }
    else if (bundle->lst_filenames.size() == 1)
    {
        if (is_cpp())
        {
            // An ICO/CUR file holds multiple icon sizes, so build the bundle from a
            // wxIconBundle rather than loading a single image through wxueImage().
            if (embed->base_image().type == wxBITMAP_TYPE_ICO ||
                embed->base_image().type == wxBITMAP_TYPE_CUR)
            {
                Eol().Tab() << "wxueIconBundle(";
            }
            else
            {
                Eol().Tab() << "wxueImage(";
            }

            name = "wxue_img::" + embed->base_image().array_name;

            *this << name << ", sizeof(" << name << "))";
        }
        else if (is_python())
        {
            if (get_bitmap)
            {
                Str("wx.Bitmap(");
            }
            AddPythonImageName(embed);
            *this += get_bitmap ? ".Image" : ".Bitmap";
            if (get_bitmap)
            {
                Str(".Rescale(").Eol().Tab();
                FormFunction("FromDIP(")
                    .itoa(embed->get_wxSize().x)
                    .Str("), ")
                    .FormFunction("FromDIP(");
                itoa(embed->get_wxSize().y) << "), wx.IMAGE_QUALITY_BILINEAR))";
            }
        }
    }
    else if (bundle->lst_filenames.size() == 2)
    {
        Add("wxBitmapBundle").ClassMethod("FromBitmaps(");
        if (is_cpp())
        {
            *this << "wxueImage(";
            name = "wxue_img::" + embed->base_image().array_name;
            *this << name << ", sizeof(" << name << ")), wxueImage(";

            if (EmbeddedImage* embed2 = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[1]);
                embed2)
            {
                name = "wxue_img::" + embed2->base_image().array_name;
                // REVIEW: [Randalphwa - 04-17-2026] Code review flagged this as a suspicious call
                // given that it isn't used in similar code elsewhere. Need to verify that this is
                // the correct thing to do here, and if so, document why.
                name.remove_extension();
                *this << name << ", sizeof(" << name << ")))";
            }
            else
            {
                *this << "wxNullBitmap))";
            }
        }
        else if (is_python())
        {
            CheckLineLength(embed->base_image().array_name.size() + sizeof(".Bitmap)"));
            AddPythonImageName(embed);
            *this += ".Bitmap";
            if (EmbeddedImage* embed2 = ProjectImages.GetEmbeddedImage(bundle->lst_filenames[1]);
                embed2)
            {
                Comma().CheckLineLength(embed2->base_image().array_name.size() +
                                        sizeof(".Bitmap)"));
                AddPythonImageName(embed2);
                *this += ".Bitmap";
            }
            else
            {
                Comma().Str("wx.NullBitmap");
            }
            if (get_bitmap)
            {
                CheckLineLength(sizeof("FromDIP(wx::Size.new(32, 32))).GetBitmap(wxDefaultSize)"));
                Str(").GetBitmap(").Add("wxSize(");
                Eol()
                    .Tab()
                    .FormFunction("FromDIP(")
                    .itoa(embed->get_wxSize().x)
                    .Str("), ")
                    .FormFunction("FromDIP(");
                itoa(embed->get_wxSize().y) << "))";
            }
            *this << ')';
        }
    }
    else
    {
        if (is_cpp())
        {
            Indent();
            Eol().Str("[&]()");
            OpenBrace();
            if (UseStdContainers())
            {
                Add("std::vector<wxBitmap> bitmaps;");
            }
            else
            {
                Add("wxVector<wxBitmap> bitmaps;");
            }

            for (const auto& iter: bundle->lst_filenames)
            {
                wxue::string name_img(iter.filename());
                name_img.remove_extension();
                std::ignore = name_img.Replace(".", "_", true);
                if (parts[IndexType].starts_with("Embed"))
                {
                    EmbeddedImage* embed_img = ProjectImages.GetEmbeddedImage(iter);
                    if (embed_img)
                    {
                        name_img = "wxue_img::" + embed_img->base_image().array_name;
                    }
                }
                Eol().Str("bitmaps.push_back(wxueImage(")
                    << name_img << ", sizeof(" << name_img << ")));";
            }
            Eol();
            Str("return wxBitmapBundle::FromBitmaps(bitmaps);");
            CloseBrace().Str("()").Eol();
        }
        else if (is_python())
        {
            const bool is_xpm = (parts[IndexType].is_sameas("XPM"));

            *this += "wx.BitmapBundle.FromBitmaps([ ";
            bool needs_comma = false;
            for (const auto& iter: bundle->lst_filenames)
            {
                if (needs_comma)
                {
                    UpdateBreakAt();
                    Comma(false).Eol().Tab(3);
                }

                bool is_embed_success = false;
                if (const EmbeddedImage* embed_img = ProjectImages.GetEmbeddedImage(iter);
                    embed_img)
                {
                    AddPythonImageName(embed_img);
                    *this += ".Bitmap";
                    needs_comma = true;
                    is_embed_success = true;
                }

                if (!is_embed_success)
                {
                    name.make_absolute();
                    name.make_relative(path);
                    name.backslashestoforward();

                    Str("wx.Bitmap(").QuotedString(name);
                    if (is_xpm)
                    {
                        Comma().Str("wx.BITMAP_TYPE_XPM");
                    }
                    *this += ")";
                    needs_comma = true;
                }
            }
            *this += " ])";
            if (get_bitmap)
            {
                CheckLineLength(sizeof("FromDIP(wx::Size.new(32, 32))).GetBitmap(wxDefaultSize)"));
                Str(".GetBitmap(").Add("wxSize(");
                FormFunction("FromDIP(")
                    .itoa(embed->get_wxSize().x)
                    .Str("), ")
                    .FormFunction("FromDIP(");
                itoa(embed->get_wxSize().y) << ")))";
            }
        }
    }
}

// Emits a call to wxBitmapBundle_CreateFromBase64 (or the language wrapper) for a single
// embedded image whose base64 constant is `b64_name`.
void Code::EmitFfiBundleFromBase64(const wxue::string& b64_name, const wxue::string& bitmap_type)
{
    if (is_fortran())
    {
        Str("wxBitmapBundle_CreateFromBase64(c_loc(")
            .Str(b64_name)
            .Str("), int(len(")
            .Str(b64_name)
            .Str(", kind=c_size_t), kind=c_size_t), ")
            .Str(bitmap_type) += ")";
    }
    else if (is_go())
    {
        Str("wx.NewBitmapBundleFromBase64(unsafe.Pointer(unsafe.StringData(")
            .Str(b64_name)
            .Str(")), len(")
            .Str(b64_name)
            .Str("), ")
            .Str(bitmap_type) += ")";
    }
    else if (is_julia())
    {
        Str("BitmapBundle(; base64=").Str(b64_name).Str(", bitmap_type=").Str(bitmap_type) += ")";
    }
    else if (is_luajit())
    {
        Str("ffi.C.wxBitmapBundle_CreateFromBase64(")
            .Str(b64_name)
            .Str(", #")
            .Str(b64_name)
            .Str(", ")
            .Str(bitmap_type) += ")";
    }
    else if (is_typescript())
    {
        Str("createWxBitmapBundleFromBase64(pointerOf(")
            .Str(b64_name)
            .Str("), BigInt(")
            .Str(b64_name)
            .Str(".length), ")
            .Str(ffi_bitmap_type_ts(bitmap_type))
            .Str(")!.ptr");
    }
}

void Code::EmitFfiBitmapFromBase64(const wxue::string& b64_name, const wxue::string& bitmap_type)
{
    if (is_fortran())
    {
        Str("wxBitmap_CreateFromBase64(c_loc(")
            .Str(b64_name)
            .Str("), int(len(")
            .Str(b64_name)
            .Str(", kind=c_size_t), kind=c_size_t), ")
            .Str(bitmap_type) += ")";
    }
    else if (is_go())
    {
        Str("wx.NewBitmapFromBase64(unsafe.Pointer(unsafe.StringData(")
            .Str(b64_name)
            .Str(")), len(")
            .Str(b64_name)
            .Str("), ")
            .Str(bitmap_type) += ")";
    }
    else if (is_julia())
    {
        Str("Bitmap(; base64=").Str(b64_name).Str(", bitmap_type=").Str(bitmap_type) += ")";
    }
    else if (is_luajit())
    {
        Str("ffi.C.wxBitmap_CreateFromBase64(")
            .Str(b64_name)
            .Str(", #")
            .Str(b64_name)
            .Str(", ")
            .Str(bitmap_type) += ")";
    }
    else if (is_typescript())
    {
        Str("createWxBitmapFromBase64(pointerOf(")
            .Str(b64_name)
            .Str("), BigInt(")
            .Str(b64_name)
            .Str(".length), ")
            .Str(ffi_bitmap_type_ts(bitmap_type))
            .Str(")!.ptr");
    }
}

void Code::GenerateXpmBitmap(const wxue::StringVector& parts, bool /* get_bitmap */)
{
    // We only marginally support XPM files -- we only allow a single file, and we don't attempt
    // to scale it.

    wxue::string name(parts[IndexImage].filename());
    if (is_cpp())
    {
        Str("wxBitmap(");
        name.remove_extension();
        *this << name << "_xpm)";
    }
    else if (is_python())
    {
        const wxue::string path = MakePythonPath(node());
        name.make_absolute();
        if (!name.file_exists())
        {
            name = Project.ArtDirectory();
            name.append_filename(parts[IndexImage].filename());
        }
        name.make_relative(path);
        name.backslashestoforward();

        Str("wx.Bitmap(");
        CheckLineLength(name.size() + 2);
        QuotedString(name);
        Comma().Str("wx.BITMAP_TYPE_XPM)");
    }
    else if (is_ruby())
    {
        const wxue::string path = MakeRubyPath(node());
        name.make_absolute();
        if (!name.file_exists())
        {
            name = Project.ArtDirectory();
            name.append_filename(parts[IndexImage].filename());
        }
        name.make_relative(path);
        name.backslashestoforward();

        Str("Wx::Bitmap.new(");
        CheckLineLength(name.size() + 2);
        QuotedString(name);
        Comma().Str("Wx::BITMAP_TYPE_XPM)");
    }
    else if (is_ffi())
    {
        // XPM files are stored gzip-compressed in the embedded array. For FFI languages,
        // decode them through wxBitmap_CreateFromBase64. The XPM data is tiny so the
        // base64 constant stays readable.
        if (EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]); embed)
        {
            const wxue::string b64_name = FfiBase64ConstantName(embed, m_language);
            const wxue::string bitmap_type = ffi_bitmap_type_name(embed->base_image().type);
            EmitFfiBitmapFromBase64(b64_name, bitmap_type);
        }
        else
        {
            Add("WX_NULL_BITMAP");
        }
    }
}

void Code::GenerateBundleParameter(const wxue::StringVector& parts, bool get_bitmap,
                                   const wxSize& svg_size_def)
{
    if (parts.size() <= 1 || parts[IndexImage].empty())
    {
        Add("wxNullBitmap");
        return;
    }

    if (parts[IndexType].starts_with("SVG"))
    {
        GenerateSVGBundle(parts, get_bitmap, svg_size_def);
    }
    else if (parts[IndexType].contains("Art"))
    {
        GenerateARTBundle(parts, get_bitmap);
    }
    else if (parts[IndexType].starts_with("Embed"))
    {
        GenerateEmbedBundle(parts, get_bitmap);
    }
    else if (parts[IndexType].starts_with("XPM"))
    {
        GenerateXpmBitmap(parts, get_bitmap);
    }
}
