//! `CMARK_OPT_*` bit values mirrored from
//! `src/helptext/data/cppmark/include/cppmark_html.h:16-30`, so the C ABI does
//! not depend on a C++ header.
//!
//! The numeric values are part of the ABI contract: the C++ bridge passes the
//! same integers the C++ renderer receives.
//!
//! Which flags the Rust renderer honours is documented per constant. The rest
//! are mirrored for completeness and for parity diagnostics in Phase 6; they are
//! accepted rather than rejected, so a caller can switch providers without
//! editing its call site. Flags that cmark-gfm treats as renderer decisions
//! cannot become parse options in `pulldown-cmark`.

/// No options set.
pub const CMARK_OPT_DEFAULT: i32 = 0;

/// Add `data-sourcepos` attributes. Not honoured: `pulldown-cmark` does not
/// track source positions and no caller in this repository sets this flag.
pub const CMARK_OPT_SOURCEPOS: i32 = 1 << 1;

/// Honour soft line breaks as hard breaks. Honoured by mapping every
/// `Event::SoftBreak` to `Event::HardBreak`, which renders as `<br />\n`.
pub const CMARK_OPT_HARDBREAKS: i32 = 1 << 2;

/// Deprecated by cmark; superseded by the inverse of `CMARK_OPT_UNSAFE`. Not
/// honoured, matching cmark's own treatment of the deprecated flag.
pub const CMARK_OPT_SAFE: i32 = 1 << 3;

/// Collapse soft line breaks into a single space. Not honoured: no caller sets
/// it, and `pulldown-cmark`'s renderer has no per-break mode.
pub const CMARK_OPT_NOBREAKS: i32 = 1 << 4;

/// Normalize the document tree before rendering. Not honoured: the renderer
/// emits the parsed tree directly.
pub const CMARK_OPT_NORMALIZE: i32 = 1 << 8;

/// Reject invalid UTF-8 input. Not honoured: invalid input is repaired with
/// `String::from_utf8_lossy`, because the ABI must never panic or fail.
pub const CMARK_OPT_VALIDATE_UTF8: i32 = 1 << 9;

/// Enable smart punctuation (curly quotes, en/em dashes, ellipses). Honoured by
/// enabling `Options::ENABLE_SMART_PUNCTUATION` on the parser.
pub const CMARK_OPT_SMART: i32 = 1 << 10;

/// Render a fenced code block as `<pre lang="info"><code>` instead of
/// `<pre><code class="language-info">`. Honoured by rewriting the renderer's
/// code-block opening tag.
pub const CMARK_OPT_GITHUB_PRE_LANG: i32 = 1 << 11;

/// Accept liberal HTML tag syntax. Not honoured: `pulldown-cmark` fixes its own
/// HTML-tag grammar and exposes no toggle.
pub const CMARK_OPT_LIBERAL_HTML_TAG: i32 = 1 << 12;

/// Enable footnote syntax. Always enabled in this provider (see `lib.rs`), so
/// this flag is accepted but has no additional effect. The vendored cmark-gfm
/// only enables footnotes when this flag is set, which no caller does.
pub const CMARK_OPT_FOOTNOTES: i32 = 1 << 13;

/// Require the double-tilde spelling for strikethrough. Not honoured: the
/// vendored cmark-gfm parses no strikethrough at all, and this provider always
/// enables `Options::ENABLE_STRIKETHROUGH` (which accepts `~x~` as well as
/// `~~x~~`) because the plan requires the extension.
pub const CMARK_OPT_STRIKETHROUGH_DOUBLE_TILDE: i32 = 1 << 14;

/// Emit `style="text-align: ..."` instead of `align="..."` on table cells. This
/// provider always emits the `style` form because `pulldown-cmark` exposes no
/// toggle, so the flag is accepted with the provider's fixed behaviour rather
/// than honoured per call.
pub const CMARK_OPT_TABLE_PREFER_STYLE_ATTRIBUTES: i32 = 1 << 15;

/// Append the remainder of a fenced code block's info string as `data-meta`.
/// Not honoured: no caller sets it and `pulldown-cmark` does not expose the
/// full info string on the code-block tag.
pub const CMARK_OPT_FULL_INFO_STRING: i32 = 1 << 16;

/// Pass raw HTML through to the output. Honoured: when the flag is absent, raw
/// HTML events are converted to body text and therefore escaped.
pub const CMARK_OPT_UNSAFE: i32 = 1 << 17;
