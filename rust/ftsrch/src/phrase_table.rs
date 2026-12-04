//! Phrase table: token frequency analysis and the compact token encoding used
//! by `phrase_table.cpp`.
//!
//! The table ranks every distinct token by descending frequency (ties broken
//! alphabetically) and then encodes a token stream with three forms:
//!
//! - `index_low`: a single byte `0x00..=0x7F` for ranks below 128,
//! - `index_medium`: two bytes `0x80 | (adjusted >> 8)` plus the low byte for
//!   ranks below 128 + 16384,
//! - `literal`: the [`LITERAL_MARKER`] `0xC0`, a one-byte length and the raw
//!   bytes, for any higher rank or for a token that is not in the table.
//!
//! Text between tokens is preserved as either a single [`SPACE_MARKER`]
//! (`0xFE`) when the gap is exactly one space, or as a literal run.
//!
//! As in the C++ implementation, the tokenizer never emits
//! [`TokenType::Whitespace`], so the `token.type == whitespace` checks in
//! `phrase_table.cpp:25` and `:73` are dead. They are reproduced here so the
//! port can be audited line for line against the C++ source.
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

use std::collections::HashMap;

use crate::tokenizer::{TokenType, tokenize};

/// Highest token rank encoded in the one-byte `index_low` form.
const INDEX_LOW_MAX: u32 = 128;
/// Highest token rank encoded in the two-byte `index_medium` form.
const INDEX_MEDIUM_MAX: u32 = 128 + 16_384;
/// Marker introducing a literal byte run.
const LITERAL_MARKER: u8 = 0xC0;
/// Marker introducing a single space.
const SPACE_MARKER: u8 = 0xFE;

/// Rank-sorted token table with a compress/decompress codec.
#[derive(Debug, Default)]
pub struct PhraseTable {
    // Build phase
    token_freq: HashMap<String, u32>,
    built: bool,

    // After build
    tokens_by_rank: Vec<String>,
    token_to_index: HashMap<String, u32>,
}

impl PhraseTable {
    /// Creates an empty, unbuilt table.
    pub fn new() -> Self {
        Self::default()
    }

    /// True once [`PhraseTable::build`] or [`PhraseTable::deserialize`] has
    /// populated the rank table (the C++ `m_built` flag).
    pub fn is_built(&self) -> bool {
        self.built
    }

    /// Counts every non-whitespace token in `text`.
    pub fn scan(&mut self, text: &str) {
        for token in tokenize(text) {
            // Dead check kept verbatim: the tokenizer never emits whitespace.
            if token.ty == TokenType::Whitespace {
                continue;
            }
            let counter = self.token_freq.entry(token.text.to_string()).or_insert(0);
            *counter = counter.wrapping_add(1);
        }
    }

    /// Ranks the scanned tokens by frequency, then alphabetically.
    pub fn build(&mut self) {
        let mut freq_list: Vec<(String, u32)> = self
            .token_freq
            .iter()
            .map(|(token, count)| (token.clone(), *count))
            .collect();

        // Frequency descending, tie-break alphabetically — the exact ordering
        // of `phrase_table.cpp:39-48`.
        freq_list.sort_unstable_by(|left_pair, right_pair| {
            if left_pair.1 != right_pair.1 {
                return right_pair.1.cmp(&left_pair.1);
            }
            left_pair.0.cmp(&right_pair.0)
        });

        self.tokens_by_rank.clear();
        self.tokens_by_rank.reserve(freq_list.len());

        for (token, _count) in freq_list {
            self.tokens_by_rank.push(token.clone());
            // Insert-or-assign, matching `m_token_to_index[entry.first] = ...`.
            self.token_to_index
                .insert(token, (self.tokens_by_rank.len() - 1) as u32);
        }

        self.built = true;
    }

    /// Encodes `text` with the ranked table.
    ///
    /// Text gaps that are not exactly one space and tokens that are missing
    /// from the table (or ranked above [`INDEX_MEDIUM_MAX`]) are written as
    /// literal runs. The length byte truncates to `u8`, exactly as the C++
    /// `static_cast<std::uint8_t>` does.
    pub fn compress(&self, text: &str) -> Vec<u8> {
        let mut result: Vec<u8> = Vec::new();
        let mut current_pos: usize = 0;

        for token in tokenize(text) {
            if token.ty == TokenType::Whitespace {
                continue;
            }

            if token.offset > current_pos {
                let text_gap = &text[current_pos..token.offset];
                push_gap(&mut result, text_gap);
            }

            match self.token_to_index.get(token.text) {
                Some(&index) if index < INDEX_LOW_MAX => {
                    result.push(index as u8);
                }
                Some(&index) if index < INDEX_MEDIUM_MAX => {
                    let adjusted_index = index - INDEX_LOW_MAX;
                    result.push(0x80 | ((adjusted_index >> 8) as u8));
                    result.push((adjusted_index & 0xFF) as u8);
                }
                _ => {
                    push_literal(&mut result, token.text);
                }
            }

            current_pos = token.offset + token.text.len();
        }

        if current_pos < text.len() {
            push_gap(&mut result, &text[current_pos..]);
        }

        result
    }

    /// Expands a stream produced by [`PhraseTable::compress`].
    ///
    /// The C++ decoder appends raw bytes to a `std::string`; this port
    /// accumulates the same bytes and repairs invalid UTF-8 with
    /// `String::from_utf8_lossy`, because the Rust type cannot carry invalid
    /// UTF-8. Encoded streams are built from UTF-8 slices, so the repair is
    /// inert for well-formed data.
    pub fn decompress(&self, data: &[u8]) -> String {
        let mut result: Vec<u8> = Vec::new();
        let mut position: usize = 0;

        while position < data.len() {
            let selector = data[position];

            if selector == SPACE_MARKER {
                result.push(b' ');
                position += 1;
                continue;
            }

            if selector == LITERAL_MARKER {
                position += 1;
                if position >= data.len() {
                    break;
                }
                let length = data[position] as usize;
                position += 1;
                if position + length > data.len() {
                    break;
                }
                result.extend_from_slice(&data[position..position + length]);
                position += length;
                continue;
            }

            if (selector & 0x80) != 0 {
                // index_medium: two-byte encoding.
                let high = u32::from(selector & 0x3F);
                position += 1;
                if position >= data.len() {
                    break;
                }
                let low_bits = u32::from(data[position]);
                position += 1;
                let index = ((high << 8) | low_bits) + INDEX_LOW_MAX;
                if let Some(token) = self.tokens_by_rank.get(index as usize) {
                    result.extend_from_slice(token.as_bytes());
                }
                continue;
            }

            // index_low: one-byte encoding (0x00-0x7F).
            let index = u32::from(selector);
            position += 1;
            if let Some(token) = self.tokens_by_rank.get(index as usize) {
                result.extend_from_slice(token.as_bytes());
            }
        }

        String::from_utf8_lossy(&result).into_owned()
    }

    /// Serializes to `u32 token_count` followed by NUL-terminated tokens.
    pub fn serialize(&self) -> Vec<u8> {
        let mut result: Vec<u8> = Vec::new();

        push_u32(&mut result, self.tokens_by_rank.len() as u32);
        for token in &self.tokens_by_rank {
            result.extend_from_slice(token.as_bytes());
            result.push(0);
        }

        result
    }

    /// Rebuilds a table from a serialized section.
    ///
    /// Mirrors `phrase_table.cpp:241-287`, including the early return when the
    /// buffer ends mid-token (the C++ code returns the table before recording
    /// that token, and leaves `m_built` clear).
    pub fn deserialize(data: &[u8]) -> Self {
        let mut table = PhraseTable::default();

        if data.len() < 4 {
            return table;
        }

        let mut position: usize = 0;
        let token_count = read_u32(data, position);
        position += 4;

        table.tokens_by_rank.reserve(token_count as usize);

        for token_index in 0..token_count {
            let token_start = position;
            while position < data.len() && data[position] != 0 {
                position += 1;
            }

            if position >= data.len() {
                return table;
            }

            let token = String::from_utf8_lossy(&data[token_start..position]).into_owned();

            // Skip the NUL separator.
            position += 1;

            table.token_to_index.insert(token.clone(), token_index);
            table.tokens_by_rank.push(token);
        }

        table.built = true;
        table
    }
}

/// Writes a text gap as either the single-space marker or a literal run.
fn push_gap(out: &mut Vec<u8>, gap: &str) {
    if gap == " " {
        out.push(SPACE_MARKER);
        return;
    }
    push_literal(out, gap);
}

/// Writes a literal run: marker, truncated length byte, raw bytes.
fn push_literal(out: &mut Vec<u8>, literal: &str) {
    out.push(LITERAL_MARKER);
    out.push(literal.len() as u8);
    out.extend_from_slice(literal.as_bytes());
}

/// Little-endian `u32` writer matching the C++ `write_u32` lambda.
fn push_u32(out: &mut Vec<u8>, value: u32) {
    out.extend_from_slice(&value.to_le_bytes());
}

/// Little-endian `u32` reader. The caller guarantees four bytes are present.
fn read_u32(data: &[u8], offset: usize) -> u32 {
    u32::from_le_bytes([
        data[offset],
        data[offset + 1],
        data[offset + 2],
        data[offset + 3],
    ])
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Builds a table with more than 128 distinct tokens so the
    /// `index_medium` encoding is exercised.
    fn sample_text() -> String {
        let mut text = String::new();
        for index in 0..200 {
            text.push_str("word");
            text.push_str(&index.to_string());
            text.push(' ');
        }
        // Repeats, punctuation and a double-space gap.
        text.push_str("word0 word1,  word2!");
        text
    }

    fn built_table() -> PhraseTable {
        let text = sample_text();
        let mut table = PhraseTable::new();
        table.scan(&text);
        table.build();
        table
    }

    #[test]
    fn build_ranks_by_frequency_then_alphabetically() {
        let mut table = PhraseTable::new();
        table.scan("b a a c c c");
        table.build();

        // Ranks: c (3), a (2), b (1).
        let compressed = table.compress("c a b");
        assert_eq!(compressed, vec![0, SPACE_MARKER, 1, SPACE_MARKER, 2]);
    }

    #[test]
    fn compress_decompress_round_trips_text() {
        let table = built_table();
        let text = sample_text();

        let compressed = table.compress(&text);
        let restored = table.decompress(&compressed);
        assert_eq!(restored, text);
    }

    #[test]
    fn medium_encoding_is_used_above_rank_127() {
        let table = built_table();
        let text = sample_text();
        let compressed = table.compress(&text);

        // First byte of an index_medium pair always lands in 0x80..=0xBF.
        assert!(
            compressed.iter().any(|byte| (0x80..=0xBF).contains(byte)),
            "expected at least one index_medium byte"
        );
        assert!(compressed.contains(&SPACE_MARKER));
        assert!(compressed.contains(&LITERAL_MARKER));
    }

    #[test]
    fn serialize_deserialize_round_trips() {
        let table = built_table();
        let bytes = table.serialize();
        let restored = PhraseTable::deserialize(&bytes);

        assert_eq!(restored.serialize(), bytes);

        let text = sample_text();
        let compressed = restored.compress(&text);
        assert_eq!(restored.decompress(&compressed), text);
    }

    #[test]
    fn unknown_token_is_written_as_literal() {
        let mut table = PhraseTable::new();
        table.scan("alpha");
        table.build();

        let compressed = table.compress("beta");
        assert_eq!(compressed[0], LITERAL_MARKER);
        assert_eq!(compressed[1], 4);
        assert_eq!(&compressed[2..], b"beta");
        assert_eq!(table.decompress(&compressed), "beta");
    }

    #[test]
    fn short_input_yields_unbuilt_table() {
        let table = PhraseTable::deserialize(&[1, 2]);
        assert!(!table.built);
        assert!(table.tokens_by_rank.is_empty());
    }

    #[test]
    fn truncated_token_returns_partial_table() {
        // token_count = 1, then a token with no NUL terminator.
        let bytes = [1_u8, 0, 0, 0, b'a', b'b'];
        let table = PhraseTable::deserialize(&bytes);
        assert!(!table.built);
        assert!(table.tokens_by_rank.is_empty());
    }
}
