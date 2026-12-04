//! Shared identifiers, error codes and on-disk constants for the `ftsrch` data
//! layer.
//!
//! This module mirrors `src/helptext/data/ftsrch/types.h` field for field. The
//! [`Error`] ordinals are a hard contract with the C++ bridge: the values in
//! `ftsrch_abi.h` and the Phase 5 C ABI depend on them, so they must never be
//! reordered or renumbered.

/// Error codes carried across the data layer.
///
/// The variant names deliberately mirror `types.h:19-27` so the port can be
/// audited line by line against the C++ source; the numeric values are the hard
/// contract (`none = 0`, `invalid_argument = 1`, `io_error = 2`,
/// `corrupt_index = 3`, `index_not_finalized = 4`, `index_already_finalized = 5`).
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
#[repr(u8)]
#[allow(non_camel_case_types)]
pub enum Error {
    /// No error.
    #[default]
    none = 0,
    /// A caller supplied an argument the data layer cannot accept.
    invalid_argument = 1,
    /// A file or stream operation failed.
    io_error = 2,
    /// The on-disk index failed a structural validation check.
    corrupt_index = 3,
    /// A search was attempted on an index that was never finalized.
    index_not_finalized = 4,
    /// A build operation was attempted after the index was finalized.
    index_already_finalized = 5,
}

/// Identifier for a dictionary concept (one per distinct stem).
pub type ConceptId = u32;

/// Identifier for a source document.
pub type DocId = u32;

/// Fixed-point weight for a (concept, document) pair.
pub type Weight = u16;

/// Weight value representing exactly `1.0` after fixed-point conversion.
pub const WT_ONE: Weight = 0xFFFF;

/// Maximum accepted word length in bytes.
pub const MAX_WORD_LEN: u32 = 128;

/// Concept id reserved to tag a word as a stop word.
pub const STOP_WORD: ConceptId = u32::MAX;

/// Four-byte signature at the start of every `.kfts` file.
pub const KFTS_SIGNATURE: [u8; 4] = *b"KFTS";

/// On-disk index format version.
pub const KFTS_VERSION: u32 = 1;
