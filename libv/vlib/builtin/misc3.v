// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

fn C.__v_print_backtrace(skip int) bool
fn C.__v_map_clone(m voidptr) voidptr
fn C.__v_gc_weak_new(target voidptr) voidptr
fn C.__v_gc_weak_get(cell voidptr) voidptr

// vcalloc_heap allocates `n` zeroed bytes from the heap, which the
// garbage collector scans for pointers; nil for 0 bytes.
@[unsafe: gvc]
pub fn vcalloc_heap(n int) &u8 {
	if n < 0 {
		panic('vcalloc_heap: negative size ${n}')
	}
	if n == 0 {
		return unsafe { nil }
	}
	return unsafe { &u8(C.__v_alloc(n)) }
}

// vcalloc_heap_nothrow is vcalloc_heap, which returns nil for a negative
// size.
@[unsafe: gvc]
pub fn vcalloc_heap_nothrow(n int) &u8 {
	if n <= 0 {
		return unsafe { nil }
	}
	return unsafe { &u8(C.__v_alloc(n)) }
}

// vfree_heap frees memory of vcalloc_heap.
@[unsafe]
pub fn vfree_heap(ptr voidptr) {
	C.__v_free(ptr)
}

// memdup_align returns a copy of the `sz` bytes at `src`, at an address
// that is a multiple of `align`, a power of two.
@[unsafe]
pub fn memdup_align(src voidptr, sz int, align int) voidptr {
	if sz < 0 {
		panic('memdup_align: negative size ${sz}')
	}
	if sz == 0 {
		return vcalloc(1)
	}
	a := if align < 1 { 1 } else { align }
	// The garbage collector keeps a block alive through pointers into it.
	base := u64(C.__v_alloc(sz + a - 1))
	unsafe {
		p := voidptr((base + u64(a) - 1) & ~(u64(a) - 1))
		return vmemcpy(p, src, sz)
	}
}

// print_backtrace_skipping_top_frames prints the functions that called the
// caller, without the first `xskipframes` of them, and reports whether it
// could.
pub fn print_backtrace_skipping_top_frames(xskipframes int) bool {
	return C.__v_print_backtrace(xskipframes)
}

// vcurrent_hash returns the version of the compiler, as @VCURRENTHASH.
pub fn vcurrent_hash() string {
	return @VCURRENTHASH
}

// panic_lasterr panics with `base` and the last error, which is unknown.
@[noreturn]
pub fn panic_lasterr(base string) {
	panic(base + ' unknown')
}

// GCWeakReference refers to an object of the garbage collector without
// keeping it alive.
pub struct GCWeakReference {
	cell voidptr
}

// gc_weak_reference returns a weak reference to `target`, the start of an
// object of the garbage collector, or none when there is no garbage
// collector.
@[unsafe]
pub fn gc_weak_reference(target voidptr) ?GCWeakReference {
	if target == unsafe { nil } {
		return none
	}
	cell := C.__v_gc_weak_new(target)
	if cell == unsafe { nil } {
		return none
	}
	return GCWeakReference{
		cell: cell
	}
}

// get returns the object, or nil once the garbage collector freed it.
pub fn (reference GCWeakReference) get() voidptr {
	if reference.cell == unsafe { nil } {
		return unsafe { nil }
	}
	return C.__v_gc_weak_get(reference.cell)
}

// InputRuneIterator iterates over the runes of the standard input.
pub struct InputRuneIterator {}

// next returns the next rune of the standard input, or none at its end.
pub fn (mut self InputRuneIterator) next() ?rune {
	return input_rune()
}

// input_rune_iterator returns an iterator over the runes of the standard
// input, for `for r in input_rune_iterator() {`.
pub fn input_rune_iterator() InputRuneIterator {
	return InputRuneIterator{}
}

// map_clone_sharing_keys stores in the map at `dest` a copy of the map at
// `src`, whose keys share their memory with those of `src`.
@[unsafe]
pub fn map_clone_sharing_keys(dest voidptr, src voidptr) {
	unsafe {
		mut d := &voidptr(dest)
		*d = C.__v_map_clone(*(&voidptr(src)))
	}
}

// reuse_data_as_string returns a string of the bytes of `buffer`, which
// it shares with it.
@[unsafe]
pub fn reuse_data_as_string(buffer []u8) string {
	return unsafe {
		string{
			str:    buffer.data
			len:    buffer.len
			is_lit: 1
		}
	}
}

// reuse_string_as_data returns an array of the bytes of `s`, which it
// shares with it.
@[unsafe]
pub fn reuse_string_as_data(s string) []u8 {
	return unsafe { s.str.vbytes(s.len) }
}

// vstring_literal returns a string of the zero terminated bytes at `bp`,
// which it shares with them and never frees.
@[unsafe]
pub fn (bp &u8) vstring_literal() string {
	return unsafe {
		string{
			str:    bp
			len:    vstrlen(bp)
			is_lit: 1
		}
	}
}

// vstring_literal_with_len returns a string of the `len` bytes at `bp`,
// which it shares with them and never frees.
@[unsafe]
pub fn (bp &u8) vstring_literal_with_len(len int) string {
	return unsafe {
		string{
			str:    bp
			len:    len
			is_lit: 1
		}
	}
}

// vstring_literal returns a string of the zero terminated bytes at `cp`,
// which it shares with them and never frees.
@[unsafe]
pub fn (cp &char) vstring_literal() string {
	return unsafe {
		string{
			str:    &u8(cp)
			len:    vstrlen_char(cp)
			is_lit: 1
		}
	}
}

// vstring_literal_with_len returns a string of the `len` bytes at `cp`,
// which it shares with them and never frees.
@[unsafe]
pub fn (cp &char) vstring_literal_with_len(len int) string {
	return unsafe {
		string{
			str:    &u8(cp)
			len:    len
			is_lit: 1
		}
	}
}

// free frees memory allocated with malloc.
@[unsafe]
pub fn (data &u8) free() {
	C.__v_free(data)
}

fn compare_lower_strings(a &string, b &string) int {
	aa := a.to_lower()
	bb := b.to_lower()
	return compare_strings(&aa, &bb)
}

fn compare_strings_by_len(a &string, b &string) int {
	return if a.len < b.len {
		-1
	} else if a.len > b.len {
		1
	} else {
		0
	}
}

// sort_ignore_case sorts the strings, ignoring the case of letters.
pub fn (mut s []string) sort_ignore_case() {
	s.sort_with_compare(compare_lower_strings)
}

// sort_by_len sorts the strings by their lengths, shortest first.
pub fn (mut s []string) sort_by_len() {
	s.sort_with_compare(compare_strings_by_len)
}

// ToWideConfig are the options of string.to_wide.
@[params]
pub struct ToWideConfig {
pub:
	from_ansi bool // for Windows only
}

// to_wide returns the runes of `_str` as zero terminated 16-bit units, as
// the official module does outside Windows: each rune cut to 16 bits.
pub fn (_str string) to_wide(param ToWideConfig) &u16 {
	runes := _str.runes()
	unsafe {
		mut res := &u16(vcalloc_noscan((runes.len + 1) * 2))
		for i, r in runes {
			res[i] = u16(r)
		}
		res[runes.len] = 0
		return res
	}
}

// string_from_wide returns the zero terminated UTF-16 `_wstr` as a
// string.
@[unsafe]
pub fn string_from_wide(_wstr &u16) string {
	mut n := 0
	for unsafe { _wstr[n] } != 0 {
		n++
	}
	return unsafe { string_from_wide2(_wstr, n) }
}

// string_from_wide2 returns the `len` UTF-16 units at `_wstr` as a string,
// in WTF-8: unpaired surrogates are kept, as three bytes each.
@[unsafe]
pub fn string_from_wide2(_wstr &u16, len int) string {
	mut b := []u8{cap: len * 3}
	mut i := 0
	for i < len {
		first := unsafe { _wstr[i] }
		mut c := u32(first)
		if first >= 0xd800 && first <= 0xdbff && i + 1 < len {
			second := unsafe { _wstr[i + 1] }
			if second >= 0xdc00 && second <= 0xdfff {
				c = 0x10000 + ((u32(first) - 0xd800) << 10) + (u32(second) - 0xdc00)
				i++
			}
		}
		i++
		if c < 0x80 {
			b << u8(c)
		} else if c < 0x800 {
			b << u8(0xc0 | (c >> 6))
			b << u8(0x80 | (c & 0x3f))
		} else if c < 0x10000 {
			b << u8(0xe0 | (c >> 12))
			b << u8(0x80 | ((c >> 6) & 0x3f))
			b << u8(0x80 | (c & 0x3f))
		} else {
			b << u8(0xf0 | (c >> 18))
			b << u8(0x80 | ((c >> 12) & 0x3f))
			b << u8(0x80 | ((c >> 6) & 0x3f))
			b << u8(0x80 | (c & 0x3f))
		}
	}
	return b.bytestr()
}

// wide_to_ansi returns the zero terminated UTF-16 `_wstr` as zero
// terminated bytes: in UTF-8 outside Windows.
@[unsafe: gvc]
pub fn wide_to_ansi(_wstr &u16) []u8 {
	s := unsafe { string_from_wide(_wstr) }
	mut res := s.bytes()
	res << 0
	return res
}

// string_to_ansi_not_null_terminated returns the bytes of `_str` in the
// ANSI code page of Windows, without a zero at their end: its UTF-8 bytes
// outside Windows, the runes cut to 16 bits as to_wide does.
pub fn string_to_ansi_not_null_terminated(_str string) []u8 {
	mut res := unsafe { wide_to_ansi(_str.to_wide()) }
	if res.len > 0 {
		res.delete_last()
	}
	return res
}

// ArrayFlags are the flags of an array, its `flags` field, as in the
// official builtin module.  Of them, gvc's run time heeds nogrow, which
// makes an array panic rather than grow, nofree, which makes free() leave
// it as it is, noscan_data, which says that its elements contain no
// pointers, and is_slice, which says that its elements belong to another
// array.  Only unsafe code changes them.
@[flag]
pub enum ArrayFlags {
	noslices
	noshrink
	nogrow
	nofree
	managed
	noscan_data
	is_slice
}

// FnExitCb is a function that at_exit registers.
pub type FnExitCb = fn ()

fn C.__v_at_exit(cb FnExitCb) i32

// at_exit registers `cb` to be called when the program exits, by exit() or
// by returning from main, after the functions registered after it.  A
// function registered more than once is called once for each time.
pub fn at_exit(cb FnExitCb) ! {
	res := C.__v_at_exit(cb)
	if res == min_i32 {
		return error('at_exit not implemented with -freestanding')
	}
	if res != 0 {
		return error_with_code('at_exit failed', res)
	}
}

// error_sentinel is an error that is no new allocation, for the paths of
// errors whose message does not matter: its message is `error`.
pub const error_sentinel = IError(&MessageError{
	msg: 'error'
})

fn C.__v_gc_get_warn_proc() FnGC_WarnCB
fn C.__v_gc_set_warn_proc(cb FnGC_WarnCB)

// gc_get_warn_proc returns the function that prints the warnings of the
// garbage collector.
pub fn gc_get_warn_proc() FnGC_WarnCB {
	return C.__v_gc_get_warn_proc()
}

// gc_set_warn_proc makes `cb` print the warnings of the garbage collector;
// without one, it does nothing.
pub fn gc_set_warn_proc(cb FnGC_WarnCB) {
	C.__v_gc_set_warn_proc(cb)
}

// VContext is the context of a V program, as in the official builtin
// module.
pub struct VContext {
	allocator int
}

// split_once returns the parts of `s` before and after the first `delim`,
// or none if there is no `delim` in it.
pub fn (s string) split_once(delim string) ?(string, string) {
	parts := s.split_nth(delim, 2)
	if parts.len != 2 {
		return none
	}
	return parts[0], parts[1]
}

// rsplit_once returns the parts of `s` before and after the last `delim`,
// or none if there is no `delim` in it.
pub fn (s string) rsplit_once(delim string) ?(string, string) {
	parts := s.rsplit_nth(delim, 2)
	if parts.len != 2 {
		return none
	}
	return parts[1], parts[0]
}

// trim_indexes returns where `s` begins and ends without the bytes of
// `cutset` at its ends, for `s[left..right]`: 0 and 0 if it has nothing
// else.
pub fn (s string) trim_indexes(cutset string) (int, int) {
	mut left := 0
	mut right := s.len - 1
	mut more := true
	for left < s.len && right >= 0 && more {
		more = false
		if cutset.index_u8(s[left]) >= 0 {
			left++
			more = true
		}
		if cutset.index_u8(s[right]) >= 0 {
			right--
			more = true
		}
		if left > right {
			return 0, 0
		}
	}
	return left, right + 1
}

// WrapConfig are the options of string.wrap: the width of the lines, and
// what ends them.
@[params]
pub struct WrapConfig {
pub:
	width int    = 80
	end   string = '\n'
}

// wrap returns the words of `s`, separated by single spaces, in lines of
// at most `config.width` bytes, but for longer words, which `config.end`
// ends.
pub fn (s string) wrap(config WrapConfig) string {
	if config.width <= 0 {
		return ''
	}
	words := s.fields()
	if words.len == 0 {
		return ''
	}
	mut out := []u8{cap: s.len}
	out << words[0].bytes()
	mut left := config.width - words[0].len
	for word in words[1..] {
		if word.len + 1 > left {
			out << config.end.bytes()
			left = config.width - word.len
		} else {
			out << ` `
			left -= word.len + 1
		}
		out << word.bytes()
	}
	return out.bytestr()
}
