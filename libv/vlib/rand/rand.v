// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module rand generates pseudo random numbers, with the wyrand generator.
// It is not suitable for cryptography.  The default generator is shared by
// all threads, without locking: concurrent use gives correlated numbers.
module rand

fn C.__v_glue_time_ns() i64
fn C.__v_glue_wall_time_ns() i64
fn C.__builtin_clzll(x u64) int

const wyp0 = u64(0xa0761d6478bd642f)
const wyp1 = u64(0xe7037ed1a0b428db)

// WyRandRNG is the wyrand pseudo random number generator.
pub struct WyRandRNG {
mut:
	state u64 = u64(0x9e3779b97f4a7c15)
}

// seed seeds the generator with the first two words of `seed_data`.
pub fn (mut rng WyRandRNG) seed(seed_data []u32) {
	if seed_data.len == 0 {
		return
	}
	mut s := u64(seed_data[0])
	if seed_data.len > 1 {
		s |= u64(seed_data[1]) << 32
	}
	rng.state = s
}

// u64 returns a pseudo random u64.
@[inline]
pub fn (mut rng WyRandRNG) u64() u64 {
	rng.state += wyp0
	t := u128(rng.state) * u128(rng.state ^ wyp1)
	return u64(t >> 64) ^ u64(t)
}

// u32 returns a pseudo random u32.
@[inline]
pub fn (mut rng WyRandRNG) u32() u32 {
	return u32(rng.u64() >> 32)
}

fn time_seed() u64 {
	mut s := u64(C.__v_glue_wall_time_ns()) ^ (u64(C.__v_glue_time_ns()) << 17)
	// Mix in an address, which varies between runs with address space
	// randomization.
	x := 0
	s ^= u64(voidptr(&x))
	mut r := WyRandRNG{
		state: s
	}
	return r.u64()
}

const default_rng = &WyRandRNG{
	state: time_seed()
}

@[inline]
fn rng() &WyRandRNG {
	return unsafe { default_rng }
}

// seed seeds the default generator, for reproducible sequences.
pub fn seed(seed_data []u32) {
	mut r := rng()
	r.seed(seed_data)
}

// u32 returns a uniformly distributed pseudo random u32.
pub fn u32() u32 {
	mut r := rng()
	return r.u32()
}

// u64 returns a uniformly distributed pseudo random u64.
pub fn u64() u64 {
	mut r := rng()
	return r.u64()
}

// u32n returns a pseudo random u32 in [0, max).
pub fn u32n(max u32) !u32 {
	return u32(u64n(u64(max))!)
}

// u64n returns a pseudo random u64 in [0, max).
pub fn u64n(max u64) !u64 {
	if max == 0 {
		return error('max must be positive integer')
	}
	bit_len := 64 - C.__builtin_clzll(max)
	if bit_len == 64 {
		for {
			v := rng().u64()
			if v < max {
				return v
			}
		}
	}
	mask := (u64(1) << u64(bit_len)) - 1
	for {
		v := rng().u64() & mask
		if v < max {
			return v
		}
	}
	return u64(0)
}

// u32_in_range returns a pseudo random u32 in [min, max).
pub fn u32_in_range(min u32, max u32) !u32 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + u32n(max - min)!
}

// u64_in_range returns a pseudo random u64 in [min, max).
pub fn u64_in_range(min u64, max u64) !u64 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + u64n(max - min)!
}

// int returns a pseudo random int.
pub fn int() int {
	return int(rng().u64())
}

// i64 returns a pseudo random i64.
pub fn i64() i64 {
	return i64(rng().u64())
}

// i32 returns a pseudo random i32.
pub fn i32() i32 {
	return i32(rng().u32())
}

// int31 returns a pseudo random non-negative 31-bit int.
pub fn int31() int {
	return int(rng().u32() >> 1)
}

// int63 returns a pseudo random non-negative 63-bit i64.
pub fn int63() i64 {
	return i64(rng().u64() >> 1)
}

// intn returns a pseudo random int in [0, max).
pub fn intn(max int) !int {
	if max <= 0 {
		return error('max must be positive integer')
	}
	return int(u64n(u64(max))!)
}

// i64n returns a pseudo random i64 in [0, max).
pub fn i64n(max i64) !i64 {
	if max <= 0 {
		return error('max must be positive integer')
	}
	return i64(u64n(u64(max))!)
}

// int_in_range returns a pseudo random int in [min, max).
pub fn int_in_range(min int, max int) !int {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + int(u64n(u64(i64(max) - i64(min)))!)
}

// i64_in_range returns a pseudo random i64 in [min, max).
pub fn i64_in_range(min i64, max i64) !i64 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + i64(u64n(u64(max - min))!)
}

// bool returns a pseudo random bool.
pub fn bool() bool {
	return rng().u64() & 1 == 1
}

// f32 returns a pseudo random f32 in [0, 1).
pub fn f32() f32 {
	return next_f32()
}

// f64 returns a pseudo random f64 in [0, 1).
pub fn f64() f64 {
	return next_f64()
}

// The module's own functions named after types are called through these,
// or through the generator: in the module, u64() and the like name the
// types.
fn next_f32() f32 {
	return f32(rng().u32() >> 8) * (1.0 / 16777216.0)
}

fn next_f64() f64 {
	return f64(rng().u64() >> 11) * (1.0 / 9007199254740992.0)
}

// f32n returns a pseudo random f32 in [0, max).
pub fn f32n(max f32) !f32 {
	if max <= 0 {
		return error('max has to be positive.')
	}
	return next_f32() * max
}

// f64n returns a pseudo random f64 in [0, max).
pub fn f64n(max f64) !f64 {
	if max <= 0 {
		return error('max has to be positive.')
	}
	return next_f64() * max
}

// f32_in_range returns a pseudo random f32 in [min, max).
pub fn f32_in_range(min f32, max f32) !f32 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + next_f32() * (max - min)
}

// f64_in_range returns a pseudo random f64 in [min, max).
pub fn f64_in_range(min f64, max f64) !f64 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + next_f64() * (max - min)
}

pub const english_letters = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ'
pub const hex_chars = '0123456789abcdef'
pub const ascii_chars = '!"#$%&\'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~'

// string_from_set returns a string of `len` bytes chosen from `charset`.
pub fn string_from_set(charset string, len int) string {
	if len <= 0 || charset.len == 0 {
		return ''
	}
	mut buf := []u8{len: len}
	for i in 0 .. len {
		buf[i] = charset[intn(charset.len) or { 0 }]
	}
	return buf.bytestr()
}

// string returns a string of `len` random ASCII letters.
pub fn string(len int) string {
	return string_from_set(english_letters, len)
}

// hex returns a string of `len` random hexadecimal digits.
pub fn hex(len int) string {
	return string_from_set(hex_chars, len)
}

// ascii returns a string of `len` random printable ASCII characters.
pub fn ascii(len int) string {
	return string_from_set(ascii_chars, len)
}

// uuid_v4 returns a random version 4 UUID.
pub fn uuid_v4() string {
	mut b := []u8{len: 16}
	for i in 0 .. 16 {
		b[i] = u8(rng().u32() & 0xff)
	}
	b[6] = (b[6] & 0x0f) | 0x40
	b[8] = (b[8] & 0x3f) | 0x80
	h := b.hex()
	return '${h[0..8]}-${h[8..12]}-${h[12..16]}-${h[16..20]}-${h[20..32]}'
}

@[params]
pub struct ShuffleConfigStruct {
pub:
	start int
	end   int
}

// shuffle randomly permutes the elements of `a`, or of a[start..end].
pub fn shuffle[T](mut a []T, config ShuffleConfigStruct) ! {
	end := if config.end == 0 { a.len } else { config.end }
	if config.start < 0 || end > a.len || config.start > end {
		return error('invalid shuffle range ${config.start}..${end} for length ${a.len}')
	}
	mut i := end - 1
	for i > config.start {
		j := config.start + intn(i - config.start + 1) or { 0 }
		a[i], a[j] = a[j], a[i]
		i--
	}
}

// shuffle_clone returns a shuffled copy of `a`.
pub fn shuffle_clone[T](a []T, config ShuffleConfigStruct) ![]T {
	mut res := a.clone()
	shuffle[T](mut res, config)!
	return res
}

// element returns a random element of `array`.
pub fn element[T](array []T) !T {
	if array.len == 0 {
		return error('array should not be empty')
	}
	return array[intn(array.len)!]
}

// choose returns `k` distinct random elements of `array`.
pub fn choose[T](array []T, k int) ![]T {
	n := array.len
	if k > n {
		return error('cannot choose ${k} elements without replacement from a ${n}-element array')
	}
	mut results := []T{len: k}
	mut indices := []int{len: n, init: index}
	for i in 0 .. k {
		j := i + intn(n - i)!
		indices[i], indices[j] = indices[j], indices[i]
		results[i] = array[indices[i]]
	}
	return results
}

// sample returns `k` random elements of `array`, possibly repeated.
pub fn sample[T](array []T, k int) []T {
	mut results := []T{len: k}
	if array.len == 0 {
		return []T{}
	}
	for i in 0 .. k {
		results[i] = array[intn(array.len) or { 0 }]
	}
	return results
}
