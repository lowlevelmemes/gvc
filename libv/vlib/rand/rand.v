// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module rand generates pseudo random numbers, by default with the wyrand
// generator, as the official module does, with the same numbers for the
// same seed.  It is not suitable for cryptography.  The default generator
// is shared by all threads, without locking: concurrent use gives
// correlated numbers.
module rand

import math

fn C.__v_glue_time_ns() i64
fn C.__v_glue_wall_time_ns() i64

// PRNG is a pseudo random number generator: what it implements, and the
// methods that all generators get from it.
pub interface PRNG {
mut:
	seed(seed_data []u32)
	u8() u8
	u16() u16
	u32() u32
	u64() u64
	block_size() int
	free()
}

// PRNGConfigStruct seeds new_default; an empty seed takes the time.
@[params]
pub struct PRNGConfigStruct {
pub:
	seed_ []u32
}

// NormalConfigStruct configures normal: its mean and standard deviation.
@[params]
pub struct NormalConfigStruct {
pub:
	mu    f64 = 0.0
	sigma f64 = 1.0
}

// ShuffleConfigStruct configures shuffle: the range to shuffle, with an
// end of 0 for the end of the array.
@[params]
pub struct ShuffleConfigStruct {
pub:
	start int
	end   int
}

// validate_for checks the range of `config` for the array `a`.
pub fn (config ShuffleConfigStruct) validate_for[T](a []T) ! {
	if config.start < 0 || config.start >= a.len {
		return error("argument 'config.start' must be in range [0, a.len)")
	}
	if config.end < 0 || config.end > a.len {
		return error("argument 'config.end' must be in range [0, a.len]")
	}
	if config.end != 0 && config.end <= config.start {
		return error("argument 'config.end' must be greater than 'config.start'")
	}
}

const wyp0 = u64(0x2d358dccaa6c78a5)
const wyp1 = u64(0x8bb84b93962eacc9)

// WyRandRNG is the wyrand generator, which gives the bytes, u16 and u32 of
// one u64 before taking the next.
pub struct WyRandRNG {
mut:
	state      u64 = time_seed_64()
	bytes_left int
	buffer     u64
}

// seed seeds the generator with two u32s, the low one first.
pub fn (mut rng WyRandRNG) seed(seed_data []u32) {
	if seed_data.len != 2 {
		eprintln('WyRandRNG needs 2 32-bit unsigned integers as the seed.')
		exit(1)
	}
	rng.state = u64(seed_data[0]) | u64(seed_data[1]) << 32
	rng.bytes_left = 0
	rng.buffer = 0
}

// u64 returns the next pseudo random u64.
pub fn (mut rng WyRandRNG) u64() u64 {
	rng.state += wyp0
	t := u128(rng.state ^ wyp1) * u128(rng.state)
	return u64(t >> 64) ^ u64(t)
}

// u8 returns a pseudo random byte.
pub fn (mut rng WyRandRNG) u8() u8 {
	if rng.bytes_left < 1 {
		rng.buffer = rng.u64()
		rng.bytes_left = 8
	}
	rng.bytes_left--
	v := u8(rng.buffer)
	rng.buffer >>= 8
	return v
}

// u16 returns a pseudo random u16.
pub fn (mut rng WyRandRNG) u16() u16 {
	if rng.bytes_left >= 2 {
		rng.bytes_left -= 2
		v := u16(rng.buffer)
		rng.buffer >>= 16
		return v
	}
	x := rng.u64()
	rng.buffer = x >> 16
	rng.bytes_left = 6
	return u16(x)
}

// u32 returns a pseudo random u32.
pub fn (mut rng WyRandRNG) u32() u32 {
	if rng.bytes_left >= 4 {
		rng.bytes_left -= 4
		v := u32(rng.buffer)
		rng.buffer >>= 32
		return v
	}
	x := rng.u64()
	rng.buffer = x >> 32
	rng.bytes_left = 4
	return u32(x)
}

// block_size returns the bits of the generator's numbers: 64.
pub fn (mut rng WyRandRNG) block_size() int {
	return 64
}

// free frees what the generator holds: nothing.
@[unsafe]
pub fn (mut rng WyRandRNG) free() {}

// time_seed_array returns `count` u32s that the monotonic clock seeds.
pub fn time_seed_array(count int) []u32 {
	t := u64(C.__v_glue_time_ns())
	mut s := u32(t >> 32 ^ (t & 0xffffffff))
	mut res := []u32{cap: count}
	for _ in 0 .. count {
		s = seed_step(s)
		res << seed_step(s)
	}
	return res
}

// seed_step is the generator of Numerical Recipes, which spreads the
// seeds of the clock.
fn seed_step(s u32) u32 {
	return s * 1664525 + 1013904223
}

fn time_seed_64() u64 {
	s := time_seed_array(2)
	return u64(s[0]) | u64(s[1]) << 32
}

// new_default returns a new wyrand generator, seeded with `config.seed_`,
// or with the time.
pub fn new_default(config PRNGConfigStruct) &PRNG {
	mut rng := &WyRandRNG{}
	if config.seed_.len == 0 {
		rng.seed(time_seed_array(2))
	} else {
		rng.seed(config.seed_)
	}
	return &PRNG(rng)
}

struct DefaultRng {
mut:
	rng &PRNG
}

const current = &DefaultRng{
	rng: new_default()
}

// get_current_rng returns the generator of the module's functions.
pub fn get_current_rng() &PRNG {
	return current.rng
}

// set_rng makes `rng` the generator of the module's functions.
pub fn set_rng(rng &PRNG) {
	unsafe {
		mut c := current
		c.rng = rng
	}
}

@[inline]
fn rng() &PRNG {
	return current.rng
}

// seed seeds the generator of the module's functions.
pub fn seed(seed_data []u32) {
	mut r := rng()
	r.seed(seed_data)
}

// bytes returns `bytes_needed` pseudo random bytes.
pub fn (mut rng PRNG) bytes(bytes_needed int) ![]u8 {
	if bytes_needed < 0 {
		return error('can not read < 0 random bytes')
	}
	mut buf := []u8{len: bytes_needed}
	rng.read(mut buf)
	return buf
}

// read fills `buf` with pseudo random bytes: whole numbers of the
// generator's block size first, then bytes.
pub fn (mut rng PRNG) read(mut buf []u8) {
	mut i := 0
	match rng.block_size() {
		32 {
			for i + 4 <= buf.len {
				v := rng.u32()
				for k in 0 .. 4 {
					buf[i + k] = u8(v >> u32(8 * k))
				}
				i += 4
			}
		}
		64 {
			if u64(buf.data) & 0xf == 0 {
				for i + 8 <= buf.len {
					v := rng.u64()
					for k in 0 .. 8 {
						buf[i + k] = u8(v >> u64(8 * k))
					}
					i += 8
				}
			}
		}
		else {}
	}
	for ; i < buf.len; i++ {
		buf[i] = rng.u8()
	}
}

// bit_len returns the number of bits of `x` up to its highest set one.
fn bit_len(x u64) int {
	mut n := 0
	mut v := x
	for v != 0 {
		v >>= 1
		n++
	}
	return n
}

// u32n returns a pseudo random u32 below `max`.
pub fn (mut rng PRNG) u32n(max u32) !u32 {
	if max == 0 {
		return error('max must be positive integer')
	}
	n := bit_len(max)
	mask := if n == 32 {
		max_u32
	} else if n == 31 {
		u32(0x7fffffff)
	} else {
		(u32(1) << u32(n + 1)) - 1
	}
	for {
		v := rng.u32() & mask
		if v < max {
			return v
		}
	}
	return 0
}

// u64n returns a pseudo random u64 below `max`.
pub fn (mut rng PRNG) u64n(max u64) !u64 {
	if max == 0 {
		return error('max must be positive integer')
	}
	n := bit_len(max)
	mask := if n == 64 {
		max_u64
	} else if n == 63 {
		u64(0x7fffffffffffffff)
	} else {
		(u64(1) << u64(n + 1)) - 1
	}
	for {
		v := rng.u64() & mask
		if v < max {
			return v
		}
	}
	return 0
}

// u32_in_range returns a pseudo random u32 from `min` to below `max`.
pub fn (mut rng PRNG) u32_in_range(min u32, max u32) !u32 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + rng.u32n(max - min)!
}

// u64_in_range returns a pseudo random u64 from `min` to below `max`.
pub fn (mut rng PRNG) u64_in_range(min u64, max u64) !u64 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + rng.u64n(max - min)!
}

// i8 returns a pseudo random i8.
pub fn (mut rng PRNG) i8() i8 {
	return i8(rng.u8())
}

// i16 returns a pseudo random i16.
pub fn (mut rng PRNG) i16() i16 {
	return i16(rng.u16())
}

// i32 returns a pseudo random i32.
pub fn (mut rng PRNG) i32() i32 {
	return i32(rng.u32())
}

// int returns a pseudo random int, of 32 random bits.
pub fn (mut rng PRNG) int() int {
	return int(i32(rng.u32()))
}

// i64 returns a pseudo random i64.
pub fn (mut rng PRNG) i64() i64 {
	return i64(rng.u64())
}

// int31 returns a pseudo random non-negative int of 31 bits.
pub fn (mut rng PRNG) int31() int {
	return int(rng.u32() & 0x7fffffff)
}

// int63 returns a pseudo random non-negative i64 of 63 bits.
pub fn (mut rng PRNG) int63() i64 {
	return i64(rng.u64() & 0x7fffffffffffffff)
}

// intn returns a pseudo random int from 0 to below `max`.
pub fn (mut rng PRNG) intn(max int) !int {
	if max <= 0 {
		return error('max has to be positive.')
	}
	return int(rng.u32n(u32(max))!)
}

// i32n returns a pseudo random i32 from 0 to below `max`.
pub fn (mut rng PRNG) i32n(max i32) !i32 {
	return i32(rng.intn(max)!)
}

// i64n returns a pseudo random i64 from 0 to below `max`.
pub fn (mut rng PRNG) i64n(max i64) !i64 {
	if max <= 0 {
		return error('max has to be positive.')
	}
	return i64(rng.u64n(u64(max))!)
}

// int_in_range returns a pseudo random int from `min` to below `max`.
pub fn (mut rng PRNG) int_in_range(min int, max int) !int {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + rng.intn(max - min)!
}

// i32_in_range returns a pseudo random i32 from `min` to below `max`.
pub fn (mut rng PRNG) i32_in_range(min i32, max i32) !i32 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + i32(rng.intn(max - min)!)
}

// i64_in_range returns a pseudo random i64 from `min` to below `max`.
pub fn (mut rng PRNG) i64_in_range(min i64, max i64) !i64 {
	if max <= min {
		return error('max must be greater than min')
	}
	return min + rng.i64n(max - min)!
}

// f32 returns a pseudo random f32 from 0 to below 1, of 23 random bits.
pub fn (mut rng PRNG) f32() f32 {
	return f32(f64(rng.u32() >> 9) * (1.0 / f64(u32(1) << 23)))
}

// f64 returns a pseudo random f64 from 0 to below 1, of 52 random bits.
pub fn (mut rng PRNG) f64() f64 {
	return f64(rng.u64() >> 12) * (1.0 / f64(u64(1) << 52))
}

// f32cp returns a pseudo random f32 from 0 to below 1, with all the
// precision of f32.
pub fn (mut rng PRNG) f32cp() f32 {
	mut x := rng.u32()
	mut exp := u32(126)
	mut mask := u32(1) << 31
	if x == 0 {
		x = rng.u32()
		exp -= 31
	}
	for x & mask != 0 {
		mask >>= 1
		exp--
	}
	if exp < 126 - 8 {
		x = rng.u32()
	}
	x = exp << 23 | (x >> 8) & ((u32(1) << 23) - 1)
	return unsafe { *(&f32(&x)) }
}

// f64cp returns a pseudo random f64 from 0 to below 1, with all the
// precision of f64.
pub fn (mut rng PRNG) f64cp() f64 {
	mut x := rng.u64()
	mut exp := u64(1022)
	mut mask := u64(1) << 63
	mut count := u64(0)
	if x == 0 {
		x = rng.u64()
		exp -= 31
	}
	for x & mask != 0 {
		mask >>= 1
		count++
	}
	exp -= count
	if count > 11 {
		x = rng.u64()
	}
	x = exp << 52 | (x & ((u64(1) << 52) - 1))
	return unsafe { *(&f64(&x)) }
}

// f32n returns a pseudo random f32 from 0 to below `max`.
pub fn (mut rng PRNG) f32n(max f32) !f32 {
	if max < 0 {
		return error('max has to be non-negative.')
	}
	return rng.f32() * max
}

// f64n returns a pseudo random f64 from 0 to below `max`.
pub fn (mut rng PRNG) f64n(max f64) !f64 {
	if max < 0 {
		return error('max has to be non-negative.')
	}
	return rng.f64() * max
}

// f32_in_range returns a pseudo random f32 from `min` to below `max`.
pub fn (mut rng PRNG) f32_in_range(min f32, max f32) !f32 {
	if max < min {
		return error('max must be greater than or equal to min')
	}
	return min + rng.f32n(max - min)!
}

// f64_in_range returns a pseudo random f64 from `min` to below `max`.
pub fn (mut rng PRNG) f64_in_range(min f64, max f64) !f64 {
	if max < min {
		return error('max must be greater than or equal to min')
	}
	return min + rng.f64n(max - min)!
}

const english_letters = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ'
const hex_chars = '0123456789abcdef'
const ascii_chars = '!"#$%&\'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ\\^_`abcdefghijklmnopqrstuvwxyz{|}~'
const ulid_encoding = '0123456789ABCDEFGHJKMNPQRSTVWXYZ'

// fill_buffer_from_set fills `buf` with pseudo random bytes of `charset`.
pub fn (mut rng PRNG) fill_buffer_from_set(charset string, mut buf []u8) {
	for i in 0 .. buf.len {
		buf[i] = charset[rng.u32() % u32(charset.len)]
	}
}

// string_from_set returns `len` pseudo random bytes of `charset`.
pub fn (mut rng PRNG) string_from_set(charset string, len int) string {
	if len <= 0 {
		return ''
	}
	mut buf := []u8{len: len}
	rng.fill_buffer_from_set(charset, mut buf)
	return buf.bytestr()
}

// string returns `len` pseudo random English letters.
pub fn (mut rng PRNG) string(len int) string {
	return rng.string_from_set(english_letters, len)
}

// hex returns `len` pseudo random lower case hexadecimal digits.
pub fn (mut rng PRNG) hex(len int) string {
	return rng.string_from_set(hex_chars, len)
}

// ascii returns `len` pseudo random printable ASCII characters.
pub fn (mut rng PRNG) ascii(len int) string {
	return rng.string_from_set(ascii_chars, len)
}

// ulid_at_millisecond returns a ULID of the time `unix_time_milli`.
pub fn (mut rng PRNG) ulid_at_millisecond(unix_time_milli u64) string {
	mut b := []u8{len: 26}
	mut t := unix_time_milli
	for i := 9; i >= 0; i-- {
		b[i] = ulid_encoding[int(t & 0x1f)]
		t >>= 5
	}
	mut x := rng.u64()
	for i in 10 .. 19 {
		b[i] = ulid_encoding[int(x & 0x1f)]
		x >>= 5
	}
	x = rng.u64()
	for i in 19 .. 26 {
		b[i] = ulid_encoding[int(x & 0x1f)]
		x >>= 5
	}
	return b.bytestr()
}

// ulid returns a ULID of the current time.
pub fn (mut rng PRNG) ulid() string {
	return rng.ulid_at_millisecond(u64(C.__v_glue_wall_time_ns() / 1_000_000))
}

// bernoulli returns true with the probability `p`.
pub fn (mut rng PRNG) bernoulli(p f64) !bool {
	if p < 0 || p > 1 {
		return error('${p} is not a valid probability value.')
	}
	return rng.f64() <= p
}

// binomial returns the number of successes of `n` trials of probability
// `p`.
pub fn (mut rng PRNG) binomial(n int, p f64) !int {
	if p < 0 || p > 1 {
		return error('${p} is not a valid probability value.')
	}
	mut count := 0
	for _ in 0 .. n {
		if rng.bernoulli(p)! {
			count++
		}
	}
	return count
}

// rand_log returns the natural logarithm of `a`, by the formula of
// fdlibm's log, as the official module computes it, so that its numbers
// are the same.
fn rand_log(a f64) f64 {
	mut f1, mut ki := math.frexp(a)
	if f1 < math.sqrt2 / 2 {
		f1 *= 2
		ki--
	}
	f := f1 - 1
	k := f64(ki)
	s := f / (2 + f)
	s2 := s * s
	s4 := s2 * s2
	t1 := s2 * (0.6666666666666735130 + s4 * (0.2857142874366239149 + s4 * (0.1818357216161805012 +
		s4 * 0.1479819860511658591)))
	t2 := s4 * (0.3999999999940941908 + s4 * (0.2222219843214978396 + s4 * 0.1531383769920937332))
	hfsq := 0.5 * f * f
	return k * 0.693147180369123816490 - ((hfsq - (s * (hfsq + t1 + t2) +
		k * 1.90821492927058770002e-10)) - f)
}

// rand_sqrt returns the square root of `a` by three Newton steps from a
// linear guess, as the official module computes it.
fn rand_sqrt(a f64) f64 {
	if a == 0 {
		return a
	}
	z, ex := math.frexp(a)
	mut x := 4.173075996388649989089e-1 + 5.9016206709064458299663e-1 * z
	if ex & 1 != 0 {
		x *= math.sqrt2
	}
	x = math.ldexp(x, ex >> 1)
	for _ in 0 .. 3 {
		x = 0.5 * (x + a / x)
	}
	return x
}

// exponential returns an exponentially distributed number of the rate
// `lambda`.  It panics if `lambda` is not positive.
pub fn (mut rng PRNG) exponential(lambda f64) f64 {
	if lambda <= 0 {
		panic('The rate (lambda) must be positive.')
	}
	return -rand_log(rng.f64()) / lambda
}

// normal_pair returns two normally distributed numbers, by the polar
// method.
pub fn (mut rng PRNG) normal_pair(conf NormalConfigStruct) !(f64, f64) {
	if conf.sigma <= 0 {
		return error('Standard deviation must be positive')
	}
	for {
		u := rng.f64_in_range(-1, 1) or { 0.0 }
		v := rng.f64_in_range(-1, 1) or { 0.0 }
		s := u * u + v * v
		if s >= 1 || s == 0 {
			continue
		}
		t := rand_sqrt(-2 * rand_log(s) / s)
		return conf.mu + conf.sigma * t * u, conf.mu + conf.sigma * t * v
	}
	return error('Implementation error. Please file an issue.')
}

// normal returns a normally distributed number.
pub fn (mut rng PRNG) normal(conf NormalConfigStruct) !f64 {
	x, _ := rng.normal_pair(conf)!
	return x
}

// internal_uuid returns the UUID of `version` of the bits of `r1` and
// `r2`.
fn internal_uuid(version u8, r1 u64, r2 u64) string {
	mut parts := [u16(r1 >> 48), u16(r1 >> 32), u16(r1 >> 16), u16(r1), u16(r2 >> 48),
		u16(r2 >> 32), u16(r2 >> 16), u16(r2)]
	parts[3] = parts[3] & 0x0fff | u16(version) << 12
	parts[4] = parts[4] & 0x3fff | 0x8000
	mut b := []u8{cap: 36}
	for i, p in parts {
		if i in [2, 3, 4, 5] {
			b << `-`
		}
		for sh in [12, 8, 4, 0] {
			b << hex_chars[int((p >> u16(sh)) & 0xf)]
		}
	}
	return b.bytestr()
}

// uuid_v4 returns a random UUID of version 4.
pub fn uuid_v4() string {
	mut r := rng()
	r1 := r.u64()
	r2 := r.u64()
	return internal_uuid(4, r1, r2)
}

// uuid_v7 returns a UUID of version 7, of the current time.
pub fn uuid_v7() string {
	mut r := rng()
	r1 := u64(C.__v_glue_wall_time_ns() / 1_000_000) << 16 | r.u16()
	return internal_uuid(7, r1, r.u64())
}

// UUIDSession gives UUIDs of version 7 that keep their order within a
// millisecond.
pub struct UUIDSession {
mut:
	counter u8
}

// new_uuid_v7_session returns a new UUIDSession.
pub fn new_uuid_v7_session() UUIDSession {
	return UUIDSession{}
}

// next returns the next UUID of the session.
pub fn (mut u UUIDSession) next() string {
	nanos := u64(C.__v_glue_wall_time_ns())
	millis := nanos / 1_000_000
	fraction := (nanos % 1_000_000) * 64 / 1_000_000
	r1 := millis << 16 | fraction << 6 | u64(u.counter & 0x3f)
	mut r := rng()
	u.counter++
	return internal_uuid(7, r1, r.u64())
}

// The functions of the module, which use the current generator.

// u8 is PRNG.u8 of the current generator.
pub fn u8() u8 {
	mut r := rng()
	return r.u8()
}

// u16 is PRNG.u16 of the current generator.
pub fn u16() u16 {
	mut r := rng()
	return r.u16()
}

// u32 is PRNG.u32 of the current generator.
pub fn u32() u32 {
	mut r := rng()
	return r.u32()
}

// u64 is PRNG.u64 of the current generator.
pub fn u64() u64 {
	mut r := rng()
	return r.u64()
}

// u32n is PRNG.u32n of the current generator.
pub fn u32n(max u32) !u32 {
	mut r := rng()
	return r.u32n(max)!
}

// u64n is PRNG.u64n of the current generator.
pub fn u64n(max u64) !u64 {
	mut r := rng()
	return r.u64n(max)!
}

// u32_in_range is PRNG.u32_in_range of the current generator.
pub fn u32_in_range(min u32, max u32) !u32 {
	mut r := rng()
	return r.u32_in_range(min, max)!
}

// u64_in_range is PRNG.u64_in_range of the current generator.
pub fn u64_in_range(min u64, max u64) !u64 {
	mut r := rng()
	return r.u64_in_range(min, max)!
}

// i8 is PRNG.i8 of the current generator.
pub fn i8() i8 {
	mut r := rng()
	return r.i8()
}

// i16 is PRNG.i16 of the current generator.
pub fn i16() i16 {
	mut r := rng()
	return r.i16()
}

// i32 is PRNG.i32 of the current generator.
pub fn i32() i32 {
	mut r := rng()
	return r.i32()
}

// int is PRNG.int of the current generator.
pub fn int() int {
	mut r := rng()
	return r.int()
}

// i64 is PRNG.i64 of the current generator.
pub fn i64() i64 {
	mut r := rng()
	return r.i64()
}

// int31 is PRNG.int31 of the current generator.
pub fn int31() int {
	mut r := rng()
	return r.int31()
}

// int63 is PRNG.int63 of the current generator.
pub fn int63() i64 {
	mut r := rng()
	return r.int63()
}

// i32n is PRNG.i32n of the current generator.
pub fn i32n(max i32) !i32 {
	mut r := rng()
	return r.i32n(max)!
}

// intn is PRNG.intn of the current generator.
pub fn intn(max int) !int {
	mut r := rng()
	return r.intn(max)!
}

// i64n is PRNG.i64n of the current generator.
pub fn i64n(max i64) !i64 {
	mut r := rng()
	return r.i64n(max)!
}

// int_in_range is PRNG.int_in_range of the current generator.
pub fn int_in_range(min int, max int) !int {
	mut r := rng()
	return r.int_in_range(min, max)!
}

// i32_in_range is PRNG.i32_in_range of the current generator.
pub fn i32_in_range(min i32, max i32) !i32 {
	mut r := rng()
	return r.i32_in_range(min, max)!
}

// i64_in_range is PRNG.i64_in_range of the current generator.
pub fn i64_in_range(min i64, max i64) !i64 {
	mut r := rng()
	return r.i64_in_range(min, max)!
}

// f32 is PRNG.f32 of the current generator.
pub fn f32() f32 {
	mut r := rng()
	return r.f32()
}

// f64 is PRNG.f64 of the current generator.
pub fn f64() f64 {
	mut r := rng()
	return r.f64()
}

// f32cp is PRNG.f32cp of the current generator.
pub fn f32cp() f32 {
	mut r := rng()
	return r.f32cp()
}

// f64cp is PRNG.f64cp of the current generator.
pub fn f64cp() f64 {
	mut r := rng()
	return r.f64cp()
}

// f32n is PRNG.f32n of the current generator.
pub fn f32n(max f32) !f32 {
	mut r := rng()
	return r.f32n(max)!
}

// f64n is PRNG.f64n of the current generator.
pub fn f64n(max f64) !f64 {
	mut r := rng()
	return r.f64n(max)!
}

// f32_in_range is PRNG.f32_in_range of the current generator.
pub fn f32_in_range(min f32, max f32) !f32 {
	mut r := rng()
	return r.f32_in_range(min, max)!
}

// f64_in_range is PRNG.f64_in_range of the current generator.
pub fn f64_in_range(min f64, max f64) !f64 {
	mut r := rng()
	return r.f64_in_range(min, max)!
}

// bytes is PRNG.bytes of the current generator.
pub fn bytes(bytes_needed int) ![]u8 {
	mut r := rng()
	return r.bytes(bytes_needed)!
}

// ulid is PRNG.ulid of the current generator.
pub fn ulid() string {
	mut r := rng()
	return r.ulid()
}

// ulid_at_millisecond is PRNG.ulid_at_millisecond of the current generator.
pub fn ulid_at_millisecond(unix_time_milli u64) string {
	mut r := rng()
	return r.ulid_at_millisecond(unix_time_milli)
}

// string_from_set is PRNG.string_from_set of the current generator.
pub fn string_from_set(charset string, len int) string {
	mut r := rng()
	return r.string_from_set(charset, len)
}

// string is PRNG.string of the current generator.
pub fn string(len int) string {
	mut r := rng()
	return r.string(len)
}

// hex is PRNG.hex of the current generator.
pub fn hex(len int) string {
	mut r := rng()
	return r.hex(len)
}

// ascii is PRNG.ascii of the current generator.
pub fn ascii(len int) string {
	mut r := rng()
	return r.ascii(len)
}

// bernoulli is PRNG.bernoulli of the current generator.
pub fn bernoulli(p f64) !bool {
	mut r := rng()
	return r.bernoulli(p)!
}

// binomial is PRNG.binomial of the current generator.
pub fn binomial(n int, p f64) !int {
	mut r := rng()
	return r.binomial(n, p)!
}

// exponential is PRNG.exponential of the current generator.
pub fn exponential(lambda f64) f64 {
	mut r := rng()
	return r.exponential(lambda)
}

// normal is PRNG.normal of the current generator.
pub fn normal(config NormalConfigStruct) !f64 {
	mut r := rng()
	return r.normal(config)!
}

// normal_pair is PRNG.normal_pair of the current generator.
pub fn normal_pair(config NormalConfigStruct) !(f64, f64) {
	mut r := rng()
	return r.normal_pair(config)!
}

// read fills `buf` with pseudo random bytes of the current generator.
pub fn read(mut buf []u8) {
	mut r := rng()
	r.read(mut buf)
}

// fill_buffer_from_set fills `buf` with pseudo random bytes of `charset`,
// of the current generator.
pub fn fill_buffer_from_set(charset string, mut buf []u8) {
	mut r := rng()
	r.fill_buffer_from_set(charset, mut buf)
}

// bool returns a pseudo random bool.
pub fn bool() bool {
	mut r := rng()
	return r.u64() & 1 == 1
}

// shuffle randomly permutes the elements of `a`, or of the range of
// `config`.
pub fn (mut rng PRNG) shuffle[T](mut a []T, config ShuffleConfigStruct) ! {
	config.validate_for(a)!
	end := if config.end == 0 { a.len } else { config.end }
	for i in config.start .. end - 1 {
		x := rng.int_in_range(i, end) or { i }
		a[i], a[x] = a[x], a[i]
	}
}

// shuffle_clone returns a shuffled copy of `a`.
pub fn (mut rng PRNG) shuffle_clone[T](a []T, config ShuffleConfigStruct) ![]T {
	mut res := a.clone()
	rng.shuffle[T](mut res, config)!
	return res
}

// choose returns `k` distinct pseudo random elements of `array`.
pub fn (mut rng PRNG) choose[T](array []T, k int) ![]T {
	n := array.len
	if k > n {
		return error('Cannot choose ${k} elements without replacement from a ${n}-element array.')
	}
	mut indices := []int{len: n, init: index}
	rng.shuffle[int](mut indices)!
	mut res := []T{cap: k}
	for i in 0 .. k {
		res << array[indices[i]]
	}
	return res
}

// element returns a pseudo random element of `array`.
pub fn (mut rng PRNG) element[T](array []T) !T {
	if array.len == 0 {
		return error('Cannot choose an element from an empty array.')
	}
	return array[rng.intn(array.len)!]
}

// sample returns `k` pseudo random elements of `array`, with repetition.
pub fn (mut rng PRNG) sample[T](array []T, k int) []T {
	mut res := []T{cap: k}
	for _ in 0 .. k {
		res << array[rng.intn(array.len) or { 0 }]
	}
	return res
}

// shuffle randomly permutes the elements of `a`, or of the range of
// `config`, with the current generator.
pub fn shuffle[T](mut a []T, config ShuffleConfigStruct) ! {
	mut r := rng()
	r.shuffle[T](mut a, config)!
}

// shuffle_clone returns a copy of `a` shuffled with the current generator.
pub fn shuffle_clone[T](a []T, config ShuffleConfigStruct) ![]T {
	mut r := rng()
	return r.shuffle_clone[T](a, config)!
}

// choose returns `k` distinct pseudo random elements of `array`, from the
// current generator.
pub fn choose[T](array []T, k int) ![]T {
	mut r := rng()
	return r.choose[T](array, k)!
}

// element returns a pseudo random element of `array`, from the current
// generator.
pub fn element[T](array []T) !T {
	mut r := rng()
	return r.element[T](array)!
}

// sample returns `k` pseudo random elements of `array`, with repetition,
// from the current generator.
pub fn sample[T](array []T, k int) []T {
	mut r := rng()
	return r.sample[T](array, k)
}
