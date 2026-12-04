//! Tokenizer producing [`Token`] values with
//! [`TokenType::{Word, Number, Symbol, Whitespace}`].
//!
//! Segmentation uses `unicode_segmentation::split_word_bound_indices()`, which
//! implements UAX#29 word boundaries — the same boundary algorithm the C++
//! `tokenizer.cpp` obtains from `uni_algo::ranges::word`. Each segment is then
//! classified with the exact precedence of `tokenizer.cpp:41-64`:
//!
//! 1. a segment dominated by a letter code point becomes a [`TokenType::Word`],
//! 2. a numeric segment becomes a [`TokenType::Number`],
//! 3. whitespace segments are skipped (never emitted),
//! 4. quote / mid / underscore segments become [`TokenType::Symbol`],
//! 5. kana / ideographic segments become [`TokenType::Word`],
//! 6. every other segment is skipped.
//!
//! The C++ tokenizer never emits `TokenType::whitespace` (it `continue`s before
//! the push at `tokenizer.cpp:51`), yet `phrase_table.cpp` still tests for it.
//! That dead check is reproduced in `phrase_table`; this module likewise never
//! emits the variant.
//!
//! Lowercasing uses `unicode_case_mapping` full mappings, matching
//! `una::cases::to_lowercase_utf8` in the C++ implementation.

use unicode_segmentation::UnicodeSegmentation;

/// Lexical class of a [`Token`].
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum TokenType {
    /// Alphabetic (or kana / ideographic) run.
    Word,
    /// Numeric run such as `32.3`.
    Number,
    /// A run of quote, mid-word or underscore characters.
    Symbol,
    /// Whitespace run.
    ///
    /// Never produced by [`tokenize`] — kept so the phrase table can retain the
    /// C++ `token.type == TokenType::whitespace` check verbatim.
    Whitespace,
}

/// A single tokenizing result.
///
/// `text` borrows from the input passed to [`tokenize`]; `offset` is its byte
/// offset within that input.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Token<'a> {
    /// The token's source slice.
    pub text: &'a str,
    /// Byte offset of `text` within the tokenized string.
    pub offset: usize,
    /// Lexical class of the token.
    pub ty: TokenType,
}

// Word-break property ordinals, mirroring the ordering that `uni_algo` assigns
// (see `impl_segment_word.h:26-49`). Only the relative order matters because a
// segment is classified by the highest property among its code points.
const PROP_OTHER: u32 = 0;
const PROP_CR: u32 = 1;
const PROP_LF: u32 = 2;
const PROP_NEWLINE: u32 = 3;
const PROP_SINGLE_QUOTE: u32 = 7;
const PROP_DOUBLE_QUOTE: u32 = 8;
const PROP_MIDNUMLET: u32 = 9;
const PROP_MIDLETTER: u32 = 10;
const PROP_MIDNUM: u32 = 11;
const PROP_EXTENDNUMLET: u32 = 12;
const PROP_WSEGSPACE: u32 = 13;
const PROP_NUMERIC: u32 = 14;
const PROP_ALETTER: u32 = 15;
const PROP_REMAINING_ALPHABETIC: u32 = 17;
const PROP_KATAKANA: u32 = 18;
const PROP_HIRAGANA: u32 = 19;
const PROP_IDEOGRAPHIC: u32 = 20;
/// Sentinel for code points that WB4 attaches to the preceding character
/// (Extend, Format, ZWJ); they are ignored when computing a segment's property.
const PROP_IGNORED: u32 = u32::MAX;

/// True for code points with the Extend / Format / ZWJ word-break properties
/// that WB4 folds into the preceding segment.
fn is_ignored_prop(ch: char) -> bool {
    let value = ch as u32;
    matches!(
        value,
        0x0300..=0x036F
            | 0x1AB0..=0x1AFF
            | 0x1DC0..=0x1DFF
            | 0x20D0..=0x20FF
            | 0xFE00..=0xFE0F
            | 0xFE20..=0xFE2F
            | 0xE0100..=0xE01EF
            | 0x00AD
            | 0x200B..=0x200F
            | 0x202A..=0x202E
            | 0x2060..=0x206F
            | 0xFEFF
    ) || ch == '\u{200D}'
}

/// Approximate the Katakana word-break class.
fn is_katakana(ch: char) -> bool {
    matches!(
        ch as u32,
        0x30A0..=0x30FF | 0x31F0..=0x31FF | 0x32D0..=0x32FE | 0xFF66..=0xFF9D | 0x1B000 | 0x1B120..=0x1B12F
    )
}

/// Approximate the Hiragana word-break class.
fn is_hiragana(ch: char) -> bool {
    matches!(
        ch as u32,
        0x3040..=0x309F | 0x1B001..=0x1B11F | 0x1B150..=0x1B152
    )
}

/// Approximate the Ideographic word-break class.
fn is_ideographic(ch: char) -> bool {
    matches!(
        ch as u32,
        0x3400..=0x4DBF | 0x4E00..=0x9FFF | 0xF900..=0xFAFF | 0x20000..=0x3FFFF
    )
}

/// Returns the word-break property ordinal for a single code point.
fn char_prop(ch: char) -> u32 {
    match ch {
        '\r' => PROP_CR,
        '\n' => PROP_LF,
        '\u{000B}' | '\u{000C}' | '\u{0085}' | '\u{2028}' | '\u{2029}' => PROP_NEWLINE,
        '\'' => PROP_SINGLE_QUOTE,
        '"' => PROP_DOUBLE_QUOTE,
        '.' => PROP_MIDNUMLET,
        ':' => PROP_MIDLETTER,
        ',' | ';' => PROP_MIDNUM,
        '_' => PROP_EXTENDNUMLET,
        ' ' => PROP_WSEGSPACE,
        _ => {
            if is_ignored_prop(ch) {
                PROP_IGNORED
            } else if is_ideographic(ch) {
                PROP_IDEOGRAPHIC
            } else if is_hiragana(ch) {
                PROP_HIRAGANA
            } else if is_katakana(ch) {
                PROP_KATAKANA
            } else if ch.is_alphabetic() {
                PROP_ALETTER
            } else if ch.is_numeric() {
                PROP_NUMERIC
            } else {
                PROP_OTHER
            }
        }
    }
}

/// Classifies one UAX#29 segment, returning `None` when it must be skipped.
fn classify(segment: &str) -> Option<TokenType> {
    let mut best = PROP_OTHER;
    for ch in segment.chars() {
        let prop = char_prop(ch);
        if prop == PROP_IGNORED {
            continue;
        }
        if prop > best {
            best = prop;
        }
    }

    // Precedence and ordering identical to tokenizer.cpp:41-64.
    if (PROP_ALETTER..=PROP_REMAINING_ALPHABETIC).contains(&best) {
        Some(TokenType::Word)
    } else if best == PROP_NUMERIC {
        Some(TokenType::Number)
    } else if best == PROP_WSEGSPACE || best == PROP_NEWLINE {
        None
    } else if (PROP_SINGLE_QUOTE..=PROP_EXTENDNUMLET).contains(&best) {
        Some(TokenType::Symbol)
    } else if (PROP_NUMERIC..=PROP_IDEOGRAPHIC).contains(&best) {
        Some(TokenType::Word)
    } else {
        None
    }
}

/// Tokenizes `text`, skipping whitespace and non-word `Other` segments.
pub fn tokenize(text: &str) -> Vec<Token<'_>> {
    let mut tokens: Vec<Token<'_>> = Vec::new();
    for (offset, segment) in text.split_word_bound_indices() {
        if segment.is_empty() {
            continue;
        }
        if let Some(ty) = classify(segment) {
            tokens.push(Token {
                text: segment,
                offset,
                ty,
            });
        }
    }
    tokens
}

/// Full Unicode lowercasing, mirroring `Tokenizer::ToLower`.
pub fn to_lower(text: &str) -> String {
    let mut lowered = String::with_capacity(text.len());
    for ch in text.chars() {
        let mapping = unicode_case_mapping::to_lowercase(ch);
        if mapping == [0, 0] {
            lowered.push(ch);
            continue;
        }
        for code_point in mapping {
            if code_point == 0 {
                continue;
            }
            lowered.push(char::from_u32(code_point).unwrap_or(ch));
        }
    }
    lowered
}

#[cfg(test)]
mod tests {
    use super::*;

    fn words(text: &str) -> Vec<&str> {
        tokenize(text)
            .into_iter()
            .filter(|token| token.ty == TokenType::Word)
            .map(|token| token.text)
            .collect()
    }

    #[test]
    fn ascii_words_and_numbers() {
        let tokens = tokenize("The quick 32.3 fox");
        let types: Vec<TokenType> = tokens.iter().map(|token| token.ty).collect();
        assert_eq!(
            types,
            vec![
                TokenType::Word,
                TokenType::Word,
                TokenType::Number,
                TokenType::Word,
            ]
        );
        assert_eq!(words("The quick 32.3 fox"), vec!["The", "quick", "fox"]);
    }

    #[test]
    fn whitespace_is_never_emitted() {
        for token in tokenize("a b\tc\nd\re") {
            assert_ne!(token.ty, TokenType::Whitespace);
        }
    }

    #[test]
    fn punctuation_other_is_skipped_but_quotes_are_symbols() {
        // '!' and '(' are word-break Other and are dropped; a comma and a
        // standalone quote carry Mid/Quote properties and become symbols.
        let tokens = tokenize("hi, \"there\"!");
        assert!(tokens.iter().all(|token| token.text != "!"));
        assert!(
            tokens
                .iter()
                .any(|token| token.ty == TokenType::Symbol && token.text == ",")
        );
        assert!(
            tokens
                .iter()
                .any(|token| token.ty == TokenType::Symbol && token.text == "\"")
        );
        assert_eq!(words("hi, \"there\"!"), vec!["hi", "there"]);
    }

    #[test]
    fn offsets_are_byte_offsets() {
        let text = "ab cd";
        let tokens = tokenize(text);
        assert_eq!(tokens[0].offset, 0);
        assert_eq!(
            &text[tokens[0].offset..tokens[0].offset + tokens[0].text.len()],
            "ab"
        );
        assert_eq!(tokens[1].offset, 3);
    }

    #[test]
    fn to_lower_uses_full_mappings() {
        assert_eq!(to_lower("HELLO"), "hello");
        assert_eq!(to_lower("İ"), "i\u{0307}");
        assert_eq!(to_lower("ß"), "ß");
    }
}
