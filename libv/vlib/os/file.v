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

// File is an open file.  Its operations are not buffered.
pub struct File {
mut:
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

fn open_fd(path string, flags int, perm int) !File {
	fd := C.__v_os_open(path, flags, perm)
	if fd < 0 {
		return path_error('failed to open file', '"${path}"')
	}
	return File{
		fd:        fd
		is_opened: true
	}
}

// open opens `path` for reading.
pub fn open(path string) !File {
	return open_fd(path, o_read, 0)
}

// create creates (or truncates) `path`, and opens it for writing.
pub fn create(path string) !File {
	return open_fd(path, o_write | o_create | o_trunc, 0o666)
}

// open_append opens `path` for appending, creating it if needed.
pub fn open_append(path string) !File {
	return open_fd(path, o_write | o_create | o_append, 0o666)
}

// open_file opens `path` with a C fopen style `mode` (r, w, a, r+, w+,
// a+, with an optional b) and the permissions `options[0]` for new files.
pub fn open_file(path string, mode string, options ...int) !File {
	m := mode.replace('b', '')
	flags := match m {
		'r' { o_read }
		'w' { o_write | o_create | o_trunc }
		'a' { o_write | o_create | o_append }
		'r+' { o_read | o_write }
		'w+' { o_read | o_write | o_create | o_trunc }
		'a+' { o_read | o_write | o_create | o_append }
		else { return error('invalid file mode `${mode}`') }
	}
	perm := if options.len > 0 { options[0] } else { 0o666 }
	return open_fd(path, flags, perm)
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

// write writes `buf`, and returns the number of bytes written.
pub fn (mut f File) write(buf []u8) !int {
	if !f.is_opened {
		return error('file is not opened')
	}
	n := C.__v_os_write(f.fd, buf.data, buf.len)
	if n < 0 {
		return last_error()
	}
	return int(n)
}

// write_string writes `s`, and returns the number of bytes written.
pub fn (mut f File) write_string(s string) !int {
	if !f.is_opened {
		return error('file is not opened')
	}
	n := C.__v_os_write(f.fd, s.str, s.len)
	if n < 0 {
		return last_error()
	}
	return int(n)
}

// writeln writes `s` and a newline, and returns the number of bytes
// written.
pub fn (mut f File) writeln(s string) !int {
	n := f.write_string(s)!
	f.write_string('\n')!
	return n + 1
}

// write_u8 writes the byte `b`.
pub fn (mut f File) write_u8(b u8) ! {
	mut x := b
	if C.__v_os_write(f.fd, &x, 1) != 1 {
		return last_error()
	}
}

// read reads up to buf.len bytes into `buf`, and returns how many it read.
// It returns an error at the end of the file.
pub fn (f &File) read(mut buf []u8) !int {
	if buf.len == 0 {
		return 0
	}
	n := C.__v_os_read(f.fd, buf.data, buf.len)
	if n < 0 {
		return last_error()
	}
	if n == 0 {
		return error('end of file')
	}
	return int(n)
}

// read_bytes reads up to `size` bytes.
pub fn (f &File) read_bytes(size int) []u8 {
	mut buf := []u8{len: size}
	n := C.__v_os_read(f.fd, buf.data, size)
	if n <= 0 {
		return []u8{}
	}
	return buf[..int(n)]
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
	if C.__v_os_lseek(f.fd, pos, int(mode)) < 0 {
		return last_error()
	}
}

// tell returns the file position.
pub fn (f &File) tell() !i64 {
	r := C.__v_os_lseek(f.fd, 0, 1)
	if r < 0 {
		return last_error()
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

// read_lines returns the lines of the file `path`.
pub fn read_lines(path string) ![]string {
	s := read_file(path)!
	mut lines := s.split_into_lines()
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

// write_file_array writes `buffer` to the file `path`, replacing its
// contents.
pub fn write_file_array(path string, buffer []u8) ! {
	mut f := create(path)!
	defer {
		f.close()
	}
	f.write(buffer)!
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

// input_opt prints `prompt` and returns the line the user types, or none
// at the end of the input.
pub fn input_opt(prompt string) ?string {
	if prompt != '' {
		print(prompt)
	}
	f := stdin()
	line := f.read_line() or { return none }
	return line
}

// get_line returns a line of the standard input, without its newline.
pub fn get_line() string {
	f := stdin()
	return f.read_line() or { '' }
}

// get_lines returns the lines of the standard input.
pub fn get_lines() []string {
	mut res := []string{}
	f := stdin()
	for {
		line := f.read_line() or { break }
		res << line
	}
	return res
}

// get_lines_joined returns the standard input, as one string.
pub fn get_lines_joined() string {
	return get_lines().join('\n')
}

// get_raw_line returns a line of the standard input, with its newline.
pub fn get_raw_line() string {
	f := stdin()
	line := f.read_line() or { return '' }
	return line + '\n'
}
