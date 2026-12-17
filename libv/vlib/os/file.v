// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

fn C.__v_os_open(path string, flags int, perm int) int
fn C.__v_os_read(fd int, buf voidptr, n i64) i64
fn C.__v_os_write(fd int, buf voidptr, n i64) i64
fn C.__v_os_close(fd int) int
fn C.__v_os_lseek(fd int, offset i64, whence int) i64
fn C.__v_os_fsync(fd int) int

const o_read = 1
const o_write = 2
const o_append = 4
const o_create = 8
const o_trunc = 16
const o_excl = 32
const o_sync = 64
const o_nonblock = 128
const o_noctty = 256

// File is an open file.  Its operations are not buffered.
pub struct File {
mut:
	at_eof bool
pub:
	fd int = -1
pub mut:
	is_opened bool
}

// SeekMode is the origin of a seek.
pub enum SeekMode {
	start
	current
	end
}

fn open_fd(path string, flags int, perm int, what string) !File {
	fd := C.__v_os_open(path, flags, perm)
	if fd < 0 {
		return error_posix(msg: '${what} "${path}"')
	}
	return File{
		fd:        fd
		is_opened: true
	}
}

// open opens `path` for reading.
pub fn open(path string) !File {
	return open_fd(path, o_read, 0, 'failed to open file')
}

// create creates (or truncates) `path`, and opens it for writing.
pub fn create(path string) !File {
	return open_fd(path, o_write | o_create | o_trunc, 0o666, 'failed to open file')
}

// open_append opens `path` for appending, creating it if needed.
pub fn open_append(path string) !File {
	return open_fd(path, o_write | o_create | o_append, 0o666, 'failed to create(append) file')
}

// open_file opens `path` with a C fopen style `mode`: r, w (write, create,
// truncate), a (append, create), + (also read or write), x (with w or a:
// the file must not exist), s (synchronous), n (nonblocking), c (no
// controlling terminal) and b (ignored).  `options[0]` gives the
// permissions of new files.
pub fn open_file(path string, mode string, options ...int) !File {
	mut read := false
	mut write := false
	mut flags := 0
	for m in mode {
		match m {
			`w` {
				write = true
				flags |= o_create | o_trunc
			}
			`a` {
				write = true
				flags |= o_create | o_append
			}
			`r` {
				read = true
			}
			`s` {
				flags |= o_sync
			}
			`n` {
				flags |= o_nonblock
			}
			`c` {
				flags |= o_noctty
			}
			`x` {
				flags |= o_create | o_excl
			}
			`+` {
				read = true
				write = true
			}
			else {}
		}
	}
	if flags & o_excl != 0 && !mode.contains_any('wa') {
		return error('os.open_file: mode `x` must be combined with `w` or `a`')
	}
	if mode == 'r+' {
		read = true
		write = true
		flags = 0
	}
	if write {
		flags |= o_write
	}
	if read || !write {
		flags |= o_read
	}
	perm := if options.len > 0 { options[0] } else { 0o666 }
	fd := C.__v_os_open(path, flags, perm)
	if fd < 0 {
		return error_posix()
	}
	return File{
		fd:        fd
		is_opened: true
	}
}

// stdin returns the standard input.
pub fn stdin() File {
	return File{
		fd:        0
		is_opened: true
	}
}

// stdout returns the standard output.
pub fn stdout() File {
	return File{
		fd:        1
		is_opened: true
	}
}

// stderr returns the standard error.
pub fn stderr() File {
	return File{
		fd:        2
		is_opened: true
	}
}

// fd returns the file descriptor of `f`.
pub fn (f &File) fd() int {
	return f.fd
}

// close closes the file.
pub fn (mut f File) close() {
	if !f.is_opened {
		return
	}
	f.is_opened = false
	C.__v_os_close(f.fd)
}

// set_eof records whether a read reached the end of the file, as the C
// library's FILE does, also for the methods that do not change `f`.
fn (f &File) set_eof(v bool) {
	unsafe {
		mut m := &File(f)
		m.at_eof = v
	}
}

// eof reports whether a read reached the end of the file.
pub fn (f &File) eof() bool {
	return f.at_eof
}

// write writes all of `buf`, and returns its length.
pub fn (mut f File) write(buf []u8) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	if buf.len == 0 {
		return 0
	}
	f.write_full_buffer(buf.data, uint(buf.len))!
	return buf.len
}

// write_string writes all of `s`, and returns its length.
pub fn (mut f File) write_string(s string) !int {
	unsafe { f.write_full_buffer(s.str, uint(s.len))! }
	return s.len
}

// writeln writes `s` and a newline, and returns the number of bytes
// written.
pub fn (mut f File) writeln(s string) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	n := f.write_string(s)!
	f.write_string('\n')!
	return n + 1
}

// read reads up to buf.len bytes into `buf`, and returns how many it read.
// At the end of the file, and for an empty `buf`, it returns Eof.
pub fn (f &File) read(mut buf []u8) !int {
	if !f.is_opened {
		return error_file_not_opened()
	}
	if buf.len == 0 {
		return Eof{}
	}
	n := C.__v_os_read(f.fd, buf.data, buf.len)
	if n < 0 {
		e := C.__v_os_errno()
		return NotExpected{
			cause: 'unexpected error from read: ${posix_get_error_msg(e)}'
			code:  e
		}
	}
	if n == 0 {
		f.set_eof(true)
		return Eof{}
	}
	return int(n)
}

// read_bytes reads up to `size` bytes from the start of the file.
pub fn (f &File) read_bytes(size int) []u8 {
	return f.read_bytes_at(size, 0)
}

// read_all reads everything that is left in the file.
pub fn (f &File) read_all() ![]u8 {
	mut res := []u8{cap: 4096}
	mut buf := []u8{len: 65536}
	for {
		n := C.__v_os_read(f.fd, buf.data, buf.len)
		if n < 0 {
			return last_error()
		}
		if n == 0 {
			f.set_eof(true)
			break
		}
		unsafe { res.push_many(buf.data, int(n)) }
	}
	return res
}

// read_line reads a line, without its newline, or returns an error at the
// end of the file.
pub fn (f &File) read_line() !string {
	mut line := []u8{}
	mut c := u8(0)
	for {
		n := C.__v_os_read(f.fd, &c, 1)
		if n < 0 {
			return last_error()
		}
		if n == 0 {
			f.set_eof(true)
			if line.len == 0 {
				return error('end of file')
			}
			break
		}
		if c == `\n` {
			break
		}
		line << c
	}
	if line.len > 0 && line[line.len - 1] == `\r` {
		line.delete_last()
	}
	return line.bytestr()
}

// seek moves the file position to `pos` relative to `mode`.
pub fn (mut f File) seek(pos i64, mode SeekMode) ! {
	if !f.is_opened {
		return error_file_not_opened()
	}
	if C.__v_os_lseek(f.fd, pos, int(mode)) < 0 {
		return error(posix_get_error_msg(C.__v_os_errno()))
	}
	f.at_eof = false
}

// tell returns the file position.
pub fn (f &File) tell() !i64 {
	if !f.is_opened {
		return error_file_not_opened()
	}
	r := C.__v_os_lseek(f.fd, 0, 1)
	if r < 0 {
		return error(posix_get_error_msg(C.__v_os_errno()))
	}
	return r
}

// flush does nothing: the operations of File are not buffered.
pub fn (mut f File) flush() {
}

// sync writes the data of the file to its storage.
pub fn (mut f File) sync() {
	C.__v_os_fsync(f.fd)
}

// read_file returns the contents of the file `path`.
pub fn read_file(path string) !string {
	mut f := open(path)!
	defer {
		f.close()
	}
	data := f.read_all()!
	return data.bytestr()
}

// read_bytes returns the contents of the file `path`.
pub fn read_bytes(path string) ![]u8 {
	mut f := open(path)!
	defer {
		f.close()
	}
	return f.read_all()!
}

// read_lines returns the lines of the file `path`, which \n, \r and \r\n
// end.
pub fn read_lines(path string) ![]string {
	data := read_bytes(path)!
	mut lines := []string{}
	mut start := 0
	mut i := 0
	for i < data.len {
		c := data[i]
		if c == `\n` || c == `\r` {
			lines << data[start..i].bytestr()
			if c == `\r` && i + 1 < data.len && data[i + 1] == `\n` {
				i++
			}
			start = i + 1
		}
		i++
	}
	if start < data.len {
		lines << data[start..].bytestr()
	}
	return lines
}

// write_file writes `text` to the file `path`, replacing its contents.
pub fn write_file(path string, text string) ! {
	mut f := create(path)!
	defer {
		f.close()
	}
	f.write_string(text)!
}

// write_file_array writes the elements of the array `buffer` to the file
// `path`, replacing its contents.
pub fn write_file_array(path string, buffer array) ! {
	mut f := create(path)!
	defer {
		f.close()
	}
	unsafe { f.write_full_buffer(buffer.data, uint(buffer.len * buffer.element_size))! }
}

// write_bytes is write_file_array.
pub fn write_bytes(path string, bytes []u8) ! {
	write_file_array(path, bytes)!
}

// append_file appends `text` to the file `path`.
pub fn append_file(path string, text string) ! {
	mut f := open_append(path)!
	defer {
		f.close()
	}
	f.write_string(text)!
}

// input prints `prompt` and returns the line the user types.
pub fn input(prompt string) string {
	res := input_opt(prompt) or { return '<EOF>' }
	return res
}

// input_opt prints `prompt` and returns the line the user types, without
// its newline, or none at the end of the input.
pub fn input_opt(prompt string) ?string {
	print(prompt)
	flush()
	res := get_raw_line()
	if res.len > 0 {
		return res.trim_right('\r\n')
	}
	return none
}

// get_line returns a line of the standard input, without its newline.
pub fn get_line() string {
	return get_raw_line().trim_right('\r\n')
}

// get_lines returns the lines of the standard input, without blanks at
// their ends, until an empty line or the end of the input.
pub fn get_lines() []string {
	mut res := []string{}
	for {
		line := get_line()
		if line.len <= 0 {
			break
		}
		res << line.trim_space()
	}
	return res
}

// get_lines_joined returns the lines get_lines returns, joined.
pub fn get_lines_joined() string {
	return get_lines().join('')
}

// get_raw_line returns a line of the standard input, with its newline if
// it has one, or '' at the end of the input.
pub fn get_raw_line() string {
	mut line := []u8{cap: 128}
	mut c := u8(0)
	for {
		if C.__v_os_read(0, &c, 1) != 1 {
			break
		}
		line << c
		if c == `\n` {
			break
		}
	}
	return line.bytestr()
}
