//! Inverted-index collection: per-document concept frequencies, TF-IDF weight
//! computation and the serialized inverted index.
//!
//! This is a port of `collection.cpp`. The build path
//! ([`Collection::begin_document`], [`Collection::record_concept`],
//! [`Collection::end_document`], [`Collection::finalize`]) preserves the exact
//! operation order of `collection.cpp:44-230`, including the `f64` accumulation
//! order that determines the low bits of every encoded weight:
//!
//! 1. document frequency per concept,
//! 2. IDF per concept (`standard` = `ln(N / df)`, `probabilistic` =
//!    `max(ln((N - df) / df), 0)`),
//! 3. TF per (document, concept) pair with `aug_norm` as the default,
//! 4. per-document normalisation (`cosine` by default),
//! 5. clamp to `[0, 1]`, then `(weight * 65535.0) as u16`.
//!
//! The serialized layout matches `collection.cpp:269-329`: `u32 doc_count`,
//! `u32 concept_count`, then per concept `u32 doc_count`, `u32 packed_size`,
//! `packed_size` little-endian `u32` words, and `doc_count` pairs of a
//! little-endian `u32` doc id followed by a little-endian `u16` weight.
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

use std::collections::HashMap;

use crate::bitio::compress_sorted_ids;
use crate::types::{ConceptId, DocId, WT_ONE, Weight};

/// Term-frequency weighting scheme.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum TfScheme {
    /// Every present concept counts as `1.0`.
    Binary,
    /// `raw / max` — the raw frequency divided by the document maximum.
    MaxNorm,
    /// `0.5 + 0.5 * (raw / max)` — the default.
    #[default]
    AugNorm,
}

/// Inverse-document-frequency weighting scheme.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum IdfScheme {
    /// `ln(num_docs / document_frequency)` — the default.
    #[default]
    Standard,
    /// `max(ln((num_docs - df) / df), 0)`.
    Probabilistic,
}

/// Per-document weight normalisation scheme.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum NormScheme {
    /// No normalisation.
    None,
    /// L2 (cosine) normalisation — the default.
    #[default]
    Cosine,
    /// Divide by the sum of the document's weights.
    Sum,
}

/// Weighting configuration; the defaults are the C++ `WeightConfig` defaults.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct WeightConfig {
    /// Term-frequency scheme.
    pub tf_scheme: TfScheme,
    /// Inverse-document-frequency scheme.
    pub idf_scheme: IdfScheme,
    /// Normalisation scheme.
    pub norm_scheme: NormScheme,
}

/// Build-phase record for one document.
#[derive(Debug, Default)]
struct DocRecord {
    doc_id: DocId,
    term_freqs: HashMap<ConceptId, u16>,
}

/// Finalized inverted-index entry for one concept.
#[derive(Debug, Default, Clone)]
struct ConceptEntry {
    compressed_docs: Vec<u32>,
    doc_count: u32,
    /// `(doc_id, weight)` pairs sorted by doc id for binary-search lookup.
    doc_weights: Vec<(DocId, Weight)>,
}

/// Inverted index built from per-document concept frequencies.
#[derive(Debug, Default)]
pub struct Collection {
    // Build phase
    documents: Vec<DocRecord>,
    current_doc: Option<usize>,
    max_concept_id: ConceptId,

    // After finalize
    concept_entries: Vec<ConceptEntry>,
    doc_count: u32,
    concept_count: u32,
    finalized: bool,
}

impl Collection {
    /// Creates an empty collection.
    pub fn new() -> Self {
        Self::default()
    }

    /// Starts a new document; subsequent [`Collection::record_concept`] calls
    /// count towards it.
    pub fn begin_document(&mut self, doc_id: DocId) {
        debug_assert!(!self.finalized);
        self.documents.push(DocRecord {
            doc_id,
            term_freqs: HashMap::new(),
        });
        self.current_doc = Some(self.documents.len() - 1);
    }

    /// Records one occurrence of `concept_id` in the current document.
    ///
    /// Callers must filter stop words first, as in the C++ `assert`.
    pub fn record_concept(&mut self, concept_id: ConceptId) {
        let Some(current_index) = self.current_doc else {
            return;
        };
        debug_assert!(concept_id != crate::types::STOP_WORD);
        let term_frequency = self.documents[current_index]
            .term_freqs
            .entry(concept_id)
            .or_insert(0);
        *term_frequency = term_frequency.wrapping_add(1);
        self.max_concept_id = std::cmp::max(self.max_concept_id, concept_id);
    }

    /// Ends the current document.
    pub fn end_document(&mut self) {
        self.current_doc = None;
    }

    /// Computes the fixed-point inverted index.
    pub fn finalize(&mut self, config: WeightConfig) {
        if self.finalized {
            return;
        }

        self.doc_count = self.documents.len() as u32;
        self.concept_count = self.max_concept_id.wrapping_add(1);
        self.concept_entries
            .resize(self.concept_count as usize, ConceptEntry::default());

        if self.doc_count == 0 {
            self.finalized = true;
            return;
        }

        // Step 1: document frequency per concept.
        let mut document_frequency: Vec<u32> = vec![0; self.concept_count as usize];
        for doc_record in &self.documents {
            for concept_id in doc_record.term_freqs.keys() {
                document_frequency[*concept_id as usize] += 1;
            }
        }

        // Step 2: IDF per concept.
        let num_docs = f64::from(self.doc_count);
        let mut inverse_document_frequency: Vec<f64> = vec![0.0; self.concept_count as usize];
        for concept_id in 0..self.concept_count as usize {
            if document_frequency[concept_id] == 0 {
                continue;
            }
            let frequency = f64::from(document_frequency[concept_id]);
            if config.idf_scheme == IdfScheme::Standard {
                inverse_document_frequency[concept_id] = (num_docs / frequency).ln();
            } else {
                let probabilistic = ((num_docs - frequency) / frequency).ln();
                inverse_document_frequency[concept_id] = probabilistic.max(0.0);
            }
        }

        // Step 3: TF-IDF weight per (concept, document) pair.
        let mut concept_docs: Vec<Vec<(DocId, f64)>> =
            vec![Vec::new(); self.concept_count as usize];

        for doc_record in &self.documents {
            let mut max_term_frequency: u16 = 0;
            for term_frequency in doc_record.term_freqs.values() {
                max_term_frequency = std::cmp::max(max_term_frequency, *term_frequency);
            }

            for (concept_id, raw_frequency) in &doc_record.term_freqs {
                let raw_frequency_value = f64::from(*raw_frequency);
                let max_frequency_value = f64::from(max_term_frequency);

                let term_freq = match config.tf_scheme {
                    TfScheme::Binary => 1.0,
                    TfScheme::MaxNorm => raw_frequency_value / max_frequency_value,
                    TfScheme::AugNorm => 0.5 + (0.5 * (raw_frequency_value / max_frequency_value)),
                };

                let weight = term_freq * inverse_document_frequency[*concept_id as usize];
                concept_docs[*concept_id as usize].push((doc_record.doc_id, weight));
            }
        }

        // Step 4: per-document normalisation factor.
        let mut doc_norm_factor: HashMap<DocId, f64> = HashMap::new();

        match config.norm_scheme {
            NormScheme::Cosine => {
                let mut doc_squared_weight_sum: HashMap<DocId, f64> = HashMap::new();
                for concept_list in &concept_docs {
                    for (document_id, document_weight) in concept_list {
                        let sum = doc_squared_weight_sum.entry(*document_id).or_insert(0.0);
                        *sum += document_weight * document_weight;
                    }
                }
                for (document_id, squared_weight_sum) in doc_squared_weight_sum {
                    let norm = squared_weight_sum.sqrt();
                    let factor = if norm > 0.0 { 1.0 / norm } else { 1.0 };
                    doc_norm_factor.insert(document_id, factor);
                }
            }
            NormScheme::Sum => {
                let mut document_weight_sum: HashMap<DocId, f64> = HashMap::new();
                for concept_list in &concept_docs {
                    for (document_id, document_weight) in concept_list {
                        let sum = document_weight_sum.entry(*document_id).or_insert(0.0);
                        *sum += document_weight;
                    }
                }
                for (document_id, total_weight) in document_weight_sum {
                    let factor = if total_weight > 0.0 {
                        1.0 / total_weight
                    } else {
                        1.0
                    };
                    doc_norm_factor.insert(document_id, factor);
                }
            }
            NormScheme::None => {}
        }

        // Step 5: build the final inverted index with compressed doc lists.
        for (concept_id, concept_document_weights) in concept_docs.iter_mut().enumerate() {
            if concept_document_weights.is_empty() {
                continue;
            }

            // Sort by doc id for delta compression (ids are unique per concept).
            concept_document_weights.sort_unstable_by_key(|pair| pair.0);

            let mut sorted_doc_ids: Vec<u32> = Vec::with_capacity(concept_document_weights.len());
            let mut doc_weights: Vec<(DocId, Weight)> =
                Vec::with_capacity(concept_document_weights.len());

            for (document_id, raw_weight) in concept_document_weights.iter() {
                sorted_doc_ids.push(*document_id);

                let mut final_weight = *raw_weight;
                if config.norm_scheme != NormScheme::None
                    && let Some(norm_factor) = doc_norm_factor.get(document_id)
                {
                    final_weight *= norm_factor;
                }

                // Clamp to [0, 1] and convert to fixed point.
                final_weight = final_weight.max(0.0);
                final_weight = final_weight.min(1.0);
                let encoded_weight = (final_weight * f64::from(WT_ONE)) as Weight;
                doc_weights.push((*document_id, encoded_weight));
            }

            let entry = &mut self.concept_entries[concept_id];
            entry.doc_count = concept_document_weights.len() as u32;
            entry.compressed_docs = compress_sorted_ids(&sorted_doc_ids, self.doc_count);
            entry.doc_weights = doc_weights;
        }

        // Free build-phase data.
        self.documents.clear();
        self.documents.shrink_to_fit();

        self.finalized = true;
    }

    /// Number of documents in the collection.
    pub fn doc_count(&self) -> u32 {
        self.doc_count
    }

    /// Number of concepts in the collection (at least one, as in C++).
    pub fn concept_count(&self) -> u32 {
        self.concept_count
    }

    /// Compressed doc-id list for `concept_id`, or an empty slice when the id
    /// is out of range.
    pub fn compressed_doc_list(&self, concept_id: ConceptId) -> &[u32] {
        match self.concept_entries.get(concept_id as usize) {
            Some(entry) => &entry.compressed_docs,
            None => &[],
        }
    }

    /// Fixed-point weight of `concept_id` in `doc_id`, or `0` when absent.
    pub fn doc_weight(&self, concept_id: ConceptId, doc_id: DocId) -> Weight {
        let Some(entry) = self.concept_entries.get(concept_id as usize) else {
            return 0;
        };
        match entry
            .doc_weights
            .binary_search_by_key(&doc_id, |pair| pair.0)
        {
            Ok(index) => entry.doc_weights[index].1,
            Err(_) => 0,
        }
    }

    /// Serializes to the `.kfts` collection section layout.
    pub fn serialize(&self) -> Vec<u8> {
        let mut result: Vec<u8> = Vec::new();

        push_u32(&mut result, self.doc_count);
        push_u32(&mut result, self.concept_count);

        for concept_id in 0..self.concept_count as usize {
            let entry = &self.concept_entries[concept_id];
            push_u32(&mut result, entry.doc_count);
            push_u32(&mut result, entry.compressed_docs.len() as u32);
            for packed_word in &entry.compressed_docs {
                push_u32(&mut result, *packed_word);
            }
            for (doc_id, weight) in &entry.doc_weights {
                push_u32(&mut result, *doc_id);
                push_u16(&mut result, *weight);
            }
        }

        result
    }

    /// Rebuilds a collection from a serialized section.
    ///
    /// Every bound the C++ reader checks is reproduced; a failed check returns
    /// the partially-built collection exactly as `collection.cpp` does.
    pub fn deserialize(data: &[u8]) -> Self {
        const U32_BYTES: usize = 4;
        const U16_BYTES: usize = 2;
        const HEADER_BYTES: usize = 2 * U32_BYTES;
        const ENTRY_HEADER_BYTES: usize = 2 * U32_BYTES;
        const WEIGHT_PAIR_BYTES: usize = U32_BYTES + U16_BYTES;

        let mut collection = Collection::default();
        let total_bytes = data.len();

        if total_bytes < HEADER_BYTES {
            return collection;
        }

        let mut offset: usize = 0;
        collection.doc_count = read_u32(data, offset);
        offset += U32_BYTES;
        collection.concept_count = read_u32(data, offset);
        offset += U32_BYTES;

        // Guard against a corrupt concept count triggering a huge allocation:
        // each concept entry occupies at least ENTRY_HEADER_BYTES.
        if (collection.concept_count as usize) > (total_bytes - offset) / ENTRY_HEADER_BYTES {
            return collection;
        }

        collection
            .concept_entries
            .resize(collection.concept_count as usize, ConceptEntry::default());

        for concept_id in 0..collection.concept_count as usize {
            if offset + ENTRY_HEADER_BYTES > total_bytes {
                return collection;
            }
            let doc_count = read_u32(data, offset);
            offset += U32_BYTES;
            let packed_size = read_u32(data, offset);
            offset += U32_BYTES;

            if (packed_size as usize) * U32_BYTES > total_bytes - offset {
                return collection;
            }
            let mut compressed_docs: Vec<u32> = Vec::with_capacity(packed_size as usize);
            for _ in 0..packed_size {
                compressed_docs.push(read_u32(data, offset));
                offset += U32_BYTES;
            }

            if (doc_count as usize) * WEIGHT_PAIR_BYTES > total_bytes - offset {
                return collection;
            }
            let mut doc_weights: Vec<(DocId, Weight)> = Vec::with_capacity(doc_count as usize);
            for _ in 0..doc_count {
                let doc_id = read_u32(data, offset);
                offset += U32_BYTES;
                let weight = read_u16(data, offset);
                offset += U16_BYTES;
                doc_weights.push((doc_id, weight));
            }
            // Sort by doc id for binary-search lookup; also normalises older
            // files whose pairs were written in hash-iteration order.
            doc_weights.sort_unstable_by_key(|pair| pair.0);

            let entry = &mut collection.concept_entries[concept_id];
            entry.doc_count = doc_count;
            entry.compressed_docs = compressed_docs;
            entry.doc_weights = doc_weights;
        }

        collection.finalized = true;
        collection
    }
}

/// Little-endian `u32` writer matching the C++ `WriteU32` lambda.
fn push_u32(out: &mut Vec<u8>, value: u32) {
    out.extend_from_slice(&value.to_le_bytes());
}

/// Little-endian `u16` writer matching the C++ `WriteU16` lambda.
fn push_u16(out: &mut Vec<u8>, value: u16) {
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

/// Little-endian `u16` reader. The caller guarantees two bytes are present.
fn read_u16(data: &[u8], offset: usize) -> u16 {
    u16::from_le_bytes([data[offset], data[offset + 1]])
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::bitio::decompress_sorted_ids;

    /// Builds a small collection: three documents over four concepts.
    fn build() -> Collection {
        let mut collection = Collection::new();

        // doc 1: concepts 0 x3, 1 x1
        collection.begin_document(1);
        for _ in 0..3 {
            collection.record_concept(0);
        }
        collection.record_concept(1);
        collection.end_document();

        // doc 4: concepts 1 x2, 2 x1
        collection.begin_document(4);
        collection.record_concept(1);
        collection.record_concept(1);
        collection.record_concept(2);
        collection.end_document();

        // doc 7: concept 0 x1
        collection.begin_document(7);
        collection.record_concept(0);
        collection.end_document();

        collection.finalize(WeightConfig::default());
        collection
    }

    #[test]
    fn finalize_reports_counts() {
        let collection = build();
        assert_eq!(collection.doc_count(), 3);
        assert_eq!(collection.concept_count(), 3);
    }

    #[test]
    fn doc_lists_are_sorted_and_round_trip() {
        let collection = build();
        for concept_id in 0..collection.concept_count() {
            let packed = collection.compressed_doc_list(concept_id);
            let doc_ids = decompress_sorted_ids(packed, 0, collection.doc_count());
            let mut sorted = doc_ids.clone();
            sorted.sort_unstable();
            assert_eq!(doc_ids, sorted);
        }

        let concept_zero =
            decompress_sorted_ids(collection.compressed_doc_list(0), 0, collection.doc_count());
        assert_eq!(concept_zero, vec![1, 7]);
        let concept_one =
            decompress_sorted_ids(collection.compressed_doc_list(1), 0, collection.doc_count());
        assert_eq!(concept_one, vec![1, 4]);
    }

    #[test]
    fn weights_are_within_range_and_lookup_by_doc() {
        let collection = build();
        let weight = collection.doc_weight(0, 1);
        assert!(weight > 0);
        assert_eq!(collection.doc_weight(0, 4), 0);
        assert_eq!(collection.doc_weight(99, 1), 0);
    }

    #[test]
    fn serialize_deserialize_round_trips() {
        let collection = build();
        let bytes = collection.serialize();
        let restored = Collection::deserialize(&bytes);

        assert_eq!(restored.doc_count(), collection.doc_count());
        assert_eq!(restored.concept_count(), collection.concept_count());
        assert_eq!(restored.serialize(), bytes);

        for concept_id in 0..collection.concept_count() {
            assert_eq!(
                restored.compressed_doc_list(concept_id),
                collection.compressed_doc_list(concept_id)
            );
            for doc_id in 0..8 {
                assert_eq!(
                    restored.doc_weight(concept_id, doc_id),
                    collection.doc_weight(concept_id, doc_id)
                );
            }
        }
    }

    #[test]
    fn empty_collection_round_trips() {
        let mut collection = Collection::new();
        collection.finalize(WeightConfig::default());

        assert_eq!(collection.doc_count(), 0);
        // The C++ `m_concept_count = m_max_concept_id + 1` always yields one.
        assert_eq!(collection.concept_count(), 1);

        let bytes = collection.serialize();
        assert_eq!(bytes.len(), 16);
        let restored = Collection::deserialize(&bytes);
        assert_eq!(restored.doc_count(), 0);
        assert_eq!(restored.concept_count(), 1);
    }

    #[test]
    fn corrupt_concept_count_is_rejected() {
        // doc_count = 1, concept_count = 1_000_000 with only 8 payload bytes.
        let mut bytes = Vec::new();
        push_u32(&mut bytes, 1);
        push_u32(&mut bytes, 1_000_000);
        bytes.extend_from_slice(&[0; 8]);

        let collection = Collection::deserialize(&bytes);
        assert!(!collection.finalized);
        assert_eq!(collection.doc_count(), 1);
        assert!(collection.concept_entries.is_empty());
    }

    #[test]
    fn truncated_entry_returns_partial_collection() {
        // One concept whose entry claims two weight pairs but supplies one.
        let mut bytes = Vec::new();
        push_u32(&mut bytes, 1); // doc_count
        push_u32(&mut bytes, 1); // concept_count
        push_u32(&mut bytes, 2); // entry doc_count
        push_u32(&mut bytes, 0); // packed_size
        bytes.extend_from_slice(&[0; 6]); // only one weight pair present

        let collection = Collection::deserialize(&bytes);
        assert!(!collection.finalized);
    }

    #[test]
    fn header_layout_is_two_u32s() {
        let collection = build();
        let bytes = collection.serialize();
        assert_eq!(read_u32(&bytes, 0), collection.doc_count());
        assert_eq!(read_u32(&bytes, 4), collection.concept_count());
    }
}
