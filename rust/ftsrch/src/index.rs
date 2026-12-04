//! The `Index` facade: index construction, persistence and query entry points.
//!
//! This is a port of `ftsrch.cpp:33-454`. The public surface mirrors
//! `ftsrch.h` one call at a time:
//!
//! - build: [`Index::new`], [`Index::add_document`], [`Index::save`],
//! - load: [`Index::open_path`], [`Index::open_bytes`],
//! - query: [`Index::search`], [`Index::search_incremental`].
//!
//! `Search` and `SearchIncremental` both interpose an operator state machine
//! between tokenization and dictionary lookup, so the literal words `AND`,
//! `NOT` and `OR` (uppercase, whole token) are operators and are never looked
//! up in the dictionary. See [`Index::search`] for the exact rules, including
//! the duplicate-concept suppression and the last-token prefix rule.
//!
//! As in the C++, a loaded index has no stemmer: [`Dictionary::deserialize`]
//! produces a dictionary with identity stemming, which is what the C++
//! `Dictionary::Deserialize` does too.
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

use std::cell::RefCell;
use std::collections::{HashMap, HashSet};
use std::path::Path;

use crate::collection::{Collection, WeightConfig};
use crate::dictionary::{Dictionary, StemmerFn};
use crate::index_file::{IndexFile, IndexMeta};
use crate::phrase_table::PhraseTable;
use crate::query::{MAX_RESULTS, Query, QueryResult};
use crate::tokenizer::{TokenType, tokenize};
use crate::types::{ConceptId, DocId, Error, STOP_WORD};

/// Whether an index is still accepting documents or has been finalized.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum IndexState {
    /// Documents may still be added.
    Building,
    /// Finalized: searchable, no further documents may be added.
    Finalized,
}

/// Lazily-built title cache, mirroring the C++ `mutable` members
/// `title_lookup` / `title_lookup_valid`.
type TitleCache = RefCell<Option<HashMap<DocId, String>>>;

/// A searchable full-text index.
///
/// `Debug` is not derived because [`Dictionary`] holds a stemmer closure.
pub struct Index {
    /// Current lifecycle state.
    pub state: IndexState,
    /// Word-to-concept dictionary.
    pub dictionary: Dictionary,
    /// Inverted index of concept weights.
    pub collection: Collection,
    /// Token frequency table.
    pub phrase_table: PhraseTable,
    /// Index metadata written into the `meta` section.
    pub meta: IndexMeta,
    /// Weighting configuration used when the collection is finalized.
    pub weight_config: WeightConfig,
    /// `(doc_id, title)` pairs in insertion order.
    pub titles: Vec<(DocId, String)>,
    title_lookup: TitleCache,
}

impl Index {
    /// Creates an empty index ready for document insertion.
    pub fn new(stemmer: Option<StemmerFn>) -> Self {
        Self {
            state: IndexState::Building,
            dictionary: Dictionary::new(stemmer),
            collection: Collection::new(),
            phrase_table: PhraseTable::new(),
            meta: IndexMeta::default(),
            weight_config: WeightConfig::default(),
            titles: Vec::new(),
            title_lookup: RefCell::new(None),
        }
    }

    /// Indexes one document: title words, then body words, then phrase-table
    /// statistics, then the stored title.
    ///
    /// Returns [`Error::index_already_finalized`] once the index is finalized,
    /// exactly as `ftsrch.cpp:71-74` does.
    pub fn add_document(&mut self, doc_id: DocId, title: &str, text: &str) -> Result<(), Error> {
        if self.state != IndexState::Building {
            return Err(Error::index_already_finalized);
        }

        self.collection.begin_document(doc_id);

        // Title words first, then body words — the order affects term
        // frequencies, so it must match `ftsrch.cpp:79-108`.
        for source_text in [title, text] {
            for token in tokenize(source_text) {
                if token.ty != TokenType::Word {
                    continue;
                }

                let concept_id = self.dictionary.add_word(token.text);
                if concept_id != STOP_WORD {
                    self.collection.record_concept(concept_id);
                }
            }
        }

        self.collection.end_document();

        self.phrase_table.scan(title);
        self.phrase_table.scan(text);

        self.titles.push((doc_id, title.to_string()));
        *self.title_lookup.borrow_mut() = None;

        Ok(())
    }

    /// Finalizes (if needed) and writes the index to `path`.
    ///
    /// On success the index becomes finalized and rejects further documents.
    pub fn save(&mut self, path: &Path) -> Result<(), Error> {
        if self.state == IndexState::Building {
            self.dictionary.finalize();
            self.collection.finalize(self.weight_config);
            self.phrase_table.build();
        }

        IndexFile::save(
            path,
            &self.meta,
            &self.dictionary,
            &self.collection,
            &self.phrase_table,
            &self.titles,
        )?;

        self.state = IndexState::Finalized;
        Ok(())
    }

    /// Loads a finalized index from a `.kfts` file.
    pub fn open_path(path: &Path) -> Result<Self, Error> {
        let index_file = IndexFile::open(path)?;
        Ok(Self::from_index_file(index_file))
    }

    /// Loads a finalized index from an in-memory `.kfts` image.
    pub fn open_bytes(data: &[u8]) -> Result<Self, Error> {
        let index_file = IndexFile::open_bytes(data)?;
        Ok(Self::from_index_file(index_file))
    }

    /// Consumes a parsed [`IndexFile`] into a finalized [`Index`].
    fn from_index_file(index_file: IndexFile) -> Self {
        let (meta, dictionary, collection, phrase_table, titles) = index_file.into_parts();
        Self {
            state: IndexState::Finalized,
            dictionary,
            collection,
            phrase_table,
            titles,
            meta,
            weight_config: WeightConfig::default(),
            title_lookup: RefCell::new(None),
        }
    }

    /// Returns the stored title for `doc_id`, or an empty string.
    ///
    /// The lookup map is rebuilt on first use after a document is added, which
    /// is the C++ `FindTitle` behaviour (`ftsrch.cpp:180-197`).
    fn find_title(&self, doc_id: DocId) -> String {
        let mut cache = self.title_lookup.borrow_mut();
        if cache.is_none() {
            let mut lookup: HashMap<DocId, String> = HashMap::with_capacity(self.titles.len());
            for (stored_doc_id, stored_title) in &self.titles {
                lookup.insert(*stored_doc_id, stored_title.clone());
            }
            *cache = Some(lookup);
        }

        match cache.as_ref() {
            Some(lookup) => lookup.get(&doc_id).cloned().unwrap_or_default(),
            None => String::new(),
        }
    }

    /// Runs a full-text search: `AND` terms are required, `NOT` terms are
    /// prohibited and everything else is optional (`OR`).
    ///
    /// Returns [`Error::index_not_finalized`] if the index is still building.
    pub fn search(&self, query: &str) -> Result<Vec<QueryResult>, Error> {
        if self.state != IndexState::Finalized {
            return Err(Error::index_not_finalized);
        }

        let tokens = tokenize(query);
        let mut parsed_query = Query::new();
        let mut seen_concepts: HashSet<ConceptId> = HashSet::new();
        let mut op_state = OpState::Optional;

        for token in &tokens {
            if token.ty != TokenType::Word {
                continue;
            }

            // Operator keywords are full-word and uppercase only.
            match token.text {
                "AND" => {
                    op_state = OpState::Required;
                    continue;
                }
                "NOT" => {
                    op_state = OpState::Prohibited;
                    continue;
                }
                "OR" => {
                    // OR is the default — never a term.
                    op_state = OpState::Optional;
                    continue;
                }
                _ => {}
            }

            if let Some(concept_id) = self.dictionary.lookup(token.text)
                && concept_id != STOP_WORD
            {
                // A repeated concept is dropped, and the operator state is
                // reset anyway (`ftsrch.cpp:259-263`).
                if !seen_concepts.insert(concept_id) {
                    op_state = OpState::Optional;
                    continue;
                }

                match op_state {
                    OpState::Required => parsed_query.add_required_term(concept_id),
                    OpState::Prohibited => parsed_query.add_prohibited_term(concept_id),
                    OpState::Optional => parsed_query.add_term(concept_id),
                }
                op_state = OpState::Optional;
            }
        }

        let raw_results = parsed_query.execute(&self.collection, MAX_RESULTS);
        Ok(self.attach_titles(raw_results))
    }

    /// As-you-type search: every token except the last matches exactly, the
    /// last token is a prefix.
    pub fn search_incremental(&self, partial_query: &str) -> Result<Vec<QueryResult>, Error> {
        if self.state != IndexState::Finalized {
            return Err(Error::index_not_finalized);
        }

        let tokens = tokenize(partial_query);

        // First pass: filter to word tokens and record the operator state that
        // applies to each content token.
        let mut content_tokens: Vec<ContentToken<'_>> = Vec::new();
        let mut op_state = OpState::Optional;

        for token in &tokens {
            if token.ty != TokenType::Word {
                continue;
            }

            match token.text {
                "AND" => {
                    op_state = OpState::Required;
                    continue;
                }
                "NOT" => {
                    op_state = OpState::Prohibited;
                    continue;
                }
                "OR" => {
                    op_state = OpState::Optional;
                    continue;
                }
                _ => {}
            }

            content_tokens.push(ContentToken {
                text: token.text,
                is_required: op_state == OpState::Required,
                is_prohibited: op_state == OpState::Prohibited,
            });
            op_state = OpState::Optional;
        }

        if content_tokens.is_empty() {
            return Ok(Vec::new());
        }

        let mut parsed_query = Query::new();
        let mut seen_concepts: HashSet<ConceptId> = HashSet::new();

        // Every content token except the last matches exactly.
        let last_index = content_tokens.len() - 1;
        for content_token in &content_tokens[..last_index] {
            let Some(concept_id) = self.dictionary.lookup(content_token.text) else {
                continue;
            };
            if concept_id == STOP_WORD {
                continue;
            }
            if !seen_concepts.insert(concept_id) {
                continue;
            }

            if content_token.is_required {
                parsed_query.add_required_term(concept_id);
            } else if content_token.is_prohibited {
                parsed_query.add_prohibited_term(concept_id);
            } else {
                parsed_query.add_term(concept_id);
            }
        }

        // The last content token is treated as a prefix.
        let last_token = &content_tokens[last_index];
        let prefix_concepts = self.dictionary.prefix_match(last_token.text);
        if !prefix_concepts.is_empty() {
            if last_token.is_required {
                for concept_id in prefix_concepts {
                    if seen_concepts.insert(concept_id) {
                        parsed_query.add_required_term(concept_id);
                    }
                }
            } else if last_token.is_prohibited {
                for concept_id in prefix_concepts {
                    if seen_concepts.insert(concept_id) {
                        parsed_query.add_prohibited_term(concept_id);
                    }
                }
            } else {
                let filtered_prefix_concepts: Vec<ConceptId> = prefix_concepts
                    .into_iter()
                    .filter(|concept_id| seen_concepts.insert(*concept_id))
                    .collect();
                parsed_query.add_prefix_terms(&filtered_prefix_concepts);
            }
        }

        let raw_results = parsed_query.execute(&self.collection, MAX_RESULTS);
        Ok(self.attach_titles(raw_results))
    }

    /// Copies each result's stored title into its [`QueryResult`].
    fn attach_titles(&self, raw_results: Vec<QueryResult>) -> Vec<QueryResult> {
        raw_results
            .into_iter()
            .map(|raw_result| QueryResult {
                doc_id: raw_result.doc_id,
                score: raw_result.score,
                title: self.find_title(raw_result.doc_id),
            })
            .collect()
    }
}

/// Operator state carried between tokens.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum OpState {
    Optional,
    Required,
    Prohibited,
}

/// One content token of an incremental query, with its operator flags.
struct ContentToken<'a> {
    text: &'a str,
    is_required: bool,
    is_prohibited: bool,
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Builds and saves a three-document index, then reloads it from the file.
    fn build_and_reload() -> Index {
        let mut index = Index::new(None);
        index
            .add_document(
                1,
                "Rust ports",
                "The quick brown fox jumps over the lazy dog",
            )
            .expect("add document 1");
        index
            .add_document(4, "C++ bridge", "The quick brown fox runs fast")
            .expect("add document 4");
        index
            .add_document(7, "Unrelated", "Nothing to see here")
            .expect("add document 7");

        let path = std::env::temp_dir().join(format!(
            "ftsrch_facade_test_{}_{}.kfts",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .map(|duration| duration.as_nanos())
                .unwrap_or(0)
        ));
        index.save(&path).expect("save");
        let reloaded = Index::open_path(&path).expect("open");
        let _ = std::fs::remove_file(&path);
        reloaded
    }

    #[test]
    fn save_then_open_preserves_titles_and_search() {
        let index = build_and_reload();
        assert_eq!(index.state, IndexState::Finalized);

        let results = index.search("quick").expect("search");
        assert_eq!(results.len(), 2);
        for result in &results {
            assert!(
                !result.title.is_empty(),
                "titles must survive the round trip"
            );
        }
    }

    #[test]
    fn search_before_finalize_is_rejected() {
        let index = Index::new(None);
        assert_eq!(index.search("anything"), Err(Error::index_not_finalized));
    }

    #[test]
    fn add_document_after_save_is_rejected() {
        let mut index = Index::new(None);
        index.add_document(1, "Title", "body text").expect("add");
        let path = std::env::temp_dir().join(format!(
            "ftsrch_facade_finalize_test_{}.kfts",
            std::process::id()
        ));
        index.save(&path).expect("save");
        let _ = std::fs::remove_file(&path);

        assert_eq!(
            index.add_document(2, "Another", "more text"),
            Err(Error::index_already_finalized)
        );
    }

    #[test]
    fn search_honours_and_not_and_or() {
        let index = build_and_reload();

        let both = index.search("quick AND fox").expect("and search");
        assert_eq!(both.len(), 2);

        let excluded = index.search("quick NOT runs").expect("not search");
        assert_eq!(excluded.len(), 1);

        let either = index.search("brown OR unrelated").expect("or search");
        assert_eq!(either.len(), 3);
    }

    #[test]
    fn search_incremental_matches_the_last_token_as_prefix() {
        let index = build_and_reload();

        // "qu" is a prefix of "quick"; both quick-bearing documents match.
        let prefix_results = index.search_incremental("qu").expect("prefix search");
        assert_eq!(prefix_results.len(), 2);

        // Exact token followed by a prefix.
        let mixed = index.search_incremental("quick bro").expect("mixed search");
        assert_eq!(mixed.len(), 2);

        // No token at all yields no results rather than an error.
        assert!(index.search_incremental("").expect("empty").is_empty());
    }

    #[test]
    fn search_incremental_requires_finalized_index() {
        let index = Index::new(None);
        assert_eq!(
            index.search_incremental("qu"),
            Err(Error::index_not_finalized)
        );
    }

    #[test]
    fn open_bytes_matches_open_path() {
        let mut index = Index::new(None);
        index
            .add_document(3, "Bytes", "loading from memory")
            .expect("add");
        let path = std::env::temp_dir().join(format!(
            "ftsrch_facade_bytes_test_{}.kfts",
            std::process::id()
        ));
        index.save(&path).expect("save");
        let bytes = std::fs::read(&path).expect("read back");
        let _ = std::fs::remove_file(&path);

        let from_bytes = Index::open_bytes(&bytes).expect("open bytes");
        let results = from_bytes.search("memory").expect("search");
        assert_eq!(results.len(), 1);
        assert_eq!(results[0].title, "Bytes");
    }
}
