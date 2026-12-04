//! `.kfts` index-file container: a fixed 32-byte header, the five section
//! payloads, and a trailing directory table of 20-byte entries.
//!
//! The layout is a hard compatibility contract with the C++ `IndexFile` in
//! `index_file.cpp` and with the shipped `build/docs/data/search_index.kfts`:
//!
//! ```text
//! offset  size  field
//!      0     4  signature "KFTS"
//!      4     4  version (u32, KFTS_VERSION = 1)
//!      8     4  flags (u32, always 0)
//!     12     4  section_count (u32, always 5)
//!     16     8  directory_offset (u64, patched after the sections)
//!     24     8  reserved (u64, always 0)
//!     32   ...  section payloads in tag order: meta, dictionary,
//!               collection, phrase_table, titles
//!  dir     20N  directory entries: tag (u32), offset (u64), size (u64)
//! ```
//!
//! Every corruption check in `index_file.cpp:260-328` is reproduced and returns
//! [`Error::corrupt_index`]; a failed path or stream operation returns
//! [`Error::io_error`].
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

use std::fs;
use std::path::Path;

use crate::collection::Collection;
use crate::dictionary::Dictionary;
use crate::phrase_table::PhraseTable;
use crate::types::{DocId, Error, KFTS_SIGNATURE, KFTS_VERSION};

/// Header size in bytes.
pub const HEADER_SIZE: usize = 32;
/// Directory entry size in bytes.
pub const DIR_ENTRY_SIZE: usize = 20;

/// Index metadata stored in the `meta` section.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct IndexMeta {
    /// Human-readable source name (for example the corpus directory name).
    pub source_name: String,
    /// Seconds since the Unix epoch; the writer stores whatever it is given.
    pub timestamp: u64,
}

/// Section tags, whose numeric values are part of the on-disk format.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[repr(u32)]
pub enum SectionTag {
    /// Section 1: [`IndexMeta`].
    Meta = 1,
    /// Section 2: [`Dictionary`].
    Dictionary = 2,
    /// Section 3: [`Collection`].
    Collection = 3,
    /// Section 4: [`PhraseTable`].
    PhraseTable = 4,
    /// Section 5: document titles.
    Titles = 5,
}

impl SectionTag {
    /// Maps a raw directory tag back to a [`SectionTag`], or `None`.
    fn from_raw(raw: u32) -> Option<Self> {
        match raw {
            1 => Some(SectionTag::Meta),
            2 => Some(SectionTag::Dictionary),
            3 => Some(SectionTag::Collection),
            4 => Some(SectionTag::PhraseTable),
            5 => Some(SectionTag::Titles),
            _ => None,
        }
    }
}

/// A fully deserialized `.kfts` file.
///
/// `Debug` is not derived because [`Dictionary`] holds a stemmer closure that
/// cannot implement it.
#[derive(Default)]
pub struct IndexFile {
    meta: IndexMeta,
    dictionary: Dictionary,
    collection: Collection,
    phrase_table: PhraseTable,
    titles: Vec<(DocId, String)>,
}

impl IndexFile {
    /// Writes an index file to `file`.
    pub fn save(
        file: &Path,
        meta: &IndexMeta,
        dictionary: &Dictionary,
        collection: &Collection,
        phrase_table: &PhraseTable,
        titles: &[(DocId, String)],
    ) -> Result<(), Error> {
        let mut output: Vec<u8> = Vec::new();

        // Header placeholder (32 bytes).
        output.extend_from_slice(&KFTS_SIGNATURE);
        push_u32(&mut output, KFTS_VERSION);
        push_u32(&mut output, 0); // flags
        push_u32(&mut output, 5); // section_count
        push_u64(&mut output, 0); // directory_offset (patched below)
        push_u64(&mut output, 0); // reserved
        debug_assert_eq!(output.len(), HEADER_SIZE);

        let meta_bytes = serialize_meta(meta);
        let dict_bytes = dictionary.serialize();
        let coll_bytes = collection.serialize();
        let phrase_bytes = phrase_table.serialize();
        let title_bytes = serialize_titles(titles);

        let mut sections: Vec<(SectionTag, u64, u64)> = Vec::with_capacity(5);
        for (tag, data) in [
            (SectionTag::Meta, &meta_bytes),
            (SectionTag::Dictionary, &dict_bytes),
            (SectionTag::Collection, &coll_bytes),
            (SectionTag::PhraseTable, &phrase_bytes),
            (SectionTag::Titles, &title_bytes),
        ] {
            let section_offset = output.len() as u64;
            output.extend_from_slice(data);
            sections.push((tag, section_offset, data.len() as u64));
        }

        // Directory table.
        let dir_offset = output.len() as u64;
        for (tag, offset, size) in &sections {
            push_u32(&mut output, *tag as u32);
            push_u64(&mut output, *offset);
            push_u64(&mut output, *size);
        }

        // Patch directory_offset at byte offset 16.
        output[16..24].copy_from_slice(&dir_offset.to_le_bytes());

        fs::write(file, &output).map_err(|_error| Error::io_error)
    }

    /// Reads and validates an index file from `file`.
    pub fn open(file: &Path) -> Result<Self, Error> {
        let buffer = fs::read(file).map_err(|_error| Error::io_error)?;
        if buffer.len() < HEADER_SIZE {
            return Err(Error::corrupt_index);
        }
        Self::open_bytes(&buffer)
    }

    /// Parses an in-memory `.kfts` image.
    pub fn open_bytes(data: &[u8]) -> Result<Self, Error> {
        let data_size = data.len();
        if data_size < HEADER_SIZE {
            return Err(Error::corrupt_index);
        }

        if data[0..4] != KFTS_SIGNATURE {
            return Err(Error::corrupt_index);
        }
        let version = read_u32(data, 4);
        if version != KFTS_VERSION {
            return Err(Error::corrupt_index);
        }
        let section_count = read_u32(data, 12);
        let dir_offset = read_u64(data, 16);

        // Bounds check the directory table before walking it.
        let dir_end = dir_offset
            .checked_add(u64::from(section_count) * DIR_ENTRY_SIZE as u64)
            .ok_or(Error::corrupt_index)?;
        if dir_end > data_size as u64 {
            return Err(Error::corrupt_index);
        }

        let mut index_file = IndexFile::default();
        let mut dir_position = dir_offset as usize;

        for _ in 0..section_count {
            let raw_tag = read_u32(data, dir_position);
            let offset = read_u64(data, dir_position + 4);
            let size = read_u64(data, dir_position + 12);
            dir_position += DIR_ENTRY_SIZE;

            let section_end = offset.checked_add(size).ok_or(Error::corrupt_index)?;
            if section_end > data_size as u64 {
                return Err(Error::corrupt_index);
            }

            let section = &data[offset as usize..section_end as usize];

            // An unknown tag is skipped, matching the C++ `switch` with no
            // `default` branch.
            match SectionTag::from_raw(raw_tag) {
                Some(SectionTag::Meta) => index_file.meta = deserialize_meta(section),
                Some(SectionTag::Dictionary) => {
                    index_file.dictionary = Dictionary::deserialize(section);
                }
                Some(SectionTag::Collection) => {
                    index_file.collection = Collection::deserialize(section);
                }
                Some(SectionTag::PhraseTable) => {
                    index_file.phrase_table = PhraseTable::deserialize(section);
                }
                Some(SectionTag::Titles) => {
                    index_file.titles = deserialize_titles(section);
                }
                None => {}
            }
        }

        Ok(index_file)
    }

    /// Borrows the dictionary.
    pub fn dictionary(&self) -> &Dictionary {
        &self.dictionary
    }

    /// Borrows the collection.
    pub fn collection(&self) -> &Collection {
        &self.collection
    }

    /// Borrows the phrase table.
    pub fn phrase_table(&self) -> &PhraseTable {
        &self.phrase_table
    }

    /// Borrows the metadata.
    pub fn meta(&self) -> &IndexMeta {
        &self.meta
    }

    /// Returns the title stored for `doc_id`, or an empty string.
    pub fn title(&self, doc_id: DocId) -> &str {
        for (stored_doc_id, title) in &self.titles {
            if *stored_doc_id == doc_id {
                return title;
            }
        }
        ""
    }

    /// Moves the dictionary out.
    pub fn take_dictionary(self) -> Dictionary {
        self.dictionary
    }

    /// Moves the collection out.
    pub fn take_collection(self) -> Collection {
        self.collection
    }

    /// Moves the phrase table out.
    pub fn take_phrase_table(self) -> PhraseTable {
        self.phrase_table
    }

    /// Moves the titles out.
    pub fn take_titles(self) -> Vec<(DocId, String)> {
        self.titles
    }

    /// Moves the metadata out.
    pub fn take_meta(self) -> IndexMeta {
        self.meta
    }

    /// Moves every section out at once.
    ///
    /// The single-section `take_*` methods consume the receiver, so a caller
    /// that needs all five sections must use this method instead of chaining
    /// them.
    pub fn into_parts(
        self,
    ) -> (
        IndexMeta,
        Dictionary,
        Collection,
        PhraseTable,
        Vec<(DocId, String)>,
    ) {
        (
            self.meta,
            self.dictionary,
            self.collection,
            self.phrase_table,
            self.titles,
        )
    }
}

/// Serializes [`IndexMeta`]: `u32 name_length`, name bytes, `u64` timestamp.
fn serialize_meta(meta: &IndexMeta) -> Vec<u8> {
    let mut result: Vec<u8> = Vec::new();
    push_u32(&mut result, meta.source_name.len() as u32);
    result.extend_from_slice(meta.source_name.as_bytes());
    push_u64(&mut result, meta.timestamp);
    result
}

/// Deserializes [`IndexMeta`]; short input yields a default meta.
fn deserialize_meta(data: &[u8]) -> IndexMeta {
    let mut meta = IndexMeta::default();
    if data.len() < 4 {
        return meta;
    }

    let name_length = read_u32(data, 0) as usize;
    if data.len() < 4 + name_length + 8 {
        return meta;
    }

    meta.source_name = String::from_utf8_lossy(&data[4..4 + name_length]).into_owned();
    meta.timestamp = read_u64(data, 4 + name_length);
    meta
}

/// Serializes titles: `u32 title_count`, then per title `u32 doc_id`,
/// `u32 title_length`, title bytes.
fn serialize_titles(titles: &[(DocId, String)]) -> Vec<u8> {
    let mut result: Vec<u8> = Vec::new();
    push_u32(&mut result, titles.len() as u32);
    for (doc_id, title) in titles {
        push_u32(&mut result, *doc_id);
        push_u32(&mut result, title.len() as u32);
        result.extend_from_slice(title.as_bytes());
    }
    result
}

/// Deserializes titles; a truncated buffer returns the entries read so far.
fn deserialize_titles(data: &[u8]) -> Vec<(DocId, String)> {
    let mut titles: Vec<(DocId, String)> = Vec::new();
    if data.len() < 4 {
        return titles;
    }

    let title_count = read_u32(data, 0);
    let mut position = 4;
    titles.reserve(title_count as usize);

    for _ in 0..title_count {
        if position + 8 > data.len() {
            break;
        }
        let doc_id = read_u32(data, position);
        position += 4;
        let title_length = read_u32(data, position) as usize;
        position += 4;
        if position + title_length > data.len() {
            break;
        }
        titles.push((
            doc_id,
            String::from_utf8_lossy(&data[position..position + title_length]).into_owned(),
        ));
        position += title_length;
    }

    titles
}

/// Little-endian `u32` writer.
fn push_u32(out: &mut Vec<u8>, value: u32) {
    out.extend_from_slice(&value.to_le_bytes());
}

/// Little-endian `u64` writer.
fn push_u64(out: &mut Vec<u8>, value: u64) {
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

/// Little-endian `u64` reader. The caller guarantees eight bytes are present.
fn read_u64(data: &[u8], offset: usize) -> u64 {
    u64::from_le_bytes([
        data[offset],
        data[offset + 1],
        data[offset + 2],
        data[offset + 3],
        data[offset + 4],
        data[offset + 5],
        data[offset + 6],
        data[offset + 7],
    ])
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::collection::WeightConfig;

    use std::sync::atomic::{AtomicUsize, Ordering};

    /// Builds a complete, non-trivial index image in memory.
    ///
    /// Every call uses a distinct temporary path because `cargo test` runs test
    /// functions in parallel and two concurrent `save` calls to the same path
    /// race on Windows.
    fn build_image() -> Vec<u8> {
        static NEXT_FIXTURE: AtomicUsize = AtomicUsize::new(0);

        let mut dictionary = Dictionary::new(None);
        dictionary.add_word("alpha");
        dictionary.add_word("beta");
        dictionary.finalize();

        let mut collection = Collection::new();
        collection.begin_document(0);
        collection.record_concept(0);
        collection.record_concept(1);
        collection.end_document();
        collection.finalize(WeightConfig::default());

        let mut phrase_table = PhraseTable::new();
        phrase_table.scan("alpha beta");
        phrase_table.build();

        let meta = IndexMeta {
            source_name: "corpus".to_string(),
            timestamp: 0x0102_0304_0506_0708,
        };
        let titles = vec![(0_u32, "Alpha".to_string())];

        let unique = NEXT_FIXTURE.fetch_add(1, Ordering::Relaxed);
        let dir = std::env::temp_dir();
        let path = dir.join(format!(
            "ftsrch_index_file_test_{}_{unique}.kfts",
            std::process::id()
        ));
        IndexFile::save(
            &path,
            &meta,
            &dictionary,
            &collection,
            &phrase_table,
            &titles,
        )
        .expect("save should succeed");
        let bytes = std::fs::read(&path).expect("read back");
        let _ = std::fs::remove_file(&path);
        bytes
    }

    #[test]
    fn header_fields_match_documented_layout() {
        let bytes = build_image();

        assert_eq!(&bytes[0..4], b"KFTS");
        assert_eq!(read_u32(&bytes, 4), KFTS_VERSION);
        assert_eq!(read_u32(&bytes, 8), 0, "flags must be zero");
        assert_eq!(read_u32(&bytes, 12), 5, "section_count must be 5");
        assert_eq!(read_u64(&bytes, 24), 0, "reserved must be zero");

        let dir_offset = read_u64(&bytes, 16);
        assert!(dir_offset >= HEADER_SIZE as u64);
        assert_eq!(
            dir_offset as usize + 5 * DIR_ENTRY_SIZE,
            bytes.len(),
            "directory must be the trailing 5 * 20 bytes"
        );
    }

    #[test]
    fn directory_entries_point_at_the_five_sections() {
        let bytes = build_image();
        let dir_offset = read_u64(&bytes, 16) as usize;

        let expected_tags = [
            SectionTag::Meta as u32,
            SectionTag::Dictionary as u32,
            SectionTag::Collection as u32,
            SectionTag::PhraseTable as u32,
            SectionTag::Titles as u32,
        ];

        let mut next_offset = HEADER_SIZE as u64;
        for (index, expected_tag) in expected_tags.iter().enumerate() {
            let entry = dir_offset + index * DIR_ENTRY_SIZE;
            let tag = read_u32(&bytes, entry);
            let offset = read_u64(&bytes, entry + 4);
            let size = read_u64(&bytes, entry + 12);

            assert_eq!(tag, *expected_tag, "tag at entry {index}");
            assert_eq!(offset, next_offset, "offset at entry {index}");
            assert!(size > 0, "section {index} must be non-empty");
            next_offset = offset + size;
        }
        assert_eq!(next_offset as usize, dir_offset);
    }

    #[test]
    fn save_then_open_round_trips_every_section() {
        let bytes = build_image();
        let index_file = IndexFile::open_bytes(&bytes).expect("open should succeed");

        assert_eq!(index_file.meta().source_name, "corpus");
        assert_eq!(index_file.meta().timestamp, 0x0102_0304_0506_0708);
        assert_eq!(index_file.title(0), "Alpha");
        assert_eq!(index_file.title(9), "");
        assert_eq!(index_file.collection().doc_count(), 1);
        assert_eq!(index_file.dictionary().num_words(), 2);
    }

    #[test]
    fn open_path_matches_open_bytes() {
        let bytes = build_image();
        let index_file = IndexFile::open_bytes(&bytes).expect("open bytes");
        assert_eq!(index_file.meta().source_name, "corpus");

        let unique = std::sync::atomic::AtomicUsize::new(0).fetch_add(1, Ordering::Relaxed);
        let dir = std::env::temp_dir();
        let path = dir.join(format!(
            "ftsrch_index_open_path_{}_{unique}.kfts",
            std::process::id()
        ));
        std::fs::write(&path, &bytes).expect("write fixture");
        let from_path = IndexFile::open(&path).expect("open path");
        let _ = std::fs::remove_file(&path);

        assert_eq!(from_path.meta(), index_file.meta());
        assert_eq!(from_path.title(0), index_file.title(0));
    }

    /// Extracts the error without requiring `IndexFile: Debug` (which cannot
    /// be derived while `Dictionary` holds a stemmer closure).
    fn expect_error(result: Result<IndexFile, Error>) -> Error {
        match result {
            Ok(_index_file) => panic!("expected Error::corrupt_index"),
            Err(error) => error,
        }
    }

    #[test]
    fn bad_signature_is_corrupt() {
        let mut bytes = build_image();
        bytes[0] = b'X';
        assert_eq!(
            expect_error(IndexFile::open_bytes(&bytes)),
            Error::corrupt_index
        );
    }

    #[test]
    fn bad_version_is_corrupt() {
        let mut bytes = build_image();
        bytes[4..8].copy_from_slice(&2_u32.to_le_bytes());
        assert_eq!(
            expect_error(IndexFile::open_bytes(&bytes)),
            Error::corrupt_index
        );
    }

    #[test]
    fn short_buffer_is_corrupt() {
        assert_eq!(
            expect_error(IndexFile::open_bytes(&[0; HEADER_SIZE - 1])),
            Error::corrupt_index
        );
    }

    #[test]
    fn directory_past_end_is_corrupt() {
        let mut bytes = build_image();
        // Point the directory far beyond the buffer.
        bytes[16..24].copy_from_slice(&u64::MAX.to_le_bytes());
        assert_eq!(
            expect_error(IndexFile::open_bytes(&bytes)),
            Error::corrupt_index
        );
    }

    #[test]
    fn section_past_end_is_corrupt() {
        let mut bytes = build_image();
        let dir_offset = read_u64(&bytes, 16) as usize;
        // Corrupt the size of the first (meta) section.
        bytes[dir_offset + 12..dir_offset + 20].copy_from_slice(&u64::MAX.to_le_bytes());
        assert_eq!(
            expect_error(IndexFile::open_bytes(&bytes)),
            Error::corrupt_index
        );
    }

    #[test]
    fn unknown_tag_is_skipped() {
        let mut bytes = build_image();
        let dir_offset = read_u64(&bytes, 16) as usize;
        // Retag the first section as an unknown tag.
        bytes[dir_offset..dir_offset + 4].copy_from_slice(&99_u32.to_le_bytes());

        let index_file = IndexFile::open_bytes(&bytes).expect("unknown tag must not fail");
        assert_eq!(index_file.meta().source_name, "");
        // Remaining sections still deserialize.
        assert_eq!(index_file.dictionary().num_words(), 2);
    }

    #[test]
    fn meta_serialization_layout() {
        let meta = IndexMeta {
            source_name: "abc".to_string(),
            timestamp: 0x11,
        };
        let bytes = serialize_meta(&meta);
        assert_eq!(read_u32(&bytes, 0), 3);
        assert_eq!(&bytes[4..7], b"abc");
        assert_eq!(read_u64(&bytes, 7), 0x11);
    }
}
