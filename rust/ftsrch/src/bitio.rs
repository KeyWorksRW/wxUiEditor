//! Bit-level packing shared by the dictionary, phrase table and collection
//! sections.
//!
//! This is a direct port of `src/helptext/data/ftsrch/compressor.cpp`. Packing
//! is LSB-first: the first bit written occupies bit 0 of the first `u32` word,
//! and words are serialized little-endian by the callers. The delta-basis
//! sorted-id codec uses a header of 5 bits (`basis_bits`) followed by 27 bits
//! (`count`), then one unary high part plus a fixed-width low part per id.
//!
//! Both the writer and the reader replicate the C++ arithmetic exactly,
//! including its behaviour at word boundaries, because the resulting `u32`
//! words are part of the on-disk `.kfts` contract.

/// Number of bits used for the `basis_bits` header field.
const BASIS_BITS_WIDTH: u32 = 5;
/// Number of bits used for the `count` header field.
const COUNT_WIDTH: u32 = 27;

/// LSB-first bit sink that accumulates bits into `u32` words.
#[derive(Debug, Default)]
pub struct BitWriter {
    buffer: Vec<u32>,
    current: u32,
    bit_pos: u32,
}

impl BitWriter {
    /// Creates an empty writer.
    pub fn new() -> Self {
        Self::default()
    }

    /// Appends the low `nbits` of `value`, least-significant bit first.
    ///
    /// `nbits` must be in `0..=32`; `0` writes nothing. Bits above `nbits` in
    /// `value` are masked away when `nbits < 32`, matching the C++ guard.
    pub fn write_bits(&mut self, value: u32, nbits: u32) {
        debug_assert!(nbits <= 32);
        if nbits == 0 {
            return;
        }

        // Mask value to nbits (guard against caller passing extra high bits).
        let masked_value = if nbits < 32 {
            value & ((1_u32 << nbits) - 1)
        } else {
            value
        };

        // Place bits starting at bit_pos (LSB-first packing).
        self.current |= masked_value << self.bit_pos;
        self.bit_pos += nbits;

        if self.bit_pos >= 32 {
            self.buffer.push(self.current);
            self.bit_pos -= 32;
            if self.bit_pos > 0 {
                // Remaining high bits of value that didn't fit.
                self.current = masked_value >> (nbits - self.bit_pos);
            } else {
                self.current = 0;
            }
        }
    }

    /// Writes `count` one-bits followed by a terminating zero-bit.
    ///
    /// For example `write_unary(3)` writes `1110`.
    pub fn write_unary(&mut self, count: u32) {
        let mut remaining = count;
        while remaining > 0 {
            let available = 32 - self.bit_pos;
            if remaining >= available {
                // Fill the rest of the current word with ones.
                self.current |= if available == 32 {
                    u32::MAX
                } else {
                    ((1_u32 << available) - 1) << self.bit_pos
                };
                self.buffer.push(self.current);
                self.current = 0;
                remaining -= available;
                self.bit_pos = 0;
            } else {
                self.current |= ((1_u32 << remaining) - 1) << self.bit_pos;
                self.bit_pos += remaining;
                remaining = 0;
            }
        }
        // Write the terminating zero bit.
        self.write_bits(0, 1);
    }

    /// Flushes the final partial word and returns the accumulated words.
    ///
    /// The writer is reset so it can be reused.
    pub fn finish(&mut self) -> Vec<u32> {
        if self.bit_pos > 0 {
            self.buffer.push(self.current);
        }
        let result = std::mem::take(&mut self.buffer);
        self.current = 0;
        self.bit_pos = 0;
        result
    }

    /// Number of bits written so far, including a pending partial word.
    pub fn bit_count(&self) -> usize {
        (self.buffer.len() * 32) + self.bit_pos as usize
    }
}

/// LSB-first bit source over a slice of `u32` words.
#[derive(Debug)]
pub struct BitReader<'a> {
    data: &'a [u32],
    word_index: usize,
    bit_pos: u32,
    current: u32,
}

impl<'a> BitReader<'a> {
    /// Creates a reader over `data`.
    pub fn new(data: &'a [u32]) -> Self {
        let (current, word_index) = if data.is_empty() {
            (0, 0)
        } else {
            (data[0], 1)
        };
        Self {
            data,
            word_index,
            bit_pos: 0,
            current,
        }
    }

    /// Loads the next word (or zero past the end) and resets the bit position.
    fn load_next(&mut self) {
        if self.word_index < self.data.len() {
            self.current = self.data[self.word_index];
            self.word_index += 1;
        } else {
            self.current = 0;
        }
        self.bit_pos = 0;
    }

    /// Reads `nbits` bits, least-significant bit first.
    ///
    /// `nbits` must be in `0..=32`; `0` returns `0` and consumes nothing.
    pub fn read_bits(&mut self, nbits: u32) -> u32 {
        debug_assert!(nbits <= 32);
        if nbits == 0 {
            return 0;
        }

        let available_bits = 32 - self.bit_pos;

        if nbits <= available_bits {
            let result = if nbits == 32 {
                self.current
            } else {
                (self.current >> self.bit_pos) & ((1_u32 << nbits) - 1)
            };
            self.bit_pos += nbits;
            if self.bit_pos == 32 {
                self.load_next();
            }
            return result;
        }

        // Spans a word boundary.
        let mut result: u32 = self.current >> self.bit_pos;
        let consumed_bits = available_bits;
        self.load_next();
        let remaining_bits = nbits - consumed_bits;
        if remaining_bits > 0 {
            let high_mask = if remaining_bits == 32 {
                u32::MAX
            } else {
                (1_u32 << remaining_bits) - 1
            };
            result |= (self.current & high_mask) << consumed_bits;
            self.bit_pos = remaining_bits;
            if self.bit_pos == 32 {
                self.load_next();
            }
        }

        result
    }

    /// Counts consecutive one-bits, consuming the terminating zero-bit.
    pub fn read_unary(&mut self) -> u32 {
        let mut count: u32 = 0;
        loop {
            let remaining_bits = self.current >> self.bit_pos;
            let available_bits = 32 - self.bit_pos;

            // Trailing one-bits of remaining_bits == trailing zeros of its complement.
            let ones = (!remaining_bits).trailing_zeros();

            if ones < available_bits {
                // Found a zero bit within this word.
                count += ones;
                self.bit_pos += ones + 1; // skip the ones plus the zero
                if self.bit_pos == 32 {
                    self.load_next();
                }
                return count;
            }

            // All remaining bits in this word are ones.
            count += available_bits;
            self.load_next();
        }
    }

    /// Number of bits left, using the same accounting as the C++ reader.
    ///
    /// Note: the C++ implementation reports 32 readable bits once the last word
    /// has been consumed because `load_next` does not advance past the end. That
    /// quirk is preserved so callers relying on the value see identical results.
    pub fn bits_remaining(&self) -> usize {
        if self.data.is_empty() {
            return 0;
        }
        let words_left = self.data.len() - self.word_index;
        (words_left * 32) + (32 - self.bit_pos) as usize
    }
}

/// Chooses the fixed low-part width for `count` ids drawn from `universe_size`.
///
/// Mirrors `ComputeBasisBits`: `floor(log2(universe_size / count))`, clamped to
/// zero when the universe is too small to share out.
fn compute_basis_bits(count: u32, universe_size: u32) -> u32 {
    if count == 0 {
        return 0;
    }
    if count >= universe_size {
        return 0;
    }
    let ratio = universe_size / count;
    if ratio <= 1 {
        return 0;
    }
    (32 - ratio.leading_zeros()) - 1
}

/// Delta-plus-basis compresses a sorted id list into `u32` words.
///
/// `sorted_ids` must be non-decreasing. The layout is the 5-bit `basis_bits`
/// header, the 27-bit `count` header, then per id a unary high part and an
/// optional fixed-width low part. An empty input still emits a header word so
/// the packing is self-describing.
pub fn compress_sorted_ids(sorted_ids: &[u32], universe_size: u32) -> Vec<u32> {
    let count = sorted_ids.len() as u32;
    if count == 0 {
        // Header word: basis_bits(5) | count(27)
        let mut header_writer = BitWriter::new();
        header_writer.write_bits(0, BASIS_BITS_WIDTH);
        header_writer.write_bits(0, COUNT_WIDTH);
        return header_writer.finish();
    }

    let basis_bits = compute_basis_bits(count, universe_size);

    let mut writer = BitWriter::new();
    writer.write_bits(basis_bits, BASIS_BITS_WIDTH);
    writer.write_bits(count, COUNT_WIDTH);

    let mut prev: u32 = 0;
    for &index in sorted_ids {
        debug_assert!(index >= prev);
        let delta = index - prev;
        // High part (unary) = delta >> basis_bits; low part = masked remainder.
        let high_bits = delta >> basis_bits;
        let low_bits = if basis_bits > 0 {
            delta & ((1_u32 << basis_bits) - 1)
        } else {
            0
        };

        writer.write_unary(high_bits);
        if basis_bits > 0 {
            writer.write_bits(low_bits, basis_bits);
        }
        prev = index;
    }

    writer.finish()
}

/// Expands words produced by [`compress_sorted_ids`].
///
/// `count` and `universe_size` are accepted for signature parity with the C++
/// API but are not consulted: the stored 27-bit count is authoritative.
pub fn decompress_sorted_ids(packed: &[u32], _count: u32, _universe_size: u32) -> Vec<u32> {
    if packed.is_empty() {
        return Vec::new();
    }

    let mut reader = BitReader::new(packed);

    // Header: 5-bit basis_bits, 27-bit count.
    let basis_bits = reader.read_bits(BASIS_BITS_WIDTH);
    let stored_count = reader.read_bits(COUNT_WIDTH);

    if stored_count == 0 {
        return Vec::new();
    }

    let mut result: Vec<u32> = Vec::with_capacity(stored_count as usize);
    let mut prev: u32 = 0;
    for _ in 0..stored_count {
        let high_bits = reader.read_unary();
        let low_bits = if basis_bits > 0 {
            reader.read_bits(basis_bits)
        } else {
            0
        };
        let delta = (high_bits << basis_bits) | low_bits;
        prev = prev.wrapping_add(delta);
        result.push(prev);
    }

    result
}

#[cfg(test)]
mod tests {
    use super::*;

    fn round_trip(ids: &[u32], universe: u32) {
        let packed = compress_sorted_ids(ids, universe);
        let restored = decompress_sorted_ids(&packed, ids.len() as u32, universe);
        assert_eq!(restored, ids, "round trip failed for {ids:?}");
    }

    #[test]
    fn round_trip_empty() {
        round_trip(&[], 100);
        // An empty list still produces the one-word header.
        let packed = compress_sorted_ids(&[], 100);
        assert_eq!(packed.len(), 1);
        assert_eq!(packed[0], 0);
        assert!(decompress_sorted_ids(&[], 0, 0).is_empty());
    }

    #[test]
    fn round_trip_single() {
        round_trip(&[0], 1);
        round_trip(&[7], 16);
        round_trip(&[0], 1000);
        round_trip(&[999], 1000);
    }

    #[test]
    fn round_trip_dense() {
        let dense: Vec<u32> = (0..512).collect();
        round_trip(&dense, 512);
        round_trip(&dense, 4096);
    }

    #[test]
    fn round_trip_sparse() {
        round_trip(&[0, 1000, 100_000, 1_000_000], 1_000_001);
        round_trip(&[3, 3, 3], 10);
        round_trip(&[0, 1, 2, 100_000_000], u32::MAX / 2);
    }

    #[test]
    fn header_uses_five_and_twenty_seven_bits() {
        // count = 4 fits in the low 27 bits; basis_bits lands in the top 5 bits.
        let ids = [0_u32, 1, 2, 3];
        let packed = compress_sorted_ids(&ids, 16);
        let mut reader = BitReader::new(&packed);
        let basis_bits = reader.read_bits(5);
        let count = reader.read_bits(27);
        assert_eq!(basis_bits, 2); // floor(log2(16 / 4)) == 2
        assert_eq!(count, 4);
    }

    #[test]
    fn writer_reader_agree_on_arbitrary_bits() {
        let mut writer = BitWriter::new();
        writer.write_bits(0b101, 3);
        writer.write_bits(0xDEAD_BEEF, 32);
        writer.write_bits(0b1, 1);
        writer.write_unary(5);
        writer.write_bits(0, 0);
        let words = writer.finish();
        let mut reader = BitReader::new(&words);
        assert_eq!(reader.read_bits(3), 0b101);
        assert_eq!(reader.read_bits(32), 0xDEAD_BEEF);
        assert_eq!(reader.read_bits(1), 0b1);
        assert_eq!(reader.read_unary(), 5);
    }

    #[test]
    fn bit_count_tracks_written_bits() {
        let mut writer = BitWriter::new();
        assert_eq!(writer.bit_count(), 0);
        writer.write_bits(0, 5);
        assert_eq!(writer.bit_count(), 5);
        writer.write_bits(0, 27);
        assert_eq!(writer.bit_count(), 32);
    }
}
