//! Query evaluation over a finalized [`Collection`].
//!
//! This is a port of `query.cpp:21-214`. [`Query::execute`] reproduces the five
//! phases in order:
//!
//! 1. intersect the compressed doc lists of every required term (AND),
//! 2. subtract every prohibited term's docs (NOT),
//! 3. accumulate `weight / WT_ONE * boost` per candidate document,
//! 4. sort by descending score,
//! 5. trim to `max_results`.
//!
//! Two deliberate differences from the C++ implementation, both required by the
//! Rust port:
//!
//! - the final sort breaks score ties on ascending `doc_id`, whereas the C++
//!   `std::ranges::sort` comparator (`lhs.score > rhs.score`) leaves equal
//!   scores in an unspecified order. Deterministic output is required for the
//!   differential harness, and the score multiset is unchanged.
//! - the C++ `Execute` takes a `const Dictionary&` it never reads; that
//!   parameter is omitted here.
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

use std::cmp::Ordering;
use std::collections::{HashMap, HashSet};

use crate::bitio::decompress_sorted_ids;
use crate::collection::Collection;
use crate::types::{ConceptId, DocId, WT_ONE};

/// Default result cap, matching the `max_results = 100` default in `query.h:31`.
pub const MAX_RESULTS: u32 = 100;

/// One scored document. `title` is empty until the facade fills it in.
#[derive(Debug, Clone, PartialEq)]
pub struct QueryResult {
    /// Document identifier supplied at indexing time.
    pub doc_id: DocId,
    /// Relevance score (higher is better).
    pub score: f32,
    /// Document title; populated by the facade, empty inside [`Query`].
    pub title: String,
}

/// One weighted concept term.
#[derive(Debug, Clone, Copy)]
struct TermEntry {
    concept_id: ConceptId,
    boost: f32,
}

/// A group of concepts that share OR semantics and one boost.
#[derive(Debug, Clone)]
struct PrefixGroup {
    concepts: Vec<ConceptId>,
    boost: f32,
}

/// Accumulates terms and evaluates them against a [`Collection`].
///
/// Boosts are fixed at `1.0`, which is the C++ default and the only value the
/// `ftsrch` facade ever passes.
#[derive(Debug, Default)]
pub struct Query {
    terms: Vec<TermEntry>,
    required_terms: Vec<TermEntry>,
    prohibited_concepts: Vec<ConceptId>,
    prefix_groups: Vec<PrefixGroup>,
}

impl Query {
    /// Creates an empty query.
    pub fn new() -> Self {
        Self::default()
    }

    /// Adds an optional (OR) term.
    pub fn add_term(&mut self, concept_id: ConceptId) {
        self.terms.push(TermEntry {
            concept_id,
            boost: 1.0,
        });
    }

    /// Adds a group of concepts matched with OR semantics.
    ///
    /// An empty group is ignored, exactly as in `query.cpp:26-31`.
    pub fn add_prefix_terms(&mut self, concepts: &[ConceptId]) {
        if concepts.is_empty() {
            return;
        }
        self.prefix_groups.push(PrefixGroup {
            concepts: concepts.to_vec(),
            boost: 1.0,
        });
    }

    /// Adds a required (AND) term.
    pub fn add_required_term(&mut self, concept_id: ConceptId) {
        self.required_terms.push(TermEntry {
            concept_id,
            boost: 1.0,
        });
    }

    /// Adds a prohibited (NOT) concept.
    pub fn add_prohibited_term(&mut self, concept_id: ConceptId) {
        self.prohibited_concepts.push(concept_id);
    }

    /// Evaluates the query, returning at most `max_results` scored documents.
    pub fn execute(&self, collection: &Collection, max_results: u32) -> Vec<QueryResult> {
        let doc_count = collection.doc_count();

        // Phase A+B: collect the required doc sets and intersect them.
        let mut candidate_set: HashSet<DocId> = HashSet::new();
        let has_required = !self.required_terms.is_empty();

        if has_required {
            let mut is_first = true;
            for term in &self.required_terms {
                let packed = collection.compressed_doc_list(term.concept_id);
                if packed.is_empty() {
                    // Required term has no matching docs - intersection is empty.
                    return Vec::new();
                }

                let doc_ids = decompress_sorted_ids(packed, 0, doc_count);

                if is_first {
                    candidate_set.extend(doc_ids.iter().copied());
                    is_first = false;
                } else {
                    candidate_set.retain(|doc_id| doc_ids.binary_search(doc_id).is_ok());
                    if candidate_set.is_empty() {
                        return Vec::new();
                    }
                }
            }
        }

        // Phase C: collect prohibited docs for subtraction.
        let mut prohibited_set: HashSet<DocId> = HashSet::new();
        let has_prohibited = !self.prohibited_concepts.is_empty();

        if has_prohibited {
            for concept_id in &self.prohibited_concepts {
                let packed = collection.compressed_doc_list(*concept_id);
                if packed.is_empty() {
                    continue;
                }

                let doc_ids = decompress_sorted_ids(packed, 0, doc_count);
                for doc_id in doc_ids {
                    prohibited_set.insert(doc_id);
                    if has_required {
                        candidate_set.remove(&doc_id);
                    }
                }
            }
        }

        // Phase D: score only the candidates.
        let mut doc_scores: HashMap<DocId, f32> = HashMap::new();
        let weight_scale = f32::from(WT_ONE);

        let mut accumulate_concept = |concept_id: ConceptId, boost: f32| {
            let packed_doc_list = collection.compressed_doc_list(concept_id);
            if packed_doc_list.is_empty() {
                return;
            }

            let doc_ids = decompress_sorted_ids(packed_doc_list, 0, doc_count);
            for doc_id in doc_ids {
                if has_required && !candidate_set.contains(&doc_id) {
                    continue;
                }
                if has_prohibited && prohibited_set.contains(&doc_id) {
                    continue;
                }

                let doc_weight = collection.doc_weight(concept_id, doc_id);
                let score = (f32::from(doc_weight) / weight_scale) * boost;
                *doc_scores.entry(doc_id).or_insert(0.0) += score;
            }
        };

        // Optional / OR terms.
        for term in &self.terms {
            accumulate_concept(term.concept_id, term.boost);
        }

        // Required terms are scored too, so they influence ranking.
        for term in &self.required_terms {
            accumulate_concept(term.concept_id, term.boost);
        }

        // Prefix groups use OR semantics: any matching concept contributes.
        for group in &self.prefix_groups {
            for concept_id in &group.concepts {
                accumulate_concept(*concept_id, group.boost);
            }
        }

        // Phase E: sort by descending score, then ascending doc id.
        let mut results: Vec<QueryResult> = doc_scores
            .into_iter()
            .map(|(doc_id, score)| QueryResult {
                doc_id,
                score,
                title: String::new(),
            })
            .collect();

        results.sort_by(|left, right| {
            right
                .score
                .partial_cmp(&left.score)
                .unwrap_or(Ordering::Equal)
                .then_with(|| left.doc_id.cmp(&right.doc_id))
        });

        if results.len() > max_results as usize {
            results.truncate(max_results as usize);
        }

        results
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::collection::WeightConfig;

    /// Builds a three-document collection over three concepts:
    /// doc 1 = concept 0 (three times) + concept 1, doc 4 = concept 1 + concept 2,
    /// doc 7 = concept 0.
    fn build_collection() -> Collection {
        let mut collection = Collection::new();

        collection.begin_document(1);
        for _ in 0..3 {
            collection.record_concept(0);
        }
        collection.record_concept(1);
        collection.end_document();

        collection.begin_document(4);
        collection.record_concept(1);
        collection.record_concept(2);
        collection.end_document();

        collection.begin_document(7);
        collection.record_concept(0);
        collection.end_document();

        collection.finalize(WeightConfig::default());
        collection
    }

    #[test]
    fn single_optional_term_returns_every_matching_doc() {
        let collection = build_collection();
        let mut query = Query::new();
        query.add_term(0);

        let results = query.execute(&collection, MAX_RESULTS);
        let doc_ids: Vec<DocId> = results.iter().map(|result| result.doc_id).collect();
        assert_eq!(doc_ids.len(), 2);
        assert!(doc_ids.contains(&1));
        assert!(doc_ids.contains(&7));
    }

    #[test]
    fn required_terms_intersect() {
        let collection = build_collection();
        let mut query = Query::new();
        query.add_required_term(0);
        query.add_required_term(1);

        let results = query.execute(&collection, MAX_RESULTS);
        assert_eq!(results.len(), 1);
        assert_eq!(results[0].doc_id, 1);
    }

    #[test]
    fn prohibited_terms_are_subtracted() {
        let collection = build_collection();
        let mut query = Query::new();
        query.add_term(0);
        query.add_prohibited_term(1);

        let results = query.execute(&collection, MAX_RESULTS);
        assert_eq!(results.len(), 1);
        assert_eq!(results[0].doc_id, 7);
    }

    #[test]
    fn results_are_sorted_by_descending_score_then_doc_id() {
        let collection = build_collection();
        let mut query = Query::new();
        query.add_term(0);
        query.add_term(1);

        let results = query.execute(&collection, MAX_RESULTS);
        for pair in results.windows(2) {
            let [left, right] = pair else { unreachable!() };
            assert!(
                left.score > right.score
                    || (left.score == right.score && left.doc_id < right.doc_id)
            );
        }
    }

    #[test]
    fn max_results_trims_the_tail() {
        let collection = build_collection();
        let mut query = Query::new();
        query.add_term(0);
        query.add_term(1);

        let results = query.execute(&collection, 1);
        assert_eq!(results.len(), 1);
    }

    #[test]
    fn empty_query_returns_no_results() {
        let collection = build_collection();
        let query = Query::new();
        assert!(query.execute(&collection, MAX_RESULTS).is_empty());
    }

    #[test]
    fn empty_prefix_group_is_ignored() {
        let collection = build_collection();
        let mut query = Query::new();
        query.add_prefix_terms(&[]);
        assert!(query.execute(&collection, MAX_RESULTS).is_empty());
    }
}
