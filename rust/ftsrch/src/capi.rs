//! The `extern "C"` surface declared by `src/helptext/data/ftsrch/ftsrch_abi.h`.
//!
//! Every entry point here is called from the C++ bridge
//! (`ftsrch_rust_bridge.cpp`) and must match that header exactly: a signature
//! mismatch is invisible to the Rust compiler and fails only at link time.
//!
//! Two invariants hold across this module:
//!
//! - a Rust panic must never reach C++. The crate is built with
//!   `panic = "abort"`, and every body additionally runs inside
//!   [`catch_unwind`] so a future profile change cannot introduce unwinding
//!   across the boundary.
//! - ownership crosses the boundary exactly once. Handles are created by
//!   `ftsrch_new`/`ftsrch_open_*` and released by `ftsrch_free`; result arrays
//!   and their titles are released by `ftsrch_free_results`.
//!
//! Licensed under Apache-2.0; see the repository `LICENSE` file.

use std::ffi::{CStr, c_char, c_void};
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::path::Path;
use std::ptr;
use std::sync::Arc;

use crate::dictionary::StemmerFn;
use crate::index::Index;
use crate::query::QueryResult;
use crate::types::Error;

/// Stemmer trampoline type, mirroring `ftsrch_stem_fn`.
///
/// Writes at most `out_cap` bytes to `out` and returns the required length; a
/// return value greater than `out_cap` means the caller must retry with a
/// larger buffer.
pub type FtsrchStemFn = unsafe extern "C" fn(
    ctx: *mut c_void,
    word: *const c_char,
    word_len: usize,
    out: *mut c_char,
    out_cap: usize,
) -> usize;

/// One search hit, mirroring `ftsrch_result`.
///
/// `title` points at a boxed byte slice owned by the result array and stays
/// valid until `ftsrch_free_results` is called.
#[repr(C)]
pub struct FtsrchResult {
    /// Document identifier supplied at indexing time.
    pub doc_id: u32,
    /// Relevance score (higher is better).
    pub score: f32,
    /// NUL-free title bytes; length is `title_len`.
    pub title: *mut c_char,
    /// Length of the title in bytes.
    pub title_len: usize,
}

/// Opaque index handle, mirroring `ftsrch_handle`.
#[repr(C)]
pub struct FtsrchHandle {
    index: Index,
}

/// Upper bound on a stemmed word, used to stop a misbehaving callback from
/// growing the retry buffer without limit.
const MAX_STEM_LEN: usize = 1 << 16;

/// Maximum number of callback retries before falling back to the input word.
const MAX_STEM_ATTEMPTS: u32 = 4;

/// The C++ stemmer plus its opaque context.
///
/// The raw pointer is only ever dereferenced by the C++ trampoline on the
/// calling thread, so marking the wrapper `Send`/`Sync` is sound: the handle
/// never crosses threads.
struct StemContext {
    callback: FtsrchStemFn,
    ctx: *mut c_void,
}

// SAFETY: see the type-level comment; the callback and context are owned by the
// C++ Index and used only from the thread that drives the index.
unsafe impl Send for StemContext {}
unsafe impl Sync for StemContext {}

/// Wraps the C callback in the closure type the dictionary expects.
fn build_stemmer(callback: FtsrchStemFn, ctx: *mut c_void) -> StemmerFn {
    let context = Arc::new(StemContext { callback, ctx });
    Arc::new(move |word: &str| call_stem_callback(&context, word))
}

/// Calls the C stemmer, growing the output buffer until it fits.
fn call_stem_callback(context: &StemContext, word: &str) -> String {
    let mut buffer: Vec<u8> = vec![0_u8; word.len().max(32) + 1];
    let mut attempts: u32 = 0;

    loop {
        let required = unsafe {
            (context.callback)(
                context.ctx,
                word.as_ptr().cast::<c_char>(),
                word.len(),
                buffer.as_mut_ptr().cast::<c_char>(),
                buffer.len(),
            )
        };

        if required <= buffer.len() {
            buffer.truncate(required);
            return String::from_utf8_lossy(&buffer).into_owned();
        }

        attempts += 1;
        if required > MAX_STEM_LEN || attempts >= MAX_STEM_ATTEMPTS {
            // A callback that never reports a fitting length must not spin.
            return word.to_string();
        }
        buffer.resize(required, 0);
    }
}

/// Reads `len` bytes from `data` as UTF-8, repairing invalid sequences.
///
/// # Safety
/// `data` must be null or point at `len` readable bytes.
unsafe fn bytes_to_string(data: *const c_char, len: usize) -> String {
    if data.is_null() || len == 0 {
        return String::new();
    }
    let bytes = unsafe { std::slice::from_raw_parts(data.cast::<u8>(), len) };
    String::from_utf8_lossy(bytes).into_owned()
}

/// Writes `status` to `out_status` when the caller supplied a slot.
///
/// # Safety
/// `out_status` must be null or point at a writable `u8`.
unsafe fn write_status(out_status: *mut u8, status: Error) {
    if !out_status.is_null() {
        unsafe {
            *out_status = status as u8;
        }
    }
}

/// Converts owned results into the ABI array, leaking both the array and each
/// title buffer until `ftsrch_free_results` reclaims them.
fn into_abi_results(results: Vec<QueryResult>) -> (*mut FtsrchResult, usize) {
    let mut abi_results: Vec<FtsrchResult> = Vec::with_capacity(results.len());

    for result in results {
        let title_bytes: Box<[u8]> = result.title.into_bytes().into_boxed_slice();
        let title_len = title_bytes.len();
        // `Box::leak` keeps the allocation alive and yields a thin `*mut u8`
        // without a fat-to-thin pointer cast.
        let title_slice: &'static mut [u8] = Box::leak(title_bytes);
        let title_pointer = title_slice.as_mut_ptr().cast::<c_char>();

        abi_results.push(FtsrchResult {
            doc_id: result.doc_id,
            score: result.score,
            title: title_pointer,
            title_len,
        });
    }

    let count = abi_results.len();
    let boxed: Box<[FtsrchResult]> = abi_results.into_boxed_slice();
    (Box::into_raw(boxed).cast::<FtsrchResult>(), count)
}

/// Creates a new, empty index.
///
/// `stem` may be null, in which case no stemming is applied.
///
/// # Safety
/// `stem`, when non-null, must remain callable for the lifetime of the handle,
/// and `stem_ctx` must remain valid for that same lifetime.
#[unsafe(no_mangle)]
pub extern "C" fn ftsrch_new(
    stem: Option<FtsrchStemFn>,
    stem_ctx: *mut c_void,
) -> *mut FtsrchHandle {
    catch_unwind(AssertUnwindSafe(|| {
        let stemmer = stem.map(|callback| build_stemmer(callback, stem_ctx));
        Box::into_raw(Box::new(FtsrchHandle {
            index: Index::new(stemmer),
        }))
    }))
    .unwrap_or(ptr::null_mut())
}

/// Releases an index handle created by `ftsrch_new`/`ftsrch_open_*`.
///
/// # Safety
/// `handle` must be null or a pointer returned by this module that has not
/// already been freed.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_free(handle: *mut FtsrchHandle) {
    if handle.is_null() {
        return;
    }
    let _ = catch_unwind(AssertUnwindSafe(|| {
        drop(unsafe { Box::from_raw(handle) });
    }));
}

/// Adds one document to a building index.
///
/// # Safety
/// `handle` must be a live handle; `title`/`text` must each point at
/// `title_len`/`text_len` readable bytes or be null.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_add_document(
    handle: *mut FtsrchHandle,
    doc_id: u32,
    title: *const c_char,
    title_len: usize,
    text: *const c_char,
    text_len: usize,
) -> u8 {
    if handle.is_null() {
        return Error::invalid_argument as u8;
    }

    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let title_text = unsafe { bytes_to_string(title, title_len) };
        let body_text = unsafe { bytes_to_string(text, text_len) };
        let index = unsafe { &mut (*handle).index };
        index
            .add_document(doc_id, &title_text, &body_text)
            .err()
            .unwrap_or(Error::none)
    }));

    match outcome {
        Ok(error) => error as u8,
        Err(_) => Error::invalid_argument as u8,
    }
}

/// Finalizes and writes the index to a UTF-8, NUL-terminated path.
///
/// # Safety
/// `handle` must be a live handle and `path_utf8` a NUL-terminated C string.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_save(handle: *mut FtsrchHandle, path_utf8: *const c_char) -> u8 {
    if handle.is_null() || path_utf8.is_null() {
        return Error::invalid_argument as u8;
    }

    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let path_text = unsafe { CStr::from_ptr(path_utf8) };
        let path_string = String::from_utf8_lossy(path_text.to_bytes()).into_owned();
        let path = Path::new(&path_string);
        let index = unsafe { &mut (*handle).index };
        index.save(path).err().unwrap_or(Error::none)
    }));

    match outcome {
        Ok(error) => error as u8,
        Err(_) => Error::invalid_argument as u8,
    }
}

/// Opens a `.kfts` file for searching.
///
/// Returns null on failure and writes the error ordinal to `out_status`.
///
/// # Safety
/// `path_utf8` must be a NUL-terminated C string; `out_status` must be null or
/// point at a writable `u8`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_open_path(
    path_utf8: *const c_char,
    out_status: *mut u8,
) -> *mut FtsrchHandle {
    unsafe { write_status(out_status, Error::none) };

    if path_utf8.is_null() {
        unsafe { write_status(out_status, Error::invalid_argument) };
        return ptr::null_mut();
    }

    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let path_text = unsafe { CStr::from_ptr(path_utf8) };
        let path_string = String::from_utf8_lossy(path_text.to_bytes()).into_owned();
        let path = Path::new(&path_string);
        Index::open_path(path)
    }));

    match outcome {
        Ok(Ok(index)) => Box::into_raw(Box::new(FtsrchHandle { index })),
        Ok(Err(error)) => {
            unsafe { write_status(out_status, error) };
            ptr::null_mut()
        }
        Err(_) => {
            unsafe { write_status(out_status, Error::invalid_argument) };
            ptr::null_mut()
        }
    }
}

/// Opens a `.kfts` image already held in memory.
///
/// Returns null on failure and writes the error ordinal to `out_status`.
///
/// # Safety
/// `data` must point at `len` readable bytes or be null; `out_status` must be
/// null or point at a writable `u8`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_open_bytes(
    data: *const u8,
    len: usize,
    out_status: *mut u8,
) -> *mut FtsrchHandle {
    unsafe { write_status(out_status, Error::none) };

    if data.is_null() {
        unsafe { write_status(out_status, Error::invalid_argument) };
        return ptr::null_mut();
    }

    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let bytes = unsafe { std::slice::from_raw_parts(data, len) };
        Index::open_bytes(bytes)
    }));

    match outcome {
        Ok(Ok(index)) => Box::into_raw(Box::new(FtsrchHandle { index })),
        Ok(Err(error)) => {
            unsafe { write_status(out_status, error) };
            ptr::null_mut()
        }
        Err(_) => {
            unsafe { write_status(out_status, Error::invalid_argument) };
            ptr::null_mut()
        }
    }
}

/// Runs a full-text search.
///
/// On success `*out_results`/`*out_count` describe an array that the caller must
/// release with `ftsrch_free_results`. On failure both are zeroed.
///
/// # Safety
/// `handle` must be a live handle, `query` must point at `query_len` readable
/// bytes or be null, and both out-parameters must be writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_search(
    handle: *const FtsrchHandle,
    query: *const c_char,
    query_len: usize,
    out_results: *mut *mut FtsrchResult,
    out_count: *mut usize,
) -> u8 {
    if out_results.is_null() || out_count.is_null() {
        return Error::invalid_argument as u8;
    }
    unsafe {
        *out_results = ptr::null_mut();
        *out_count = 0;
    }

    if handle.is_null() {
        return Error::invalid_argument as u8;
    }

    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let query_text = unsafe { bytes_to_string(query, query_len) };
        let index = unsafe { &(*handle).index };
        match index.search(&query_text) {
            Ok(results) => {
                let (pointer, count) = into_abi_results(results);
                unsafe {
                    *out_results = pointer;
                    *out_count = count;
                }
                Error::none
            }
            Err(error) => error,
        }
    }));

    match outcome {
        Ok(error) => error as u8,
        Err(_) => Error::invalid_argument as u8,
    }
}

/// Runs an as-you-type search: every token except the last matches exactly, the
/// last token is a prefix.
///
/// # Safety
/// Same contract as [`ftsrch_search`].
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_search_incremental(
    handle: *const FtsrchHandle,
    query: *const c_char,
    query_len: usize,
    out_results: *mut *mut FtsrchResult,
    out_count: *mut usize,
) -> u8 {
    if out_results.is_null() || out_count.is_null() {
        return Error::invalid_argument as u8;
    }
    unsafe {
        *out_results = ptr::null_mut();
        *out_count = 0;
    }

    if handle.is_null() {
        return Error::invalid_argument as u8;
    }

    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let query_text = unsafe { bytes_to_string(query, query_len) };
        let index = unsafe { &(*handle).index };
        match index.search_incremental(&query_text) {
            Ok(results) => {
                let (pointer, count) = into_abi_results(results);
                unsafe {
                    *out_results = pointer;
                    *out_count = count;
                }
                Error::none
            }
            Err(error) => error,
        }
    }));

    match outcome {
        Ok(error) => error as u8,
        Err(_) => Error::invalid_argument as u8,
    }
}

/// Releases an array returned by `ftsrch_search`/`ftsrch_search_incremental`,
/// including every title buffer it owns.
///
/// # Safety
/// `results` must be null or a pointer produced by this module with the same
/// `count`, and must not have been freed already.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn ftsrch_free_results(results: *mut FtsrchResult, count: usize) {
    if results.is_null() {
        return;
    }

    let _ = catch_unwind(AssertUnwindSafe(|| {
        let result_slice = unsafe { std::slice::from_raw_parts_mut(results, count) };
        for result in result_slice.iter_mut() {
            if result.title.is_null() {
                continue;
            }
            let title_slice =
                ptr::slice_from_raw_parts_mut(result.title.cast::<u8>(), result.title_len);
            drop(unsafe { Box::from_raw(title_slice) });
        }
        let results_slice = ptr::slice_from_raw_parts_mut(results, count);
        drop(unsafe { Box::from_raw(results_slice) });
    }));
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Exercises the C ABI end to end, the way the C++ bridge drives it.
    #[test]
    fn abi_round_trip_build_save_open_search() {
        let handle = ftsrch_new(None, ptr::null_mut());
        assert!(!handle.is_null());

        let title = "Rust ports";
        let body = "The quick brown fox jumps";
        let status = unsafe {
            ftsrch_add_document(
                handle,
                1,
                title.as_ptr().cast::<c_char>(),
                title.len(),
                body.as_ptr().cast::<c_char>(),
                body.len(),
            )
        };
        assert_eq!(status, 0);

        let path = std::env::temp_dir().join(format!(
            "ftsrch_capi_test_{}_{}.kfts",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .map(|duration| duration.as_nanos())
                .unwrap_or(0)
        ));
        let mut path_bytes = path.to_string_lossy().into_owned().into_bytes();
        path_bytes.push(0);
        let save_status = unsafe { ftsrch_save(handle, path_bytes.as_ptr().cast::<c_char>()) };
        assert_eq!(save_status, 0);
        unsafe { ftsrch_free(handle) };

        let mut open_status: u8 = 255;
        let reopened =
            unsafe { ftsrch_open_path(path_bytes.as_ptr().cast::<c_char>(), &mut open_status) };
        assert_eq!(open_status, 0);
        assert!(!reopened.is_null());

        let query = "quick";
        let mut results: *mut FtsrchResult = ptr::null_mut();
        let mut count: usize = 0;
        let search_status = unsafe {
            ftsrch_search(
                reopened,
                query.as_ptr().cast::<c_char>(),
                query.len(),
                &mut results,
                &mut count,
            )
        };
        assert_eq!(search_status, 0);
        assert_eq!(count, 1);

        let title_bytes = unsafe {
            std::slice::from_raw_parts((*results).title.cast::<u8>(), (*results).title_len)
        };
        assert_eq!(String::from_utf8_lossy(title_bytes), "Rust ports");

        unsafe { ftsrch_free_results(results, count) };
        unsafe { ftsrch_free(reopened) };
        let _ = std::fs::remove_file(&path);
    }

    #[test]
    fn abi_reports_errors_by_ordinal() {
        // A missing file must surface as io_error (2).
        let mut path_bytes = b"Z:/definitely/missing/index.kfts\0".to_vec();
        let mut status: u8 = 255;
        let handle =
            unsafe { ftsrch_open_path(path_bytes.as_mut_ptr().cast::<c_char>(), &mut status) };
        assert!(handle.is_null());
        assert_eq!(status, Error::io_error as u8);

        // A truncated image must surface as corrupt_index (3).
        let image: [u8; 4] = *b"KFTS";
        let mut bytes_status: u8 = 255;
        let from_bytes =
            unsafe { ftsrch_open_bytes(image.as_ptr(), image.len(), &mut bytes_status) };
        assert!(from_bytes.is_null());
        assert_eq!(bytes_status, Error::corrupt_index as u8);
    }

    #[test]
    fn abi_rejects_search_before_finalize() {
        let handle = ftsrch_new(None, ptr::null_mut());
        assert!(!handle.is_null());

        let query = "anything";
        let mut results: *mut FtsrchResult = ptr::null_mut();
        let mut count: usize = 0;
        let status = unsafe {
            ftsrch_search(
                handle,
                query.as_ptr().cast::<c_char>(),
                query.len(),
                &mut results,
                &mut count,
            )
        };
        assert_eq!(status, Error::index_not_finalized as u8);
        assert!(results.is_null());
        assert_eq!(count, 0);

        unsafe { ftsrch_free(handle) };
    }

    #[test]
    fn abi_stem_callback_is_used_for_indexing_and_lookup() {
        /// Appends "s" to every word, so "cats" and "cat" share a concept.
        unsafe extern "C" fn append_s(
            _ctx: *mut c_void,
            word: *const c_char,
            word_len: usize,
            out: *mut c_char,
            out_cap: usize,
        ) -> usize {
            let input = unsafe { std::slice::from_raw_parts(word.cast::<u8>(), word_len) };
            let required = input.len() + 1;
            if required <= out_cap {
                let output = unsafe { std::slice::from_raw_parts_mut(out.cast::<u8>(), out_cap) };
                output[..input.len()].copy_from_slice(input);
                output[input.len()] = b's';
            }
            required
        }

        let handle = ftsrch_new(Some(append_s), ptr::null_mut());
        assert!(!handle.is_null());

        let title = "Cats";
        let body = "cat";
        let status = unsafe {
            ftsrch_add_document(
                handle,
                9,
                title.as_ptr().cast::<c_char>(),
                title.len(),
                body.as_ptr().cast::<c_char>(),
                body.len(),
            )
        };
        assert_eq!(status, 0);

        let path = std::env::temp_dir().join(format!(
            "ftsrch_capi_stem_test_{}_{}.kfts",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .map(|duration| duration.as_nanos())
                .unwrap_or(0)
        ));
        let mut path_bytes = path.to_string_lossy().into_owned().into_bytes();
        path_bytes.push(0);
        assert_eq!(
            unsafe { ftsrch_save(handle, path_bytes.as_ptr().cast::<c_char>()) },
            0
        );
        unsafe { ftsrch_free(handle) };

        // A loaded index has no stemmer, so the stored stem must be the word
        // itself: "cats" resolves, "cat" does not.
        let mut open_status: u8 = 255;
        let reopened =
            unsafe { ftsrch_open_path(path_bytes.as_ptr().cast::<c_char>(), &mut open_status) };
        assert_eq!(open_status, 0);
        assert!(!reopened.is_null());

        let mut results: *mut FtsrchResult = ptr::null_mut();
        let mut count: usize = 0;
        let query = "cats";
        assert_eq!(
            unsafe {
                ftsrch_search(
                    reopened,
                    query.as_ptr().cast::<c_char>(),
                    query.len(),
                    &mut results,
                    &mut count,
                )
            },
            0
        );
        assert_eq!(count, 1);
        unsafe { ftsrch_free_results(results, count) };
        unsafe { ftsrch_free(reopened) };
        let _ = std::fs::remove_file(&path);
    }
}
