// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

// write_full_buffer writes the `buffer_len` bytes at `buffer`.
@[unsafe]
pub fn (mut f File) write_full_buffer(buffer voidptr, buffer_len uint) ! {
	if buffer_len == 0 {
		return
	}
	if !f.is_opened {
		return error_file_not_opened()
	}
	mut done := u64(0)
	for done < u64(buffer_len) {
		n := C.__v_os_write(f.fd, unsafe { &u8(buffer) + done }, i64(u64(buffer_len) - done))
		if n < 0 {
			return error(posix_get_error_msg(C.__v_os_errno()))
		}
		if n == 0 {
			return error('Failed to write')
		}
		done += u64(n)
	}
}

// write_to writes `buf` at the position `pos`, and then moves to the end
// of the file.
pub fn (mut f File) write_to(pos u64, buf []u8) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	f.seek(i64(pos), .start) or {}
	unsafe { f.write_full_buffer(buf.data, uint(buf.len))! }
	f.seek(0, .end) or {}
	return buf.len
}

// write_ptr writes the `size` bytes at `data`, and returns `size`, or 0 if
// it failed.
@[unsafe]
pub fn (mut f File) write_ptr(data voidptr, size int) int {
	unsafe {
		f.write_full_buffer(data, uint(size)) or { return 0 }
	}
	return size
}

// write_ptr_at is write_ptr at the position `pos`, after which it moves
// to the end of the file.
@[unsafe]
pub fn (mut f File) write_ptr_at(data voidptr, size int, pos u64) int {
	f.seek(i64(pos), .start) or {}
	unsafe {
		f.write_full_buffer(data, uint(size)) or { return 0 }
	}
	f.seek(0, .end) or {}
	return size
}

// fill reads up to `n` bytes into `ptr`, as many as there are, like C's
// fread: it returns Eof when there is none at the end of the file.
fn (f &File) fill(ptr voidptr, n int) !int {
	mut done := 0
	for done < n {
		r := C.__v_os_read(f.fd, unsafe { &u8(ptr) + done }, n - done)
		if r < 0 {
			if done > 0 {
				break
			}
			return error('file read error')
		}
		if r == 0 {
			f.set_eof(true)
			break
		}
		done += int(r)
	}
	if done == 0 && n > 0 {
		return Eof{}
	}
	return done
}

fn (f &File) seek_start(pos u64) {
	C.__v_os_lseek(f.fd, i64(pos), 0)
	f.set_eof(false)
}

// read_bytes_at reads up to `size` bytes at the position `pos`.
pub fn (f &File) read_bytes_at(size int, pos u64) []u8 {
	mut arr := []u8{len: size}
	n := f.read_bytes_into(pos, mut arr) or { return [] }
	return arr[0..n]
}

// read_bytes_with_newline reads into `buf` up to and including a newline,
// or until `buf` is full or the file ends, and returns the number of bytes
// read.
pub fn (f &File) read_bytes_with_newline(mut buf []u8) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	if buf.len == 0 {
		return error('read_bytes_with_newline: `buf.len` == 0')
	}
	mut n := 0
	mut c := u8(0)
	for n < buf.len {
		r := C.__v_os_read(f.fd, &c, 1)
		if r < 0 {
			return error('file read error')
		}
		if r == 0 {
			f.set_eof(true)
			return n
		}
		buf[n] = c
		n++
		if c == `\n` {
			return n
		}
	}
	return n
}

// read_bytes_into reads up to buf.len bytes at the position `pos` into
// `buf`.
pub fn (f &File) read_bytes_into(pos u64, mut buf []u8) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	if buf.len == 0 {
		return error('read_bytes_into: `buf.len` == 0')
	}
	f.seek_start(pos)
	return f.fill(buf.data, buf.len)!
}

// read_from reads up to buf.len bytes at the position `pos` into `buf`.
pub fn (f &File) read_from(pos u64, mut buf []u8) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	if buf.len == 0 {
		return 0
	}
	f.seek_start(pos)
	return f.fill(buf.data, buf.len)!
}

// read_into_ptr reads up to `max_size` bytes into `ptr`.
@[unsafe: gvc]
pub fn (f &File) read_into_ptr(ptr &u8, max_size int) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	return f.fill(ptr, max_size)!
}

// reopen opens `path` with the fopen style `mode` as the file: its file
// descriptor then refers to `path`.
pub fn (mut f File) reopen(path string, mode string) ! {
	mut nf := open_file(path, mode) or { return error('Failed to reopen file "${path}"') }
	if f.is_opened {
		if C.__v_os_dup2(nf.fd, f.fd) < 0 {
			nf.close()
			return error('Failed to reopen file "${path}"')
		}
		nf.close()
		f.at_eof = false
	} else {
		f = nf
	}
}

fn C.__v_issue_compatible() bool

// check_bytes_make checks that any bytes make a T: not one with references,
// which a file cannot give.  The official module reads them all the same.
fn check_bytes_make[T]() ! {
	if isreftype(T) && !C.__v_issue_compatible() {
		return error('os: a `${T.name}` read from a file would have references that refer to nothing')
	}
}

// normalize makes the bools in `t`, which any byte was read into, true or
// false.
fn normalize[T](mut t T) {
	$if T is bool {
		t = unsafe { *(&u8(&t)) } != 0
	} $else $if T is $array_fixed {
		for mut x in t {
			normalize(mut x)
		}
	} $else $if T is $struct {
		$for field in T.fields {
			$if field.typ is bool {
				normalize(mut t.$(field.name))
			} $else $if field.typ is $struct {
				normalize(mut t.$(field.name))
			} $else $if field.typ is $array_fixed {
				normalize(mut t.$(field.name))
			}
		}
	}
}

// read_struct reads a T into `t`.
pub fn (mut f File) read_struct[T](mut t T) ! {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := int(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	check_bytes_make[T]()!
	n := f.fill(unsafe { voidptr(&t) }, tsize)!
	normalize(mut t)
	if n != tsize {
		return error_with_code('incomplete struct read', n)
	}
}

// read_struct_at reads a T into `t` at the position `pos`, and then moves
// to the end of the file.
pub fn (mut f File) read_struct_at[T](mut t T, pos u64) ! {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := int(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	check_bytes_make[T]()!
	f.seek(i64(pos), .start) or {}
	n := f.fill(unsafe { voidptr(&t) }, tsize)!
	f.seek(0, .end) or {}
	normalize(mut t)
	if n != tsize {
		return error_with_code('incomplete struct read', n)
	}
}

// read_raw reads a T.
pub fn (mut f File) read_raw[T]() !T {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := int(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	check_bytes_make[T]()!
	mut t := T{}
	n := f.fill(unsafe { voidptr(&t) }, tsize)!
	if n != tsize {
		return error_with_code('incomplete struct read', n)
	}
	normalize(mut t)
	return t
}

// read_raw_at reads a T at the position `pos`, and then moves to the end
// of the file.
pub fn (mut f File) read_raw_at[T](pos u64) !T {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := int(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	check_bytes_make[T]()!
	mut t := T{}
	f.seek(i64(pos), .start)!
	n := f.fill(unsafe { voidptr(&t) }, tsize)!
	f.seek(0, .end)!
	if n != tsize {
		return error_with_code('incomplete struct read', n)
	}
	normalize(mut t)
	return t
}

// write_struct writes the T at `t`.
pub fn (mut f File) write_struct[T](t &T) ! {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := int(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	unsafe { f.write_full_buffer(t, uint(tsize))! }
}

// write_struct_at writes the T at `t` at the position `pos`, and then
// moves to the end of the file.
pub fn (mut f File) write_struct_at[T](t &T, pos u64) ! {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := uint(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	f.seek(i64(pos), .start) or {}
	unsafe { f.write_full_buffer(t, tsize)! }
	f.seek(0, .end) or {}
}

// write_raw writes the T at `t`.
pub fn (mut f File) write_raw[T](t &T) ! {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := uint(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	unsafe { f.write_full_buffer(t, tsize)! }
}

// write_raw_at writes the T at `t` at the position `pos`, and then moves
// to the end of the file.
pub fn (mut f File) write_raw_at[T](t &T, pos u64) ! {
	if !f.is_opened {
		return error_file_not_opened()
	}
	tsize := uint(sizeof(T))
	if tsize == 0 {
		return error_size_of_type_0()
	}
	f.seek(i64(pos), .start)!
	unsafe { f.write_full_buffer(t, tsize)! }
	f.seek(0, .end)!
}

fn swap_u16(x u16) u16 {
	return (x >> 8) | (x << 8)
}

fn swap_u32(x u32) u32 {
	return (x >> 24) | ((x >> 8) & 0xff00) | ((x << 8) & 0xff0000) | (x << 24)
}

fn swap_u64(x u64) u64 {
	return u64(swap_u32(u32(x >> 32))) | (u64(swap_u32(u32(x))) << 32)
}

// swap_bytes reverses the bytes of an integer; an int, like in the
// official module, as an i32.
fn swap_bytes[T](input T) T {
	$if T is u8 {
		return input
	} $else $if T is i8 {
		return input
	} $else $if T is u16 {
		return swap_u16(input)
	} $else $if T is u32 {
		return swap_u32(input)
	} $else $if T is u64 {
		return swap_u64(input)
	} $else $if T is i16 {
		return i16(swap_u16(u16(input)))
	} $else $if T is i32 {
		return i32(swap_u32(u32(input)))
	} $else $if T is int {
		return i32(swap_u32(u32(input)))
	} $else $if T is i64 {
		return i64(swap_u64(u64(input)))
	} $else {
		panic('type is not supported: ' + typeof[T]().str())
	}
}

fn (mut f File) write_value[T](v T, label string) ! {
	mut x := v
	n := C.__v_os_write(f.fd, unsafe { voidptr(&x) }, sizeof(T))
	if n < 0 {
		return error(posix_get_error_msg(C.__v_os_errno()))
	}
	if n == 0 {
		return error(label)
	}
}

fn (mut f File) read_value[T](label string) !T {
	mut x := T(0)
	n := C.__v_os_read(f.fd, unsafe { voidptr(&x) }, sizeof(T))
	if n < 0 {
		return error(posix_get_error_msg(C.__v_os_errno()))
	}
	if n < i64(sizeof(T)) {
		f.at_eof = true
		return error(label)
	}
	return x
}

// write_le writes `data` in little endian order.
pub fn (mut f File) write_le[T](data T) ! {
	mut v := data
	$if big_endian {
		v = swap_bytes(v)
	}
	f.write_value(v, 'fwrite')!
}

// write_be writes `data` in big endian order.
pub fn (mut f File) write_be[T](data T) ! {
	mut v := data
	$if little_endian {
		v = swap_bytes(v)
	}
	f.write_value(v, 'fwrite')!
}

// read_le reads a T in little endian order.
pub fn (mut f File) read_le[T]() !T {
	v := f.read_value[T]('fread')!
	$if big_endian {
		return swap_bytes(v)
	}
	return v
}

// read_be reads a T in big endian order.
pub fn (mut f File) read_be[T]() !T {
	v := f.read_value[T]('fread')!
	$if little_endian {
		return swap_bytes(v)
	}
	return v
}

// write_u8 writes the byte `b`.
pub fn (mut f File) write_u8(b u8) ! {
	f.write_value(b, 'fwrite')!
}

// read_u8 reads a byte.
pub fn (mut f File) read_u8() !u8 {
	return f.read_value[u8]('fread')!
}

// FileBufferMode is the buffering of a C FILE.
pub enum FileBufferMode {
	fully_buffered = 0 // characters are written in blocks
	line_buffered  = 1 // characters are written at each newline
	not_buffered   = 2 // characters are written at once
}

// setvbuf is accepted for compatibility: the operations of File are not
// buffered.  It returns 0.
@[unsafe]
pub fn (mut f File) setvbuf(buffer &char, mode FileBufferMode, size uint) int {
	return 0
}

// set_buffer is accepted for compatibility: the operations of File are
// not buffered.  It returns 0.
pub fn (mut f File) set_buffer(mut buffer []u8, mode FileBufferMode) int {
	return 0
}

// set_line_buffered is accepted for compatibility: the operations of File
// are not buffered.
pub fn (mut f File) set_line_buffered() {
}

// set_unbuffered does nothing: the operations of File are not buffered.
pub fn (mut f File) set_unbuffered() {
}

// read_file_array returns the contents of the file `path` as an array of
// T, or an empty array.
pub fn read_file_array[T](path string) []T {
	tsize := int(sizeof(T))
	check_bytes_make[T]() or { panic(err) }
	data := read_bytes(path) or { return []T{} }
	n := if tsize > 0 { data.len / tsize } else { 0 }
	mut res := []T{len: n}
	if n > 0 {
		unsafe { vmemcpy(res.data, data.data, n * tsize) }
		for mut x in res {
			normalize(mut x)
		}
	}
	return res
}
