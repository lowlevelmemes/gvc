// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

fn C.__v_glue_write(fd i32, buf voidptr, len usize)
fn C.__v_input_char() int
fn C.__v_getpid() u64
fn C.__v_gettid() u64
fn C.__v_strerror(errnum i32) &char
fn C.__v_alloc_uncollectable(size int) voidptr

// int_min returns the smaller of `a` and `b`.
pub fn int_min(a int, b int) int {
	return if a < b { a } else { b }
}

// int_max returns the larger of `a` and `b`.
pub fn int_max(a int, b int) int {
	return if a > b { a } else { b }
}

// The floating point helpers are left out with -Dnofloat.
$if !nofloat ? {
	// f32_abs returns the absolute value of `a`.
	pub fn f32_abs(a f32) f32 {
		return if a < 0 { -a } else { a }
	}

	// f64_abs returns the absolute value of `a`.
	pub fn f64_abs(a f64) f64 {
		return if a < 0 { -a } else { a }
	}

	// f32_min returns the smaller of `a` and `b`.
	pub fn f32_min(a f32, b f32) f32 {
		return if a < b { a } else { b }
	}

	// f32_max returns the larger of `a` and `b`.
	pub fn f32_max(a f32, b f32) f32 {
		return if a > b { a } else { b }
	}

	// f64_min returns the smaller of `a` and `b`.
	pub fn f64_min(a f64, b f64) f64 {
		return if a < b { a } else { b }
	}

	// f64_max returns the larger of `a` and `b`.
	pub fn f64_max(a f64, b f64) f64 {
		return if a > b { a } else { b }
	}

	// eq_epsilon returns whether `a` and `b` are equal within 4 times the
	// precision of f32, relative to the larger one if it is above 1.
	pub fn (a f32) eq_epsilon(b f32) bool {
		hi := f32_max(f32_abs(a), f32_abs(b))
		delta := f32_abs(a - b)
		// FLT_EPSILON, 2^-23.
		eps := f32(1.1920928955078125e-07)
		if hi > 1.0 {
			return delta <= hi * (4 * eps)
		}
		return (1 / (4 * eps)) * delta <= hi
	}

	// eq_epsilon returns whether `a` and `b` are equal within 4 times the
	// precision of f64, relative to the larger one if it is above 1.
	pub fn (a f64) eq_epsilon(b f64) bool {
		hi := f64_max(f64_abs(a), f64_abs(b))
		delta := f64_abs(a - b)
		// DBL_EPSILON, 2^-52.
		eps := 2.220446049250313e-16
		if hi > 1.0 {
			return delta <= hi * (4 * eps)
		}
		return (1 / (4 * eps)) * delta <= hi
	}
}

// repeat returns `count` copies of the byte `b` as a string.
pub fn (b u8) repeat(count int) string {
	if count <= 0 {
		return ''
	}
	return []u8{len: count, init: b}.bytestr()
}

// repeat returns `count` copies of the rune `c` as a string.
pub fn (c rune) repeat(count int) string {
	if count <= 0 {
		return ''
	}
	return c.str().repeat(count)
}

// to_title returns the title case of `c`: its upper case, but for the
// Latin letters that are pairs, whose title case is a capital and a small
// letter.
pub fn (c rune) to_title() rune {
	match c {
		0x1c4...0x1c6 { return 0x1c5 }
		0x1c7...0x1c9 { return 0x1c8 }
		0x1ca...0x1cc { return 0x1cb }
		0x1f1...0x1f3 { return 0x1f2 }
		else { return c.to_upper() }
	}
}

// hex returns `r` in lower case hexadecimal.
pub fn (r rune) hex() string {
	return u32(r).hex()
}

// hex returns `c` in lower case hexadecimal.
pub fn (c char) hex() string {
	return u8(c).hex()
}

// hex2 returns `n` in lower case hexadecimal, after `0x`.
pub fn (n int) hex2() string {
	return '0x' + n.hex()
}

// hex_full returns the address `p` in 16 hexadecimal digits.
pub fn (p voidptr) hex_full() string {
	return u64(p).hex_full()
}

// ptr_str returns the address `ptr` in hexadecimal, without leading zeros.
pub fn ptr_str(ptr voidptr) string {
	return u64(ptr).hex()
}

// str_escaped returns `b` as V writes it in a rune literal, or in
// hexadecimal after `0x` if it is not printable.
pub fn (b u8) str_escaped() string {
	return match b {
		0 { r'`\0`' }
		7 { r'`\a`' }
		8 { r'`\b`' }
		9 { r'`\t`' }
		10 { r'`\n`' }
		11 { r'`\v`' }
		12 { r'`\f`' }
		13 { r'`\r`' }
		27 { r'`\e`' }
		32...126 { b.ascii_str() }
		else { '0x' + b.hex() }
	}
}

// utf8_char_len returns the length of the UTF-8 sequence that the byte `b`
// starts, or 1 for a byte that starts none.
pub fn utf8_char_len(b u8) int {
	return match b >> 4 {
		0xc, 0xd { 2 }
		0xe { 3 }
		0xf { 4 }
		else { 1 }
	}
}

// utf8_str_len returns the length of `s` in bytes.
pub fn utf8_str_len(s string) int {
	return s.len
}

// utf32_decode_to_buffer writes the UTF-8 encoding of `code` to `buf`, and
// returns its length, 1 to 4; a code that is no Unicode scalar value is
// written as U+FFFD.
@[unsafe]
pub fn utf32_decode_to_buffer(code u32, mut buf &u8) int {
	c := if (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff { u32(0xfffd) } else { code }
	unsafe {
		if c < 0x80 {
			buf[0] = u8(c)
			return 1
		}
		if c < 0x800 {
			buf[0] = u8(0xc0 | c >> 6)
			buf[1] = u8(0x80 | c & 0x3f)
			return 2
		}
		if c < 0x10000 {
			buf[0] = u8(0xe0 | c >> 12)
			buf[1] = u8(0x80 | (c >> 6) & 0x3f)
			buf[2] = u8(0x80 | c & 0x3f)
			return 3
		}
		buf[0] = u8(0xf0 | c >> 18)
		buf[1] = u8(0x80 | (c >> 12) & 0x3f)
		buf[2] = u8(0x80 | (c >> 6) & 0x3f)
		buf[3] = u8(0x80 | c & 0x3f)
	}
	return 4
}

// utf32_to_str_no_malloc writes the UTF-8 encoding of `code` to `buf`,
// with a 0 after it, and returns it as a string that uses `buf`.
@[unsafe]
pub fn utf32_to_str_no_malloc(code u32, mut buf &u8) string {
	unsafe {
		n := utf32_decode_to_buffer(code, mut buf)
		buf[n] = 0
		return tos(buf, n)
	}
}

// utf32_to_str returns the UTF-8 encoding of `code`.
pub fn utf32_to_str(code u32) string {
	mut buf := [5]u8{}
	n := unsafe { utf32_decode_to_buffer(code, mut &buf[0]) }
	return buf[..n].bytestr()
}

// utf8_decode returns the rune of the UTF-8 sequence at `b[i..]` and its
// length, or U+FFFD and 1 for an invalid one: one that is cut short, too
// long for its code point, or a surrogate.
fn utf8_decode(b string, i int) (rune, int) {
	c := b[i]
	if c < 0x80 {
		return rune(c), 1
	}
	n := if c >= 0xc2 && c < 0xe0 {
		2
	} else if c >= 0xe0 && c < 0xf0 {
		3
	} else if c >= 0xf0 && c < 0xf5 {
		4
	} else {
		0
	}
	if n == 0 || i + n > b.len {
		return rune(0xfffd), 1
	}
	// The second byte, whose range rules out overlong forms, surrogates
	// and code points above U+10FFFF.
	lo, hi := match c {
		0xe0 { u8(0xa0), u8(0xbf) }
		0xed { u8(0x80), u8(0x9f) }
		0xf0 { u8(0x90), u8(0xbf) }
		0xf4 { u8(0x80), u8(0x8f) }
		else { u8(0x80), u8(0xbf) }
	}
	if b[i + 1] < lo || b[i + 1] > hi {
		return rune(0xfffd), 1
	}
	mut r := rune(c & (u8(0x7f) >> u8(n)))
	for k in 1 .. n {
		if b[i + k] & 0xc0 != 0x80 {
			return rune(0xfffd), 1
		}
		r = r << 6 | rune(b[i + k] & 0x3f)
	}
	return r, n
}

// utf8_to_utf32 returns the code point of the UTF-8 sequence of `b`, of at
// most four bytes: U+FFFD if it is no valid sequence, 0 if it is empty.
pub fn (b []u8) utf8_to_utf32() !rune {
	if b.len > 4 {
		return error('attempted to decode too many bytes, utf-8 is limited to four bytes maximum')
	}
	if b.len == 0 {
		return rune(0)
	}
	r, n := utf8_decode(b.bytestr(), 0)
	return if n == b.len { r } else { rune(0xfffd) }
}

// byterune returns the code point of the UTF-8 sequence of `b`.
pub fn (b []u8) byterune() !rune {
	return b.utf8_to_utf32()!
}

// vbytes returns the `len` bytes at `data` as an array, which uses them.
@[unsafe]
pub fn (data voidptr) vbytes(len int) []u8 {
	return unsafe { (&u8(data)).vbytes(len) }
}

// vbytes returns the `len` bytes at `data` as an array, which uses them.
@[unsafe]
pub fn (data &u8) vbytes(len int) []u8 {
	mut a := []u8{}
	unsafe {
		a.data = data
		a.len = len
		a.cap = len
	}
	return a
}

// vstrlen returns the length of the C string `s`.
@[unsafe]
pub fn vstrlen(s &u8) int {
	return unsafe { int(C.strlen(&char(s))) }
}

// vstrlen_char returns the length of the C string `s`.
@[unsafe]
pub fn vstrlen_char(s &char) int {
	return unsafe { int(C.strlen(s)) }
}

// tos4 returns the C string `s` as a string that uses it, or '' for a
// null pointer.
@[unsafe]
pub fn tos4(s &u8) string {
	if s == unsafe { nil } {
		return ''
	}
	return unsafe { tos(s, vstrlen(s)) }
}

// tos5 returns the C string `s` as a string that uses it, or '' for a
// null pointer.
@[unsafe]
pub fn tos5(s &char) string {
	return unsafe { tos4(&u8(s)) }
}

// memdup_noscan returns a copy of the `sz` bytes at `src`, which holds no
// pointers for the garbage collector to follow.
@[unsafe]
pub fn memdup_noscan(src voidptr, sz int) voidptr {
	unsafe {
		mem := malloc_noscan(if sz > 0 { sz } else { 1 })
		vmemcpy(mem, src, sz)
		return mem
	}
}

// malloc_uncollectable returns `n` bytes of zeroed memory, which the
// garbage collector scans but never frees.
@[unsafe]
pub fn malloc_uncollectable(n int) &u8 {
	if n < 0 {
		panic('malloc_uncollectable(${n}): negative size')
	}
	return unsafe { &u8(C.__v_alloc_uncollectable(n)) }
}

// memdup_uncollectable returns a copy of the `sz` bytes at `src`, which
// the garbage collector scans but never frees.
@[unsafe]
pub fn memdup_uncollectable(src voidptr, sz int) voidptr {
	unsafe {
		mem := malloc_uncollectable(if sz > 0 { sz } else { 1 })
		vmemcpy(mem, src, sz)
		return mem
	}
}

// v_getpid returns the identifier of the process, or 0 in a freestanding
// program.
pub fn v_getpid() u64 {
	return C.__v_getpid()
}

// v_gettid returns the identifier of the thread, or 0 in a freestanding
// program.
pub fn v_gettid() u64 {
	return C.__v_gettid()
}

// print_character writes the byte `ch` to the standard output, and
// returns it.
pub fn print_character(ch u8) int {
	C.__v_glue_write(1, &ch, 1)
	return ch
}

// input_character returns the next byte of the standard input, or -1 at
// its end.
pub fn input_character() int {
	return C.__v_input_char()
}

// input_rune returns the next rune of the standard input, or none at its
// end.
pub fn input_rune() ?rune {
	c := input_character()
	if c <= 0 {
		return none
	}
	n := utf8_char_len(u8(c))
	mut b := [u8(c)]
	for _ in 1 .. n {
		d := input_character()
		if d < 0 {
			break
		}
		b << u8(d)
	}
	return b.utf8_to_utf32() or { return none }
}

// flush_stdout writes what the standard output holds back: nothing, as
// gvc's run time writes it at once.
pub fn flush_stdout() {}

// flush_stderr writes what the standard error holds back: nothing, as
// gvc's run time writes it at once.
pub fn flush_stderr() {}

// unbuffer_stdout makes the standard output unbuffered, which it already
// is with gvc's run time.
pub fn unbuffer_stdout() {}

// c_error_number_str returns the message of the C error number `errnum`.
pub fn c_error_number_str(errnum int) string {
	p := C.__v_strerror(errnum)
	if p == unsafe { nil } {
		return 'error ${errnum}'
	}
	return unsafe { cstring_to_vstring(p) }
}

// panic_n panics with `s` followed by `number1`.
@[noreturn]
pub fn panic_n(s string, number1 i64) {
	panic(s + number1.str())
}

// panic_n2 panics with `s` followed by `number1` and `number2`.
@[noreturn]
pub fn panic_n2(s string, number1 i64, number2 i64) {
	panic(s + number1.str() + ', ' + number2.str())
}

// panic_error_number panics with `basestr` followed by the message of the
// C error number `errnum`.
@[noreturn]
pub fn panic_error_number(basestr string, errnum int) {
	panic(basestr + c_error_number_str(errnum))
}

// panic_option_not_set panics for an option that is none.
@[noreturn]
pub fn panic_option_not_set(s string) {
	panic('option not set (' + s + ')')
}

// panic_result_not_set panics for a result that is an error.
@[noreturn]
pub fn panic_result_not_set(s string) {
	panic('result not set (' + s + ')')
}
