//! Word dictionary: build phase ([`Dictionary::add_word`],
//! [`Dictionary::add_stop_words`], [`Dictionary::finalize`]) and query phase
//! ([`Dictionary::lookup`], [`Dictionary::prefix_match`]).
//!
//! Serialization is byte-identical to `dictionary.cpp:191-294`:
//! `u32 word_count`, `u32 num_concepts`, `u32 concept_id_bits`, one
//! NUL-terminated entry per word in ascending byte order, `u32 packed_len`,
//! then `packed_len` little-endian `u32` words holding the bit-packed concept
//! ids.

use std::collections::{BTreeSet, HashMap, HashSet};
use std::sync::Arc;

use crate::bitio::{BitReader, BitWriter};
use crate::tokenizer::to_lower;
use crate::types::{ConceptId, Error, STOP_WORD};

/// Optional stemming callback applied after lowercasing.
pub type StemmerFn = Arc<dyn Fn(&str) -> String + Send + Sync>;

/// Maps words to concept ids, one concept per distinct stem.
#[derive(Default)]
pub struct Dictionary {
    stemmer: Option<StemmerFn>,

    // Build phase
    stem_to_concept: HashMap<String, ConceptId>,
    word_to_concept: HashMap<String, ConceptId>,
    stop_stems: HashSet<String>,
    next_concept_id: ConceptId,

    // After finalize (also used at query time after deserialize)
    sorted_words: Vec<String>,
    sorted_concept_ids: Vec<ConceptId>,
    concept_id_bits: u32,
    num_concepts: u32,
    finalized: bool,
}

impl Dictionary {
    /// Creates an empty dictionary, optionally with a stemmer.
    pub fn new(stemmer: Option<StemmerFn>) -> Self {
        Self {
            stemmer,
            ..Self::default()
        }
    }

    fn stem_word(&self, lowered: &str) -> String {
        match &self.stemmer {
            Some(stemmer) => stemmer(lowered),
            None => lowered.to_string(),
        }
    }

    /// Lowers, stems and assigns a concept id to `word`.
    ///
    /// Returns [`STOP_WORD`] when the stem is a registered stop stem.
    pub fn add_word(&mut self, word: &str) -> ConceptId {
        let lowered_word = to_lower(word);

        // Check if this exact word was already added.
        if let Some(existing) = self.word_to_concept.get(&lowered_word) {
            return *existing;
        }

        let stemmed_word = self.stem_word(&lowered_word);

        // Check stop list.
        if self.stop_stems.contains(&stemmed_word) {
            self.word_to_concept.insert(lowered_word, STOP_WORD);
            return STOP_WORD;
        }

        // Get or create a concept for this stem.
        let concept_id = match self.stem_to_concept.get(&stemmed_word) {
            Some(existing) => *existing,
            None => {
                let assigned = self.next_concept_id;
                self.stem_to_concept.insert(stemmed_word.clone(), assigned);
                self.next_concept_id += 1;
                assigned
            }
        };

        // Map the lowered word to its concept.
        self.word_to_concept.insert(lowered_word, concept_id);

        // Also ensure the stem itself is in the word map (for lookup by stem).
        self.word_to_concept
            .entry(stemmed_word)
            .or_insert(concept_id);

        concept_id
    }

    /// Registers stop words; their stems are excluded from the built index.
    pub fn add_stop_words(&mut self, words: &[String]) {
        for word in words {
            let lowered_word = to_lower(word);
            let stemmed_word = self.stem_word(&lowered_word);
            self.stop_stems.insert(stemmed_word);
        }
    }

    /// Produces the sorted word and concept arrays and the id width.
    pub fn finalize(&mut self) {
        if self.finalized {
            return;
        }

        self.num_concepts = self.next_concept_id;

        // Collect non-stop words into sortable pairs.
        let mut word_pairs: Vec<(String, ConceptId)> =
            Vec::with_capacity(self.word_to_concept.len());
        for (word, concept_id) in &self.word_to_concept {
            if *concept_id != STOP_WORD {
                word_pairs.push((word.clone(), *concept_id));
            }
        }

        // Sort lexicographically by word (byte order, matching std::string).
        word_pairs.sort_by(|left_pair, right_pair| left_pair.0.cmp(&right_pair.0));

        self.sorted_words.clear();
        self.sorted_concept_ids.clear();
        self.sorted_words.reserve(word_pairs.len());
        self.sorted_concept_ids.reserve(word_pairs.len());
        for (word, concept_id) in word_pairs {
            self.sorted_words.push(word);
            self.sorted_concept_ids.push(concept_id);
        }

        // Bits needed per concept id: bit_width(num_concepts), 1 when empty.
        self.concept_id_bits = if self.num_concepts == 0 {
            1
        } else {
            32 - self.num_concepts.leading_zeros()
        };

        self.finalized = true;
    }

    /// Resolves a word to its concept id, or [`STOP_WORD`] if it is a stop word.
    pub fn lookup(&self, word: &str) -> Option<ConceptId> {
        let lowered_word = to_lower(word);
        let stemmed_word = self.stem_word(&lowered_word);

        // Check stop list.
        if self.stop_stems.contains(&stemmed_word) {
            return Some(STOP_WORD);
        }

        // Binary search in the sorted word list for the stem.
        if let Ok(index) = self.sorted_words.binary_search(&stemmed_word) {
            return Some(self.sorted_concept_ids[index]);
        }

        // Also try the lowered form (unstemmed) for an exact match.
        if lowered_word != stemmed_word
            && let Ok(index) = self.sorted_words.binary_search(&lowered_word)
        {
            return Some(self.sorted_concept_ids[index]);
        }

        None
    }

    /// Returns the sorted, de-duplicated concept ids for every word starting
    /// with `prefix`.
    pub fn prefix_match(&self, prefix: &str) -> Vec<ConceptId> {
        let lowered_prefix = to_lower(prefix);
        let start = self
            .sorted_words
            .partition_point(|word| word.as_str() < lowered_prefix.as_str());

        let mut unique_concepts: BTreeSet<ConceptId> = BTreeSet::new();
        for (index, word) in self.sorted_words.iter().enumerate().skip(start) {
            if !word.starts_with(&lowered_prefix) {
                break;
            }
            unique_concepts.insert(self.sorted_concept_ids[index]);
        }

        unique_concepts.into_iter().collect()
    }

    /// Number of distinct words (sorted, non-stop) once finalized.
    pub fn num_words(&self) -> usize {
        if self.finalized {
            self.sorted_words.len()
        } else {
            self.word_to_concept.len()
        }
    }

    /// Number of concepts created (including those hidden behind stop words).
    pub fn num_concepts(&self) -> usize {
        if self.finalized {
            self.num_concepts as usize
        } else {
            self.next_concept_id as usize
        }
    }

    /// Serializes to the `.kfts` dictionary section layout.
    pub fn serialize(&self) -> Vec<u8> {
        let mut result: Vec<u8> = Vec::new();

        let word_count = self.sorted_words.len() as u32;

        write_u32(&mut result, word_count);
        write_u32(&mut result, self.num_concepts);
        write_u32(&mut result, self.concept_id_bits);

        // Sorted words (NUL-terminated).
        for word in &self.sorted_words {
            result.extend_from_slice(word.as_bytes());
            result.push(0);
        }

        // Bit-pack concept ids.
        let mut writer = BitWriter::new();
        for &concept_id in &self.sorted_concept_ids {
            writer.write_bits(concept_id, self.concept_id_bits);
        }
        let packed_words = writer.finish();

        write_u32(&mut result, packed_words.len() as u32);
        for packed_word in packed_words {
            write_u32(&mut result, packed_word);
        }

        result
    }

    /// Rebuilds a dictionary from a serialized section.
    ///
    /// The C++ parser reads unchecked; this port stops early and returns the
    /// partially-built dictionary instead of reading out of bounds (the crate
    /// aborts on panic, so bounds must be checked explicitly). A well-formed
    /// section deserializes identically to the C++ implementation.
    pub fn deserialize(data: &[u8]) -> Self {
        let mut dict = Dictionary::default();

        if data.len() < 12 {
            return dict;
        }

        let mut offset = 0_usize;
        let word_count = read_u32(data, offset);
        offset += 4;
        dict.num_concepts = read_u32(data, offset);
        offset += 4;
        dict.concept_id_bits = read_u32(data, offset);
        offset += 4;

        // Read sorted words (NUL-terminated).
        dict.sorted_words.reserve(word_count as usize);
        for _ in 0..word_count {
            if offset > data.len() {
                // C++ would read past the buffer here; stop instead.
                dict.finalized = true;
                return dict;
            }
            let rest = &data[offset..];
            let word_length = rest
                .iter()
                .position(|byte| *byte == 0)
                .unwrap_or(rest.len());
            if word_length == rest.len() {
                // Missing terminator: abandon the rest, as C++ cannot describe it.
                dict.sorted_words
                    .push(String::from_utf8_lossy(&rest[..word_length]).into_owned());
                dict.finalized = true;
                return dict;
            }
            dict.sorted_words
                .push(String::from_utf8_lossy(&rest[..word_length]).into_owned());
            offset += word_length + 1;
        }

        // Read packed concept ids.
        if offset + 4 > data.len() {
            dict.finalized = true;
            return dict;
        }
        let packed_count = read_u32(data, offset);
        offset += 4;
        let mut packed_words: Vec<u32> = Vec::with_capacity(packed_count as usize);
        for _ in 0..packed_count {
            if offset + 4 > data.len() {
                dict.finalized = true;
                return dict;
            }
            packed_words.push(read_u32(data, offset));
            offset += 4;
        }

        // Unpack concept ids.
        dict.sorted_concept_ids.reserve(word_count as usize);
        if !packed_words.is_empty() && word_count > 0 {
            let mut reader = BitReader::new(&packed_words);
            for _ in 0..word_count {
                dict.sorted_concept_ids
                    .push(reader.read_bits(dict.concept_id_bits));
            }
        }

        dict.finalized = true;
        dict
    }
}

/// Little-endian `u32` writer matching the C++ `write_u32` lambda.
fn write_u32(out: &mut Vec<u8>, value: u32) {
    out.push((value & 0xFF) as u8);
    out.push(((value >> 8) & 0xFF) as u8);
    out.push(((value >> 16) & 0xFF) as u8);
    out.push(((value >> 24) & 0xFF) as u8);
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

/// Converts a serialization failure into the shared error type.
///
/// The dictionary serializer itself is infallible; the helper exists so callers
/// that funnel every section through one error path stay consistent.
#[allow(dead_code)]
pub(crate) fn dictionary_serialize_error() -> Error {
    Error::io_error
}

#[cfg(test)]
mod tests {
    use super::*;

    fn build() -> Dictionary {
        let mut dict = Dictionary::new(None);
        dict.add_stop_words(&["the".to_string(), "and".to_string()]);
        dict.add_word("Running");
        dict.add_word("runs");
        dict.add_word("runner");
        dict.add_word("the");
        dict.add_word("quick");
        dict.finalize();
        dict
    }

    #[test]
    fn stop_words_resolve_to_stop_word() {
        let dict = build();
        assert_eq!(dict.lookup("the"), Some(STOP_WORD));
        assert_eq!(dict.lookup("THE"), Some(STOP_WORD));
    }

    #[test]
    fn lookup_is_case_insensitive() {
        let dict = build();
        assert_eq!(dict.lookup("QUICK"), dict.lookup("quick"));
        assert!(dict.lookup("quick").is_some());
    }

    #[test]
    fn prefix_match_is_sorted_and_unique() {
        let dict = build();
        let matches = dict.prefix_match("run");
        assert!(!matches.is_empty());
        let mut sorted = matches.clone();
        sorted.sort_unstable();
        sorted.dedup();
        assert_eq!(matches, sorted);
    }

    #[test]
    fn round_trip_preserves_lookup() {
        let dict = build();
        let bytes = dict.serialize();
        let restored = Dictionary::deserialize(&bytes);

        assert_eq!(restored.num_words(), dict.num_words());
        assert_eq!(restored.num_concepts(), dict.num_concepts());
        for word in ["quick", "running", "runner"] {
            assert_eq!(restored.lookup(word), dict.lookup(word));
        }
    }

    #[test]
    fn header_layout_matches_documented_order() {
        let dict = build();
        let bytes = dict.serialize();
        assert_eq!(read_u32(&bytes, 0), dict.sorted_words.len() as u32);
        assert_eq!(read_u32(&bytes, 4), dict.num_concepts);
        assert_eq!(read_u32(&bytes, 8), dict.concept_id_bits);
    }

    #[test]
    fn empty_dictionary_round_trips() {
        let mut dict = Dictionary::new(None);
        dict.finalize();
        let bytes = dict.serialize();
        assert_eq!(read_u32(&bytes, 0), 0);
        assert_eq!(read_u32(&bytes, 4), 0);
        assert_eq!(read_u32(&bytes, 8), 1); // concept_id_bits floor
        let restored = Dictionary::deserialize(&bytes);
        assert_eq!(restored.num_words(), 0);
    }

    #[test]
    fn short_input_yields_empty_dictionary() {
        let dict = Dictionary::deserialize(&[1, 2, 3]);
        assert_eq!(dict.num_words(), 0);
        assert!(!dict.finalized);
    }
}
