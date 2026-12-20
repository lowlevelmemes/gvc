// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

fn C.__v_os_fd_pending(fd int) int
fn C.__v_os_dup(fd int) int
fn C.__v_os_dup2(fd1 int, fd2 int) int
fn C.__v_os_pipe(fds &i32) int
fn C.__v_os_mkfifo(path string, mode u32) int
fn C.__v_os_fstat_full(fd int, f &i64) int
fn C.__v_os_is_fifo_mode(mode i64) int
fn C.__v_os_mmap(path string, len u64, write int, create int, size &u64, err &int) voidptr
fn C.__v_os_munmap(addr voidptr, len u64) int
fn C.__v_os_msync(addr voidptr, len u64) int
fn C.__v_os_signal(sig int, handler voidptr, err &int) voidptr
fn C.__v_os_block_signals(sigs voidptr, n int)
fn C.__v_os_fopen(path string, mode string) voidptr
fn C.__v_os_fileno(f voidptr) int
fn C.__v_thread_id() u64

// fd_close closes the file descriptor `fd`.
pub fn fd_close(fd int) int {
	if fd == -1 {
		return 0
	}
	return C.__v_os_close(fd)
}

// fd_write writes all of `s` to the file descriptor `fd`.
pub fn fd_write(fd int, s string) {
	if fd == -1 {
		return
	}
	mut done := 0
	for done < s.len {
		n := C.__v_os_write(fd, unsafe { s.str + done }, s.len - done)
		if n <= 0 {
			return
		}
		done += int(n)
	}
}

// fd_slurp reads the file descriptor `fd` to its end, in chunks.
pub fn fd_slurp(fd int) []string {
	mut res := []string{}
	if fd == -1 {
		return res
	}
	for {
		s, n := fd_read(fd, 4096)
		if n <= 0 {
			break
		}
		res << s
	}
	return res
}

// fd_read reads up to `maxbytes` bytes from the file descriptor `fd`, and
// returns them and their number, 0 at the end, or -1.
pub fn fd_read(fd int, maxbytes int) (string, int) {
	if fd == -1 {
		return '', 0
	}
	mut buf := []u8{len: maxbytes}
	n := C.__v_os_read(fd, buf.data, maxbytes)
	if n <= 0 {
		return '', int(n)
	}
	return buf[..int(n)].bytestr(), int(n)
}

// fd_is_pending reports whether reading from `fd` would not wait.
pub fn fd_is_pending(fd int) bool {
	if fd < 0 {
		return false
	}
	return C.__v_os_fd_pending(fd) != 0
}

// fd_dup duplicates the file descriptor `fd`.
pub fn fd_dup(fd int) int {
	return C.__v_os_dup(fd)
}

// fd_dup2 makes `fd2` a duplicate of `fd1`.
pub fn fd_dup2(fd1 int, fd2 int) int {
	return C.__v_os_dup2(fd1, fd2)
}

// Pipe is a pipe: what is written to write_fd can be read from read_fd.
@[noinit]
pub struct Pipe {
pub mut:
	read_fd  int = -1
	write_fd int = -1
}

// pipe creates a pipe.
pub fn pipe() !Pipe {
	mut fds := [2]i32{}
	if C.__v_os_pipe(&fds[0]) == -1 {
		return error('Failed to create pipe')
	}
	return Pipe{
		read_fd:  int(fds[0])
		write_fd: int(fds[1])
	}
}

// close closes both ends of the pipe.
pub fn (mut p Pipe) close() {
	if p.read_fd != -1 {
		fd_close(p.read_fd)
		p.read_fd = -1
	}
	if p.write_fd != -1 {
		fd_close(p.write_fd)
		p.write_fd = -1
	}
}

// read reads from the pipe into `buffer`, and returns the number of bytes
// read.
pub fn (p &Pipe) read(mut buffer []u8) !int {
	n := C.__v_os_read(p.read_fd, buffer.data, buffer.len)
	if n == -1 {
		return error('Read failed')
	}
	return int(n)
}

// write writes `buffer` to the pipe, and returns the number of bytes
// written.
pub fn (p &Pipe) write(buffer []u8) !int {
	n := C.__v_os_write(p.write_fd, buffer.data, buffer.len)
	if n == -1 {
		return error('Write failed')
	}
	return int(n)
}

// write_string writes `s` to the pipe, and returns the number of bytes
// written.
pub fn (p &Pipe) write_string(s string) !int {
	n := C.__v_os_write(p.write_fd, s.str, s.len)
	if n == -1 {
		return error('Write failed')
	}
	return int(n)
}

// slurp closes the write end of the pipe, reads the pipe to its end, and
// closes it.
pub fn (mut p Pipe) slurp() []string {
	fd_close(p.write_fd)
	p.write_fd = -1
	res := fd_slurp(p.read_fd)
	fd_close(p.read_fd)
	p.read_fd = -1
	return res
}

// IOCapture captures what the program writes to its standard output and
// error.
@[noinit]
pub struct IOCapture {
pub mut:
	stdout Pipe
	stderr Pipe
mut:
	original_stdout_fd int = -1
	original_stderr_fd int = -1
}

// stdio_capture redirects the standard output and error of the program
// into pipes, until stop.
pub fn stdio_capture() !IOCapture {
	mut c := IOCapture{}
	mut out := pipe()!
	mut errp := pipe()!
	flush()
	c.original_stdout_fd = fd_dup(1)
	c.original_stderr_fd = fd_dup(2)
	if fd_dup2(out.write_fd, 1) == -1 {
		out.close()
		errp.close()
		return error('Failed to redirect stdout')
	}
	if fd_dup2(errp.write_fd, 2) == -1 {
		fd_dup2(c.original_stdout_fd, 1)
		out.close()
		errp.close()
		return error('Failed to redirect stderr')
	}
	fd_close(out.write_fd)
	fd_close(errp.write_fd)
	out.write_fd = -1
	errp.write_fd = -1
	c.stdout = out
	c.stderr = errp
	return c
}

// stop gives the program its standard output and error back.
pub fn (mut c IOCapture) stop() {
	flush()
	if c.original_stdout_fd != -1 {
		fd_dup2(c.original_stdout_fd, 1)
		fd_close(c.original_stdout_fd)
		c.original_stdout_fd = -1
	}
	if c.original_stderr_fd != -1 {
		fd_dup2(c.original_stderr_fd, 2)
		fd_close(c.original_stderr_fd)
		c.original_stderr_fd = -1
	}
}

// close closes the pipes.
pub fn (mut c IOCapture) close() {
	c.stdout.close()
	c.stderr.close()
}

// finish stops the capture, and returns what was written to the standard
// output and error.
pub fn (mut c IOCapture) finish() ([]string, []string) {
	c.stop()
	out := c.stdout.slurp()
	errs := c.stderr.slurp()
	c.close()
	return out, errs
}

// Fifo is a named pipe.
@[heap]
pub struct Fifo {
mut:
	file      File
	handle    voidptr
	is_server bool
}

fn fifo_open(path string, flags int) !File {
	fd := C.__v_os_open(path, flags, 0)
	if fd == -1 {
		return error_posix()
	}
	mut f := [11]i64{}
	if C.__v_os_fstat_full(fd, &f[0]) != 0 || C.__v_os_is_fifo_mode(f[2]) == 0 {
		C.__v_os_close(fd)
		return error('os: `${path}` is not a fifo')
	}
	return File{
		fd:        fd
		is_opened: true
	}
}

// fifo_server creates the fifo `path` with the permissions `mode`, and
// opens it for reading, waiting for a writer.
pub fn fifo_server(path string, mode u32) !&Fifo {
	if C.__v_os_mkfifo(path, mode) != 0 {
		return error_posix()
	}
	f := fifo_open(path, o_read) or {
		rm(path) or {}
		return err
	}
	return &Fifo{
		file:      f
		is_server: true
	}
}

// fifo_client opens the fifo `path` for writing, waiting for a reader.
pub fn fifo_client(path string) !&Fifo {
	return &Fifo{
		file: fifo_open(path, o_write)!
	}
}

// read reads from the fifo into `buf`; it returns Eof at the end.
pub fn (f &Fifo) read(mut buf []u8) !int {
	if !f.file.is_opened {
		return error_file_not_opened()
	}
	if buf.len == 0 {
		return Eof{}
	}
	n := C.__v_os_read(f.file.fd, buf.data, buf.len)
	if n < 0 {
		return error_posix()
	}
	if n == 0 {
		return Eof{}
	}
	return int(n)
}

// write writes `buf` to the fifo.
pub fn (mut f Fifo) write(buf []u8) !int {
	if !f.file.is_opened {
		return error_file_not_opened()
	}
	n := C.__v_os_write(f.file.fd, buf.data, buf.len)
	if n < 0 {
		return error_posix()
	}
	return int(n)
}

// close closes the fifo.
pub fn (mut f Fifo) close() {
	f.file.close()
}

// MmapMode says whether a mapping can be written.
pub enum MmapMode {
	read_only
	read_write
}

// MmapMemory is the memory of a mapping, which the copies of an Mmap share:
// empty once it is unmapped.
struct MmapMemory {
mut:
	bytes []u8
}

// Mmap is a file mapped into memory.
@[heap]
pub struct Mmap {
mut:
	memory      &MmapMemory = unsafe { nil }
	mode        MmapMode
	mapping     voidptr
	file_handle voidptr
}

// data returns the memory of the mapping.
fn (m &Mmap) data() []u8 {
	if isnil(m.memory) {
		return []u8{}
	}
	return m.memory.bytes
}

fn mmap_check_length(len u64) ! {
	if len == 0 {
		return error('os.mmap_create: length must be positive')
	}
	if len > u64(max_i64) {
		return error('os.mmap: length exceeds the supported array size')
	}
}

fn mmap_map(path string, len u64, mode MmapMode, create bool) !&Mmap {
	mut size := u64(0)
	mut err := 0
	addr := C.__v_os_mmap(path, len, if mode == .read_write { 1 } else { 0 }, if create {
		1
	} else {
		0
	}, &size, &err)
	if isnil(addr) {
		return match err {
			2 {
				error_with_code('os: cannot determine size of `${path}` for mapping', C.__v_os_errno())
			}
			3 {
				error('os.mmap_open: cannot map empty file `${path}`')
			}
			else {
				error_posix()
			}
		}
	}
	return &Mmap{
		memory: &MmapMemory{
			bytes: unsafe { addr.vbytes(int(size)) }
		}
		mode:   mode
	}
}

// mmap_open maps the file `path` into memory.
pub fn mmap_open(path string, mode MmapMode) !&Mmap {
	return mmap_map(path, 0, mode, false)!
}

// mmap_create creates (or truncates) the file `path` with the size `len`,
// and maps it into memory for reading and writing.
pub fn mmap_create(path string, len u64) !&Mmap {
	mmap_check_length(len)!
	return mmap_map(path, len, .read_write, true)!
}

// bytes returns the memory of the mapping, which close unmaps.
@[unsafe]
pub fn (m &Mmap) bytes() []u8 {
	return m.data()
}

// len returns the size of the mapping.
pub fn (m &Mmap) len() u64 {
	return u64(m.data().len)
}

// sync writes the changes to the mapping to the file.
pub fn (mut m Mmap) sync() ! {
	data := m.data()
	if data.len == 0 {
		return error('os.Mmap.sync: mapping is closed')
	}
	if m.mode != .read_write {
		return error('os.Mmap.sync: mapping is read-only')
	}
	if C.__v_os_msync(data.data, u64(data.len)) != 0 {
		return error('os: msync failed')
	}
}

// close unmaps the file.
pub fn (mut m Mmap) close() {
	data := m.data()
	if data.len == 0 {
		return
	}
	m.memory.bytes = []u8{}
	C.__v_os_munmap(data.data, u64(data.len))
}

// release unmaps the file and releases the Mmap.
@[unsafe]
pub fn (mut m Mmap) release() {
	m.close()
}

// The numbers of the signals that BSD systems, Darwin among them, number
// otherwise than Linux.  Signals that they do not have are negative, so
// that handling them fails instead of handling another signal.
const signal_bus = $if macos || bsd { 10 } $else { 7 }
const signal_usr1 = $if macos || bsd { 30 } $else { 10 }
const signal_usr2 = $if macos || bsd { 31 } $else { 12 }
const signal_stkflt = $if macos || bsd { -1 } $else { 16 }
const signal_chld = $if macos || bsd { 20 } $else { 17 }
const signal_cont = $if macos || bsd { 19 } $else { 18 }
const signal_stop = $if macos || bsd { 17 } $else { 19 }
const signal_tstp = $if macos || bsd { 18 } $else { 20 }
const signal_urg = $if macos || bsd { 16 } $else { 23 }
const signal_poll = $if macos || bsd { -2 } $else { 29 }
const signal_pwr = $if macos || bsd { -3 } $else { 30 }
const signal_sys = $if macos || bsd { 12 } $else { 31 }

// Signal is a signal of the operating system, with its number there.
pub enum Signal {
	hup    = 1
	int    = 2
	quit   = 3
	ill    = 4
	trap   = 5
	abrt   = 6
	bus    = signal_bus
	fpe    = 8
	kill   = 9
	usr1   = signal_usr1
	segv   = 11
	usr2   = signal_usr2
	pipe   = 13
	alrm   = 14
	term   = 15
	stkflt = signal_stkflt
	chld   = signal_chld
	cont   = signal_cont
	stop   = signal_stop
	tstp   = signal_tstp
	ttin   = 21
	ttou   = 22
	urg    = signal_urg
	xcpu   = 24
	xfsz   = 25
	vtalrm = 26
	prof   = 27
	winch  = 28
	poll   = signal_poll
	pwr    = signal_pwr
	sys    = signal_sys
}

// SignalHandler handles a signal.
pub type SignalHandler = fn (Signal)

// FN_SA_Handler is the type of the handlers of C's sigaction.
pub type FN_SA_Handler = fn (sig int)

// signal_opt makes `handler` the handler of the signal `signum`, and
// returns the previous handler.
pub fn signal_opt(signum Signal, handler SignalHandler) !SignalHandler {
	mut err := 0
	prev := C.__v_os_signal(int(signum), voidptr(handler), &err)
	if err != 0 {
		return error_with_code(posix_get_error_msg(err), err)
	}
	return unsafe { SignalHandler(prev) }
}

fn ignore_signal(_ Signal) {
}

// signal_ignore makes the program ignore the signals `args`: in the main
// thread, by handling them with a function that does nothing, and in
// other threads by blocking them.
pub fn signal_ignore(args ...Signal) {
	if is_main_thread() {
		for arg in args {
			signal_opt(arg, ignore_signal) or {}
		}
	} else {
		sigs := args.map(int(it))
		C.__v_os_block_signals(sigs.data, sigs.len)
	}
}

const main_thread_id = C.__v_thread_id()

// is_main_thread reports whether the calling thread is the main thread.
pub fn is_main_thread() bool {
	return C.__v_thread_id() == main_thread_id
}

// sigint_to_signal_name returns the name of the signal number `si`, or
// 'unknown': the numbers that all systems share, and on Linux its others.
pub fn sigint_to_signal_name(si int) string {
	match si {
		1 { return 'SIGHUP' }
		2 { return 'SIGINT' }
		3 { return 'SIGQUIT' }
		4 { return 'SIGILL' }
		6 { return 'SIGABRT' }
		8 { return 'SIGFPE' }
		9 { return 'SIGKILL' }
		11 { return 'SIGSEGV' }
		13 { return 'SIGPIPE' }
		14 { return 'SIGALRM' }
		15 { return 'SIGTERM' }
		else {}
	}
	$if linux {
		match si {
			10 { return 'SIGUSR1' }
			12 { return 'SIGUSR2' }
			17 { return 'SIGCHLD' }
			18 { return 'SIGCONT' }
			19 { return 'SIGSTOP' }
			20 { return 'SIGTSTP' }
			21 { return 'SIGTTIN' }
			22 { return 'SIGTTOU' }
			5 { return 'SIGTRAP' }
			7 { return 'SIGBUS' }
			else {}
		}
	}
	return 'unknown'
}

// vfopen opens the file `path` as a C FILE, with the fopen mode `mode`.
pub fn vfopen(path string, mode string) !&C.FILE {
	if path == '' {
		return error('vfopen called with ""')
	}
	f := C.__v_os_fopen(path, mode)
	if isnil(f) {
		return error_posix(msg: 'failed to open file "${path}"')
	}
	return unsafe { &C.FILE(f) }
}

// fileno returns the file descriptor of the C FILE `cfile`.
@[unsafe: gvc]
pub fn fileno(cfile voidptr) int {
	return C.__v_os_fileno(cfile)
}
