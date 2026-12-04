//! `ftsrch_core` — Rust provider for the full-text search data layer that the
//! C++ `ftsrch` library exposes through `ftsrch_abi.h`.
//!
//! The data layer (bit I/O, tokenizer, dictionary, phrase table, collection and
//! the `.kfts` index-file container) is joined by the query engine (`query`),
//! the `Index` facade (`index`) and the C ABI surface (`capi`) that the C++
//! bridge in `src/helptext/data/ftsrch/ftsrch_rust_bridge.cpp` calls through
//! `ftsrch_abi.h`.
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

pub mod bitio;
pub mod capi;
pub mod collection;
pub mod dictionary;
pub mod index;
pub mod index_file;
pub mod phrase_table;
pub mod query;
pub mod tokenizer;
pub mod types;

#[cfg(test)]
mod tests {
    /// Trivial smoke test: the crate links and a plan-defined constant is
    /// reachable. The substantive tests live beside each module.
    #[test]
    fn crate_skeleton_is_wired_up() {
        assert_eq!(crate::types::KFTS_VERSION, 1);
        assert!(!env!("CARGO_PKG_NAME").is_empty());
    }
}
