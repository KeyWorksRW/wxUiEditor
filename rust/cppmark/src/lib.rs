//! `cppmark_core` — Rust provider for the markdown-to-HTML renderer that the
//! C++ `cppmark` library exposes through `cppmark_abi.h`.
//!
//! The provider renders UTF-8 Markdown with `pulldown-cmark` and exposes the
//! C ABI declared in `src/helptext/data/cppmark/cppmark_abi.h`:
//! `cmark_abi_markdown_to_html` / `cmark_abi_free`.
//!
//! Rendering decisions that cmark-gfm expresses as renderer options are applied
//! as event rewrites here, because `pulldown-cmark` fixes most HTML formatting
//! choices internally:
//!
//! - `CMARK_OPT_GITHUB_PRE_LANG` replaces `<pre><code class="language-X">` with
//!   `<pre lang="X"><code>`. `pulldown-cmark`'s `Options::ENABLE_GFM` has no
//!   bearing on this: in 0.13 it only enables blockquote alert tags, so
//!   enabling it would add divergence rather than remove it.
//! - `CMARK_OPT_HARDBREAKS` maps every soft break to a hard break.
//! - Without `CMARK_OPT_UNSAFE`, raw HTML events are turned into text events and
//!   therefore escaped. That is a deliberate deviation, not a match: cmark-gfm
//!   emits the comment `<!-- raw HTML omitted -->` instead. No caller in this
//!   repository uses the sanitized path, and the plan requires escaping.
//!
//! Known divergences (all recorded for the Phase 6 harness; none is exercised
//! by a way the two call sites render today's help text):
//!
//! 1. Table alignment: `pulldown-cmark` always emits `style="text-align: ..."`
//!    on aligned cells; cmark-gfm emits `align="..."` unless
//!    `CMARK_OPT_TABLE_PREFER_STYLE_ATTRIBUTES` is set. Header cells with no
//!    declared alignment also get no attribute here, whereas cmark-gfm defaults
//!    them to `align="left"`.
//! 2. Footnotes: `pulldown-cmark` emits each definition inline as
//!    `<div class="footnote-definition">` keyed by its label; cmark-gfm collects
//!    them into a trailing `<section class="footnotes"><ol>` keyed by ordinal.
//! 3. Body text escaping: `pulldown-cmark` leaves `"` and `'` literal in body
//!    text; cmark-gfm's `houdini_escape_html0(secure = 0)` escapes `"` as
//!    `&quot;`. Attribute escaping is matched exactly (`&`, `<`, `>`, `"`).
//! 4. Dangerous URLs: cmark-gfm drops `javascript:`/`vbscript:`/`data:` link
//!    targets when `CMARK_OPT_UNSAFE` is clear; `pulldown-cmark` passes them
//!    through. Both call sites set `CMARK_OPT_UNSAFE`, so this is inert today.
//! 5. Extensions the C++ renderer lacks: this provider always enables
//!    `ENABLE_STRIKETHROUGH` and `ENABLE_TASKLISTS`, but the vendored cmark-gfm
//!    defines no strikethrough or task-list node types (`cmark-gfm.hxx`), so
//!    `~~x~~` and `- [x] y` render as literal text there and as `<del>`/`<input>`
//!    here. Enabling both is a plan requirement; the C++ parser only ever
//!    varied strikethrough through `CMARK_OPT_STRIKETHROUGH_DOUBLE_TILDE`,
//!    which no caller sets and which the vendored parser does not implement.
//!
//! The sanitized (no-`CMARK_OPT_UNSAFE`) raw-HTML path also differs by design:
//! this provider escapes the markup (`&lt;div&gt;`) whereas cmark-gfm emits the
//! comment `<!-- raw HTML omitted -->`. No caller in this repository uses that
//! path, and the plan requires escaping.
//!
//! `panic = "abort"` is workspace-wide, so no `catch_unwind` belongs here. The
//! entry points instead avoid every panic path: invalid UTF-8 is repaired with
//! `String::from_utf8_lossy`, null pointers are reported as failures, and the
//! allocation length is computed with `checked_add`.
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

use std::borrow::Cow;
use std::os::raw::c_char;
use std::ptr;

use pulldown_cmark::{CodeBlockKind, CowStr, Event, Options, Parser, Tag, html};

pub mod options;

/// Parser options that this provider always enables.
///
/// Tables, strikethrough, footnotes and task lists are always on: the C++
/// renderer attaches the table extension unconditionally, and the remaining
/// three have no negative-cost alternative here. Every parsed document in this
/// repository is help text, so enabling them cannot change plain prose.
fn parser_options(options: i32) -> Options {
    let mut parser_options = Options::ENABLE_TABLES
        | Options::ENABLE_STRIKETHROUGH
        | Options::ENABLE_FOOTNOTES
        | Options::ENABLE_TASKLISTS;
    if (options & options::CMARK_OPT_SMART) != 0 {
        parser_options.insert(Options::ENABLE_SMART_PUNCTUATION);
    }
    parser_options
}

/// Escapes a value for use inside a double-quoted HTML attribute.
///
/// Reproduces `escape_html()` in `html.cpp`, which is
/// `houdini_escape_html0(..., secure = 0)`: only `&`, `<`, `>` and `"` are
/// escaped. `'` and `/` are deliberately left alone because cmark-gfm leaves
/// them alone too; escaping them here would introduce a divergence.
fn escape_html_attribute(value: &str) -> String {
    let mut escaped = String::with_capacity(value.len());
    for character in value.chars() {
        match character {
            '&' => escaped.push_str("&amp;"),
            '<' => escaped.push_str("&lt;"),
            '>' => escaped.push_str("&gt;"),
            '"' => escaped.push_str("&quot;"),
            other => escaped.push(other),
        }
    }
    escaped
}

/// Returns true for the four characters cmark-gfm's `cmark_isspace()` accepts.
///
/// `cmark_ctype.cpp` classifies tab, line feed, carriage return and space as
/// whitespace — and nothing else, not even a form feed. `char::is_ascii_whitespace`
/// is too wide (it includes the form feed) and `char::is_whitespace` far too wide
/// (it includes U+00A0), so the set is spelled out to keep the language token
/// end identical to cmark-gfm's `first_tag` scan.
fn is_cmark_space(character: char) -> bool {
    matches!(character, '\t' | '\n' | '\r' | ' ')
}

/// Adapts a `pulldown-cmark` event stream to the cmark-gfm renderer contract.
///
/// The rewrites are the three documented in the module documentation. Everything
/// else is passed through untouched so `pulldown-cmark`'s own HTML writer keeps
/// deciding block and inline formatting.
struct AbiEvents<I> {
    inner: I,
    hardbreaks: bool,
    allow_raw_html: bool,
    github_pre_lang: bool,
}

impl<'a, I> Iterator for AbiEvents<I>
where
    I: Iterator<Item = Event<'a>>,
{
    type Item = Event<'a>;

    fn next(&mut self) -> Option<Event<'a>> {
        let event: Event<'a> = self.inner.next()?;
        match event {
            Event::Html(text) => Some(if self.allow_raw_html {
                Event::Html(text)
            } else {
                Event::Text(text)
            }),
            Event::InlineHtml(text) => Some(if self.allow_raw_html {
                Event::InlineHtml(text)
            } else {
                Event::Text(text)
            }),
            Event::SoftBreak if self.hardbreaks => Some(Event::HardBreak),
            Event::Start(Tag::CodeBlock(CodeBlockKind::Fenced(info))) if self.github_pre_lang => {
                // cmark-gfm scans from the first byte to the first whitespace
                // (`html.cpp` `first_tag`), so a leading space yields an empty
                // language. `split` on the first cmark-gfm whitespace reproduces
                // that; `split_whitespace` would not, because it also splits on
                // Unicode spaces such as U+00A0.
                let language = info.split(is_cmark_space).next().unwrap_or("");
                if language.is_empty() {
                    // cmark-gfm emits `<pre><code>` when the info string is
                    // empty, whatever the option says; leave that to the
                    // writer, which already does exactly that.
                    Some(Event::Start(Tag::CodeBlock(CodeBlockKind::Fenced(info))))
                } else {
                    // The writer emits `</code></pre>\n` for the matching end
                    // tag, so only the opening needs to change. Unlike the
                    // writer's own code-block path this emits no leading
                    // newline, so a code block that directly follows inline
                    // content within a list item differs from cmark-gfm by one
                    // newline (pending Phase 6 adjudication).
                    let opening =
                        format!("<pre lang=\"{}\"><code>", escape_html_attribute(language));
                    Some(Event::Html(CowStr::Boxed(opening.into_boxed_str())))
                }
            }
            other => Some(other),
        }
    }
}

/// Renders Markdown to HTML using the cmark-gfm-compatible option bits.
///
/// Shared by the C ABI entry point and the snapshot tests.
fn render_markdown(markdown: &str, options_bits: i32) -> String {
    let events = AbiEvents {
        inner: Parser::new_ext(markdown, parser_options(options_bits)),
        hardbreaks: (options_bits & options::CMARK_OPT_HARDBREAKS) != 0,
        allow_raw_html: (options_bits & options::CMARK_OPT_UNSAFE) != 0,
        github_pre_lang: (options_bits & options::CMARK_OPT_GITHUB_PRE_LANG) != 0,
    };
    let mut rendered = String::with_capacity(markdown.len());
    html::push_html(&mut rendered, events);
    rendered
}

/// Renders UTF-8 Markdown to UTF-8 HTML.
///
/// Returns a NUL-terminated buffer whose rendered length is written to
/// `out_len`; release it with [`cmark_abi_free`] passing the same `out_len`.
/// Returns a null pointer when `out_len` is null or when `text` is null with a
/// non-zero `text_len`.
///
/// # Safety
///
/// `text` must point to `text_len` readable bytes, or be null when `text_len`
/// is zero. `out_len` must be a valid, writable `usize` pointer.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn cmark_abi_markdown_to_html(
    text: *const c_char,
    text_len: usize,
    options_bits: i32,
    out_len: *mut usize,
) -> *mut c_char {
    if out_len.is_null() {
        return ptr::null_mut();
    }

    let input: &[u8] = if text_len == 0 {
        &[]
    } else if text.is_null() {
        return ptr::null_mut();
    } else {
        // SAFETY: the caller guarantees `text` points to `text_len` readable bytes.
        unsafe { std::slice::from_raw_parts(text.cast::<u8>(), text_len) }
    };

    // Invalid UTF-8 is replaced rather than rejected: the ABI must never fail on
    // input the C++ renderer accepted, and it must never panic.
    let markdown: Cow<'_, str> = String::from_utf8_lossy(input);
    let rendered = render_markdown(markdown.as_ref(), options_bits);

    // One extra byte for the NUL. `checked_add` keeps an absurd length from
    // reaching an overflow panic path.
    let Some(allocated_len) = rendered.len().checked_add(1) else {
        return ptr::null_mut();
    };
    let mut buffer: Vec<u8> = Vec::with_capacity(allocated_len);
    buffer.extend_from_slice(rendered.as_bytes());
    buffer.push(0u8);
    let boxed: Box<[u8]> = buffer.into_boxed_slice();
    let rendered_len = rendered.len();
    let raw = Box::into_raw(boxed).cast::<u8>();

    // SAFETY: `out_len` was checked for null above and is writable.
    unsafe { out_len.write(rendered_len) };
    raw.cast::<c_char>()
}

/// Frees a buffer returned by [`cmark_abi_markdown_to_html`].
///
/// `len` must be the `out_len` reported by that call.
///
/// # Safety
///
/// `ptr` must be null or a pointer returned by `cmark_abi_markdown_to_html`, and
/// `len` must be the `out_len` that call reported. A pointer must not be freed
/// twice.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn cmark_abi_free(ptr: *mut c_char, len: usize) {
    if ptr.is_null() {
        return;
    }
    let Some(allocated_len) = len.checked_add(1) else {
        return;
    };
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr.cast::<u8>(), allocated_len);
    // SAFETY: `slice_ptr` was produced by `Box::into_raw` on a `Box<[u8]>` of
    // exactly `allocated_len` bytes with the same base address.
    unsafe { drop(Box::from_raw(slice_ptr)) };
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Renders through the real C ABI and returns the bytes before the NUL.
    ///
    /// Asserts the buffer contract on every call: a non-null pointer, a NUL
    /// exactly at `out_len`, and no NUL before it.
    fn abi_render(markdown: &str, options_bits: i32) -> Vec<u8> {
        let mut out_len: usize = usize::MAX;
        let raw = unsafe {
            cmark_abi_markdown_to_html(
                markdown.as_ptr().cast::<c_char>(),
                markdown.len(),
                options_bits,
                &raw mut out_len,
            )
        };
        assert!(!raw.is_null(), "ABI returned a null buffer");
        assert_ne!(out_len, usize::MAX, "ABI did not write out_len");

        let buffer = unsafe { std::slice::from_raw_parts(raw.cast::<u8>(), out_len + 1) };
        assert_eq!(
            buffer[out_len], 0,
            "buffer is not NUL-terminated at out_len"
        );
        assert!(
            !buffer[..out_len].contains(&0),
            "buffer contains an interior NUL"
        );
        let bytes = buffer[..out_len].to_vec();

        unsafe { cmark_abi_free(raw, out_len) };
        bytes
    }

    fn abi_render_string(markdown: &str, options_bits: i32) -> String {
        String::from_utf8(abi_render(markdown, options_bits)).expect("ABI output is not UTF-8")
    }

    #[test]
    fn option_constants_match_cppmark_html_h() {
        // Mirrors `include/cppmark_html.h:16-30`; the C++ bridge passes these
        // integers unchanged.
        assert_eq!(options::CMARK_OPT_DEFAULT, 0);
        assert_eq!(options::CMARK_OPT_SOURCEPOS, 2);
        assert_eq!(options::CMARK_OPT_HARDBREAKS, 4);
        assert_eq!(options::CMARK_OPT_SAFE, 8);
        assert_eq!(options::CMARK_OPT_NOBREAKS, 16);
        assert_eq!(options::CMARK_OPT_NORMALIZE, 256);
        assert_eq!(options::CMARK_OPT_VALIDATE_UTF8, 512);
        assert_eq!(options::CMARK_OPT_SMART, 1024);
        assert_eq!(options::CMARK_OPT_GITHUB_PRE_LANG, 2048);
        assert_eq!(options::CMARK_OPT_LIBERAL_HTML_TAG, 4096);
        assert_eq!(options::CMARK_OPT_FOOTNOTES, 8192);
        assert_eq!(options::CMARK_OPT_STRIKETHROUGH_DOUBLE_TILDE, 16384);
        assert_eq!(options::CMARK_OPT_TABLE_PREFER_STYLE_ATTRIBUTES, 32768);
        assert_eq!(options::CMARK_OPT_FULL_INFO_STRING, 65536);
        assert_eq!(options::CMARK_OPT_UNSAFE, 131_072);
    }

    #[test]
    fn atx_headings_snapshot() {
        assert_eq!(
            render_markdown(
                "# Title\n\n## Second **level**\n",
                options::CMARK_OPT_UNSAFE
            ),
            "<h1>Title</h1>\n<h2>Second <strong>level</strong></h2>\n"
        );
    }

    #[test]
    fn fenced_code_github_pre_lang_snapshot() {
        // The archive viewer's call site: CMARK_OPT_GITHUB_PRE_LANG | CMARK_OPT_UNSAFE.
        let bits = options::CMARK_OPT_GITHUB_PRE_LANG | options::CMARK_OPT_UNSAFE;
        assert_eq!(
            render_markdown("```rust\nfn main() {}\n```\n", bits),
            "<pre lang=\"rust\"><code>fn main() {}\n</code></pre>\n"
        );

        // Only the first whitespace-delimited token is the language, matching
        // cmark-gfm's `first_tag` scan in `html.cpp`.
        assert_eq!(
            render_markdown("```c++ extra words\nint x;\n```\n", bits),
            "<pre lang=\"c++\"><code>int x;\n</code></pre>\n"
        );

        // An empty info string stays `<pre><code>` whatever the option says.
        assert_eq!(
            render_markdown("```\nplain\n```\n", bits),
            "<pre><code>plain\n</code></pre>\n"
        );

        // A whitespace-only info string likewise produces no `lang` attribute.
        assert_eq!(
            render_markdown("```   \nplain\n```\n", bits),
            "<pre><code>plain\n</code></pre>\n"
        );

        // The language is attribute-escaped as cmark-gfm's secure houdini path does.
        assert_eq!(
            render_markdown("```c&d\"e\ncode\n```\n", bits),
            "<pre lang=\"c&amp;d&quot;e\"><code>code\n</code></pre>\n"
        );

        // A tab also ends the language token; a non-breaking space does not,
        // because cmark-gfm's `cmark_isspace()` is ASCII-only.
        assert_eq!(
            render_markdown("```c++\tfoo\ncode\n```\n", bits),
            "<pre lang=\"c++\"><code>code\n</code></pre>\n"
        );
        assert_eq!(
            render_markdown("```c++\u{a0}foo\ncode\n```\n", bits),
            "<pre lang=\"c++\u{a0}foo\"><code>code\n</code></pre>\n"
        );
    }

    #[test]
    fn fenced_code_default_class_snapshot() {
        // Without CMARK_OPT_GITHUB_PRE_LANG the writer's own class form is kept.
        assert_eq!(
            render_markdown("```rust\nfn main() {}\n```\n", options::CMARK_OPT_UNSAFE),
            "<pre><code class=\"language-rust\">fn main() {}\n</code></pre>\n"
        );
    }

    #[test]
    fn gfm_table_snapshot() {
        // Alignment is exercised: `pulldown-cmark` 0.13 always emits the
        // `style=\"text-align: ...\"` form, which is recorded as divergence from
        // cmark-gfm's `align=\"...\"`.
        assert_eq!(
            render_markdown(
                "| left | right |\n|:-----|------:|\n| a | b |\n",
                options::CMARK_OPT_UNSAFE
            ),
            "<table><thead><tr><th style=\"text-align: left\">left</th>\
<th style=\"text-align: right\">right</th></tr></thead><tbody>\n\
<tr><td style=\"text-align: left\">a</td>\
<td style=\"text-align: right\">b</td></tr>\n\
</tbody></table>\n"
        );
    }

    #[test]
    fn strikethrough_snapshot() {
        assert_eq!(
            render_markdown("~~gone~~ and ~also~\n", options::CMARK_OPT_UNSAFE),
            "<p><del>gone</del> and <del>also</del></p>\n"
        );
    }

    #[test]
    fn footnote_definition_and_reference_snapshot() {
        // `pulldown-cmark` numbers references by first appearance and emits a
        // `<div class=\"footnote-definition\">` block rather than cmark-gfm's
        // trailing `<section class=\"footnotes\"><ol>`; recorded as divergence.
        assert_eq!(
            render_markdown(
                "Text[^note].\n\n[^note]: The note.\n",
                options::CMARK_OPT_UNSAFE
            ),
            "<p>Text<sup class=\"footnote-reference\"><a href=\"#note\">1</a></sup>.</p>\n\
<div class=\"footnote-definition\" id=\"note\">\
<sup class=\"footnote-definition-label\">1</sup>\n\
<p>The note.</p>\n\
</div>\n"
        );
    }

    #[test]
    fn raw_html_block_snapshot() {
        // CMARK_OPT_UNSAFE is set by both call sites, so the block passes through.
        assert_eq!(
            render_markdown(
                "<div class=\"admonition\">\nraw\n</div>\n",
                options::CMARK_OPT_UNSAFE
            ),
            "<div class=\"admonition\">\nraw\n</div>\n"
        );
    }

    #[test]
    fn raw_html_is_escaped_without_unsafe() {
        // No caller uses this path; the plan requires escaping, not cmark-gfm's
        // `<!-- raw HTML omitted -->` comment.
        assert_eq!(
            render_markdown("<div class=\"x\">raw</div>\n", 0),
            "&lt;div class=\"x\"&gt;raw&lt;/div&gt;\n"
        );
        assert_eq!(
            render_markdown("a <b>bold</b> c\n", 0),
            "<p>a &lt;b&gt;bold&lt;/b&gt; c</p>\n"
        );
    }

    #[test]
    fn hard_line_break_snapshot() {
        // The property-manager call site: CMARK_OPT_UNSAFE | CMARK_OPT_HARDBREAKS.
        let bits = options::CMARK_OPT_UNSAFE | options::CMARK_OPT_HARDBREAKS;
        assert_eq!(
            render_markdown("one\ntwo\n", bits),
            "<p>one<br />\ntwo</p>\n"
        );

        // Without the flag a soft break stays a soft break.
        assert_eq!(
            render_markdown("one\ntwo\n", options::CMARK_OPT_UNSAFE),
            "<p>one\ntwo</p>\n"
        );

        // A backslash break is already hard and is unaffected by the flag.
        assert_eq!(
            render_markdown("one\\\ntwo\n", bits),
            "<p>one<br />\ntwo</p>\n"
        );
    }

    #[test]
    fn inline_emphasis_and_links_snapshot() {
        assert_eq!(
            render_markdown(
                "*em* **strong** `code` [link](https://example.com/x?a=1 \"t\")\n",
                options::CMARK_OPT_UNSAFE
            ),
            "<p><em>em</em> <strong>strong</strong> <code>code</code> \
<a href=\"https://example.com/x?a=1\" title=\"t\">link</a></p>\n"
        );
    }

    #[test]
    fn task_lists_and_smart_punctuation() {
        assert_eq!(
            render_markdown("- [x] done\n- [ ] todo\n", options::CMARK_OPT_UNSAFE),
            "<ul>\n<li><input disabled=\"\" type=\"checkbox\" checked=\"\"/>\ndone</li>\n\
<li><input disabled=\"\" type=\"checkbox\"/>\ntodo</li>\n</ul>\n"
        );

        let smart = options::CMARK_OPT_UNSAFE | options::CMARK_OPT_SMART;
        assert_eq!(
            render_markdown("\"quoted\" -- dash...\n", smart),
            "<p>\u{201c}quoted\u{201d} \u{2013} dash\u{2026}</p>\n"
        );
        // Off by default. The plain double quote stays literal: cmark-gfm's
        // secure houdini path would emit `&quot;` in body text, so this is a
        // recorded divergence rather than a match (Phase 6 owns the verdict).
        assert_eq!(
            render_markdown("\"quoted\" -- dash...\n", options::CMARK_OPT_UNSAFE),
            "<p>\"quoted\" -- dash...</p>\n"
        );
        // An ampersand and angle brackets are still escaped in body text.
        assert_eq!(
            render_markdown("a & b < c > d\n", options::CMARK_OPT_UNSAFE),
            "<p>a &amp; b &lt; c &gt; d</p>\n"
        );
    }

    #[test]
    fn abi_empty_input_round_trips() {
        let rendered = abi_render("", options::CMARK_OPT_UNSAFE);
        assert!(rendered.is_empty(), "empty markdown must render empty HTML");
        assert_eq!(abi_render_string("", options::CMARK_OPT_UNSAFE), "");
    }

    #[test]
    fn abi_ascii_paragraph_length_equals_out_len() {
        let markdown = "Hello, world.\n";
        let rendered = abi_render(markdown, options::CMARK_OPT_UNSAFE);
        let expected = "<p>Hello, world.</p>\n";
        assert_eq!(rendered, expected.as_bytes());
        assert_eq!(rendered.len(), expected.len());
    }

    #[test]
    fn abi_multibyte_utf8_paragraph_length_equals_out_len() {
        let markdown = "Grüße — 日本語\n";
        let rendered = abi_render(markdown, options::CMARK_OPT_UNSAFE);
        let expected = "<p>Grüße — 日本語</p>\n";
        assert_eq!(rendered, expected.as_bytes());
        // Byte length, not character count: the ABI length is a byte count.
        assert_eq!(rendered.len(), expected.len());
        assert!(rendered.len() > expected.chars().count());
    }

    #[test]
    fn abi_rejects_null_out_len_and_null_text_with_length() {
        let mut out_len: usize = 0;
        let ok_ptr = unsafe {
            cmark_abi_markdown_to_html("abc".as_ptr().cast::<c_char>(), 3, 0, &raw mut out_len)
        };
        assert!(!ok_ptr.is_null());
        unsafe { cmark_abi_free(ok_ptr, out_len) };

        // A null `out_len` is a programming error; report it instead of writing.
        let rejected = unsafe {
            cmark_abi_markdown_to_html("abc".as_ptr().cast::<c_char>(), 3, 0, ptr::null_mut())
        };
        assert!(rejected.is_null());

        // A null text pointer with a non-zero length is likewise rejected.
        let rejected = unsafe { cmark_abi_markdown_to_html(ptr::null(), 3, 0, &raw mut out_len) };
        assert!(rejected.is_null());
    }

    #[test]
    fn abi_invalid_utf8_is_repaired_not_rejected() {
        // The ABI must never fail on bytes the C++ renderer accepted.
        let invalid = [b'H', 0xFFu8, b'i'];
        let mut out_len: usize = 0;
        let raw = unsafe {
            cmark_abi_markdown_to_html(
                invalid.as_ptr().cast::<c_char>(),
                invalid.len(),
                options::CMARK_OPT_UNSAFE,
                &raw mut out_len,
            )
        };
        assert!(!raw.is_null());
        let bytes = unsafe { std::slice::from_raw_parts(raw.cast::<u8>(), out_len) };
        assert_eq!(bytes, "<p>H\u{fffd}i</p>\n".as_bytes());
        unsafe { cmark_abi_free(raw, out_len) };
    }

    #[test]
    fn abi_free_accepts_null_and_ignores_overflowing_length() {
        unsafe { cmark_abi_free(ptr::null_mut(), 0) };
        // An absurd length must be ignored rather than overflow `len + 1`.
        unsafe { cmark_abi_free(ptr::null_mut(), usize::MAX) };
    }
}
