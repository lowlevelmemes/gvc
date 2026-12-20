// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module strings provides string builders and string utility functions.
module strings

// Builder accumulates bytes efficiently, to make a string at the end.
pub type Builder = []u8

// new_builder returns a new Builder with room for `initial_size` bytes.
pub fn new_builder(initial_size int) Builder {
	mut res := Builder([]u8{cap: initial_size})
	// No slice shares its storage, which it frees when it grows.
	unsafe { res.flags.set(.noslices) }
	return res
}

// write_u8 appends the byte `data`.
@[inline]
pub fn (mut b Builder) write_u8(data u8) {
	b << data
}

// write_byte appends the byte `data`.
@[inline]
pub fn (mut b Builder) write_byte(data u8) {
	b << data
}

// write_rune appends the UTF-8 encoding of `r`.
pub fn (mut b Builder) write_rune(r rune) {
	s := r.str()
	unsafe { b.push_many(s.str, s.len) }
}

// write_runes appends the UTF-8 encodings of `runes`.
pub fn (mut b Builder) write_runes(runes []rune) {
	for r in runes {
		b.write_rune(r)
	}
}

// write_string appends the string `s`.
@[inline]
pub fn (mut b Builder) write_string(s string) {
	if s.len == 0 {
		return
	}
	unsafe { b.push_many(s.str, s.len) }
}

// write_string2 appends the strings `s1` and `s2`.
pub fn (mut b Builder) write_string2(s1 string, s2 string) {
	b.write_string(s1)
	b.write_string(s2)
}

// writeln appends the string `s` and a newline.
pub fn (mut b Builder) writeln(s string) {
	b.write_string(s)
	b << `\n`
}

// writeln2 appends the strings `s1` and `s2`, and a newline.
pub fn (mut b Builder) writeln2(s1 string, s2 string) {
	b.write_string(s1)
	b.write_string(s2)
	b << `\n`
}

// write appends the bytes of `data`, and returns their number.
pub fn (mut b Builder) write(data []u8) !int {
	if data.len == 0 {
		return 0
	}
	unsafe { b.push_many(data.data, data.len) }
	return data.len
}

// write_ptr appends `len` bytes from `ptr`.
@[unsafe]
pub fn (mut b Builder) write_ptr(ptr &u8, len int) {
	if len == 0 {
		return
	}
	unsafe { b.push_many(ptr, len) }
}

// write_decimal appends the decimal representation of `n`.
pub fn (mut b Builder) write_decimal(n i64) {
	b.write_string(n.str())
}

// write_u_decimal appends the decimal representation of `n`.
pub fn (mut b Builder) write_u_decimal(n u64) {
	b.write_string(n.str())
}

// write_repeated_rune appends the UTF-8 encoding of `r` `count` times.
pub fn (mut b Builder) write_repeated_rune(r rune, count int) {
	if count <= 0 {
		return
	}
	s := r.str()
	b.ensure_cap(b.len + count * s.len)
	for _ in 0 .. count {
		unsafe { b.push_many(s.str, s.len) }
	}
}

// fits returns whether `n` more bytes fit in the builder without
// allocating: in its capacity, and in storage of its own.
fn (b &Builder) fits(n int) bool {
	// The flags of a slice, F_SLICE of the run time.
	return n <= b.cap - b.len && b.flags & 2 == 0
}

// try_write_string appends `s` and returns true if it fits in the spare
// capacity of the builder, which never allocates; otherwise it returns
// false and leaves the builder as it is.
pub fn (mut b Builder) try_write_string(s string) bool {
	if s.len == 0 {
		return true
	}
	if !b.fits(s.len) {
		return false
	}
	unsafe { b.push_many(s.str, s.len) }
	return true
}

// try_write appends `data` and returns true if it fits in the spare
// capacity of the builder, which never allocates; otherwise it returns
// false and leaves the builder as it is.
pub fn (mut b Builder) try_write(data []u8) bool {
	if data.len == 0 {
		return true
	}
	if !b.fits(data.len) {
		return false
	}
	unsafe { b.push_many(data.data, data.len) }
	return true
}

// grow_len makes the builder `n` bytes longer, with zero bytes.
pub fn (mut b Builder) grow_len(n int) {
	if n <= 0 {
		return
	}
	b.ensure_cap(b.len + n)
	for _ in 0 .. n {
		b << 0
	}
}

// swap exchanges the contents of the builder and `other`.
pub fn (mut b Builder) swap(mut other Builder) {
	tmp := b
	b = other
	other = tmp
}

// transfer_to appends the contents of the builder to `target`, and
// empties the builder: an empty `target` takes the builder's storage.
pub fn (mut b Builder) transfer_to(mut target Builder) {
	if b.len == 0 || voidptr(&b) == voidptr(&target) {
		return
	}
	if target.len == 0 {
		b.swap(mut target)
		b.clear()
		return
	}
	unsafe { target.push_many(b.data, b.len) }
	b.clear()
}

// IndentParam configures Builder.indent.
@[params]
pub struct IndentParam {
pub mut:
	block_start    rune = `{` // Opens a block, one level deeper.
	block_end      rune = `}` // Closes a block.
	indent_char    rune = ` ` // What indentation is made of.
	indent_count   int  = 4 // indent_char per level.
	starting_level int // The level of the first line.
}

fn C.__v_issue_compatible() bool

// indent appends `s` laid out by its blocks: the indentation it has at the
// start of its lines is replaced by `param.indent_count` of
// `param.indent_char` per level, a line break follows the start of a
// block and precedes its end, but an empty block stays as it is, and what
// is in quotes, '' or "", is left alone.
pub fn (mut b Builder) indent(s string, param IndentParam) {
	// The official library takes each byte for a rune of its own.
	as_runes := C.__v_issue_compatible()
	mut level := param.starting_level
	mut quote := u8(0)
	mut line_start := true
	for i := 0; i < s.len; i++ {
		c := s[i]
		if as_runes && c >= 0x80 && !line_start {
			b.write_rune(rune(c))
			continue
		}
		if quote != 0 {
			b.write_u8(c)
			if c == quote && s[i - 1] != `\\` {
				quote = 0
			}
			continue
		}
		is_quote := c == `'` || c == `"`
		if !is_quote && rune(c) == param.block_end
			&& rune(c) != param.block_start {
			if level > 0 {
				level--
			}
			if !line_start {
				b.write_u8(`\n`)
			}
			b.write_repeated_rune(param.indent_char, level * param.indent_count)
			line_start = false
			b.write_u8(c)
			continue
		}
		if !is_quote && rune(c) != param.block_start
			&& (c == ` ` || c == `\t` || c == `\r` || c == `\n`) {
			if !line_start {
				b.write_u8(c)
			}
			if c == `\n` {
				line_start = true
			}
			continue
		}
		if line_start {
			b.write_repeated_rune(param.indent_char, level * param.indent_count)
			line_start = false
		}
		if as_runes && c >= 0x80 {
			b.write_rune(rune(c))
			continue
		}
		b.write_u8(c)
		if is_quote {
			quote = c
		} else if rune(c) == param.block_start {
			if i + 1 < s.len && rune(s[i + 1]) == param.block_end {
				b.write_u8(s[i + 1])
				i++
			} else {
				level++
				b.write_u8(`\n`)
				line_start = true
			}
		}
	}
}

// drain_builder appends the contents of `other` and empties it.
pub fn (mut b Builder) drain_builder(mut other Builder, other_new_cap int) {
	if other.len > 0 {
		unsafe { b.push_many(other.data, other.len) }
	}
	other = new_builder(other_new_cap)
}

// byte_at returns the byte at index `n`.  It panics if there is none.
@[inline]
pub fn (b &Builder) byte_at(n int) u8 {
	if n < 0 || n >= b.len {
		panic('Builder.byte_at: index ${n} out of range (len ${b.len})')
	}
	return unsafe { (&[]u8(b))[n] }
}

// last_n returns the last `n` bytes as a string.
pub fn (b &Builder) last_n(n int) string {
	if n > b.len {
		return ''
	}
	return b.spart(b.len - n, n)
}

// after returns the bytes from index `n` on, as a string.
pub fn (b &Builder) after(n int) string {
	if n >= b.len {
		return ''
	}
	return b.spart(n, b.len - n)
}

// spart returns `n` bytes from index `start_pos` as a string.  It panics if
// the builder does not have them.
pub fn (b &Builder) spart(start_pos int, n int) string {
	if start_pos < 0 || n < 0 || start_pos > b.len - n {
		panic('Builder.spart: ${n} bytes at ${start_pos} out of range (len ${b.len})')
	}
	unsafe {
		mut x := malloc_noscan(n + 1)
		vmemcpy(x, &u8(b.data) + start_pos, n)
		x[n] = 0
		return tos(x, n)
	}
}

// cut_last removes the last `n` bytes and returns them as a string.
pub fn (mut b Builder) cut_last(n int) string {
	cut_pos := b.len - n
	res := b.spart(cut_pos, n)
	b.trim(cut_pos)
	return res
}

// cut_to removes the bytes from index `pos` on and returns them.
pub fn (mut b Builder) cut_to(pos int) string {
	if pos > b.len {
		return ''
	}
	return b.cut_last(b.len - pos)
}

// go_back removes the last `n` bytes.
pub fn (mut b Builder) go_back(n int) {
	b.trim(b.len - n)
}

// go_back_to removes the bytes from index `pos` on.
pub fn (mut b Builder) go_back_to(pos int) {
	b.trim(pos)
}

// clear empties the builder, keeping its capacity.
fn (mut b Builder) clear() {
	b.trim(0)
}

// ensure_cap grows the capacity of the builder to at least `n` bytes.
pub fn (mut b Builder) ensure_cap(n int) {
	if n <= b.cap {
		return
	}
	b.grow_cap(n - b.cap)
}

// str returns the contents of the builder as a string, and empties it.
pub fn (mut b Builder) str() string {
	s := []u8(b).bytestr()
	b.trim(0)
	return s
}

// reuse_as_plain_u8_array returns the builder as a []u8, which shares its
// storage: the builder must not be used after it.
@[unsafe]
pub fn (mut b Builder) reuse_as_plain_u8_array() []u8 {
	unsafe { b.flags.clear(.noslices) }
	return *b
}

// free frees the memory of the builder.
@[unsafe]
pub fn (mut b Builder) free() {
	b = new_builder(0)
}
