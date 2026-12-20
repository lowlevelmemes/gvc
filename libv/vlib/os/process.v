// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

fn C.__v_os_spawn(exe string, argv []string, env []string, work_dir string, stdin_path string, resolve_error string, stdin_error string, exec_error string, flags int, fds &i32) int
fn C.__v_os_wait_child(pid int, mode int, kind &i32, value &i32) int
fn C.__v_os_signal_process(pid int, which int, group int) int
fn C.__v_os_capture_start(argv []string, cmd string, shell int, pid &i32, fd &i32) int
fn C.__v_os_popen(cmd string) voidptr
fn C.__v_os_pclose(f voidptr) int
fn C.__v_os_read_line(f voidptr, eof &int) string
fn C.__v_os_execvp(path string, args []string) int
fn C.__v_os_execve(path string, args []string, env []string) int
fn C.__v_os_fork() int
fn C.__v_os_wait() int
fn C.__v_os_wait4(pid int, status &int, options int, rusage voidptr) int

// ProcessState is the state of a Process.
pub enum ProcessState {
	not_started
	running
	stopped
	exited
	aborted
	closed
}

// ChildProcessPipeKind names a standard stream of a child process.
pub enum ChildProcessPipeKind {
	stdin
	stdout
	stderr
}

// Process runs a program as a child process, and controls it.
@[heap]
pub struct Process {
pub mut:
	filename         string // the path of the program
	pid              int    // the process id of the child
	code             int          = -1           // the exit code
	status           ProcessState = .not_started // the state of the child
	err              string   // why the process failed, if it did
	args             []string // the arguments of the program
	work_folder      string   // the initial working folder of the child; '' for the parent's
	env_is_custom    bool     // whether set_environment set the environment
	env              []string // the environment of the child, as `name=value`
	use_stdio_ctl    bool     // whether the standard streams of the child are pipes
	stdin_path       string   // a file to be the standard input of the child
	has_stdin_path   bool     // whether set_stdin_path was called
	use_pgroup       bool     // whether the child gets a process group of its own
	pgroup_fallback  bool     // Windows only
	use_setsid       bool     // whether the child starts a session of its own
	stdio_fd         [3]int   // the parent's ends of the pipes of the standard streams
	wdata            voidptr  // Windows only
	create_no_window bool     // Windows only
mut:
	merge_stdio bool // whether standard error goes into the pipe of standard output
	reaped      bool // whether the exit status of the child was collected
}

// new_process returns a Process that runs the program `filename`.
pub fn new_process(filename string) &Process {
	return &Process{
		filename: filename
		stdio_fd: [-1, -1, -1]!
	}
}

// set_args sets the arguments of the program, before it runs.
pub fn (mut p Process) set_args(pargs []string) {
	if p.status != .not_started {
		return
	}
	p.args = pargs
}

// set_work_folder sets the initial working folder of the child, before it
// runs.
pub fn (mut p Process) set_work_folder(path string) {
	if p.status != .not_started {
		return
	}
	p.work_folder = real_path(path)
}

// set_environment sets the environment of the child, before it runs.
pub fn (mut p Process) set_environment(envs map[string]string) {
	if p.status != .not_started {
		return
	}
	p.env_is_custom = true
	p.env = []string{}
	for k, v in envs {
		p.env << '${k}=${v}'
	}
}

// set_stdin_path makes the file `path` the standard input of the child,
// before it runs.
pub fn (mut p Process) set_stdin_path(path string) {
	if p.status != .not_started {
		return
	}
	p.stdin_path = path
	p.has_stdin_path = true
}

// set_redirect_stdio makes the standard streams of the child pipes, for
// stdin_write, stdout_slurp and the like.  Call it before run.
pub fn (mut p Process) set_redirect_stdio() {
	p.use_stdio_ctl = true
}

// set_redirect_stdio_merged is set_redirect_stdio, with the standard
// error of the child going into the pipe of its standard output.
pub fn (mut p Process) set_redirect_stdio_merged() {
	p.use_stdio_ctl = true
	p.merge_stdio = true
}

// run starts the child.
pub fn (mut p Process) run() {
	if p.status != .not_started {
		return
	}
	p.spawn_child(false)
}

// run_stopped starts the child stopped, before it runs the program; a
// signal_continue lets it go on.
pub fn (mut p Process) run_stopped() ! {
	if p.status != .not_started {
		return error('process already started')
	}
	p.spawn_child(true)
	if p.pid <= 0 {
		p.status = .aborted
		return error('could not start stopped process')
	}
	if p.check_status(false, 2) {
		return
	}
	if !p.reaped {
		p.signal_kill()
		p.wait()
	}
	return error('process did not stop before exec')
}

fn env_entry(env []string, name string) ?string {
	prefix := name + '='
	for entry in env {
		if entry.starts_with(prefix) {
			return entry[prefix.len..]
		}
	}
	return none
}

fn (p &Process) resolve_filename() !string {
	if is_abs_path(p.filename) {
		return p.filename
	}
	if p.filename.contains(path_separator) {
		if p.work_folder != '' {
			return abs_path(p.filename)
		}
		return p.filename
	}
	path := env_entry(p.env, 'PATH') or { return error_failed_to_find_executable() }
	return find_executable_in(p.filename, path)
}

fn (mut p Process) spawn_child(stopped bool) {
	if !p.env_is_custom {
		p.env = []string{}
		for k, v in environ() {
			p.env << '${k}=${v}'
		}
	}
	mut resolve_error := ''
	exe := p.resolve_filename() or {
		resolve_error = '${err}\n'
		''
	}
	mut flags := 0
	if p.use_pgroup {
		flags |= 1
	}
	if p.use_setsid {
		flags |= 2
	}
	if p.use_stdio_ctl {
		flags |= 4
	}
	if p.merge_stdio {
		flags |= 8
	}
	if stopped {
		flags |= 16
	}
	if p.has_stdin_path {
		flags |= 32
	}
	stdin_error := if p.has_stdin_path {
		'failed to open stdin file "${p.stdin_path}"'
	} else {
		''
	}
	mut fds := [3]i32{}
	pid := C.__v_os_spawn(exe, p.args, p.env, p.work_folder, p.stdin_path, resolve_error,
		stdin_error, 'os: failed to execute "${exe}"', flags, &fds[0])
	if p.use_stdio_ctl {
		for i in 0 .. 3 {
			p.stdio_fd[i] = int(fds[i])
		}
	}
	p.pid = pid
	p.status = .running
}

// check_status waits for the child as `mode` says (see __v_os_wait_child)
// and updates the process.  It returns true when the child is still
// running (with `still_running` and mode 1) or stopped.
fn (mut p Process) check_status(still_running bool, mode int) bool {
	mut kind := i32(0)
	mut value := i32(0)
	ret := C.__v_os_wait_child(p.pid, mode, &kind, &value)
	p.code = ret
	if ret == -1 {
		p.err = posix_get_error_msg(C.__v_os_errno())
		return false
	}
	if still_running && ret == 0 {
		return true
	}
	if kind == 2 {
		p.status = .stopped
		return true
	}
	p.reaped = true
	if kind == 1 {
		p.status = .aborted
		p.err = 'Terminated by signal ${value:2d} (${sigint_to_signal_name(value)})'
		p.code = value + 128
	} else {
		p.status = .exited
		p.code = value
	}
	return false
}

// signal_kill kills the child.
pub fn (mut p Process) signal_kill() {
	if p.status !in [.running, .stopped] {
		return
	}
	C.__v_os_signal_process(p.pid, 0, 0)
	p.status = .aborted
}

// signal_term asks the child to terminate.
pub fn (mut p Process) signal_term() {
	if p.status !in [.running, .stopped] {
		return
	}
	C.__v_os_signal_process(p.pid, 1, 0)
}

// signal_pgkill kills the process group of the child.
pub fn (mut p Process) signal_pgkill() {
	if p.status !in [.running, .stopped] {
		return
	}
	C.__v_os_signal_process(p.pid, 0, 1)
}

// signal_stop stops the child.
pub fn (mut p Process) signal_stop() {
	if p.status != .running {
		return
	}
	C.__v_os_signal_process(p.pid, 2, 0)
	p.status = .stopped
}

// signal_continue lets a stopped child go on.
pub fn (mut p Process) signal_continue() {
	if p.status != .stopped {
		return
	}
	C.__v_os_signal_process(p.pid, 3, 0)
	p.status = .running
}

// wait waits for the child to end, starting it first if needed.
pub fn (mut p Process) wait() {
	if p.status == .not_started {
		p.spawn_child(false)
	}
	if p.status !in [.running, .stopped, .aborted] || p.reaped {
		return
	}
	p.check_status(false, 0)
}

// close closes the pipes of the standard streams of the child.
pub fn (mut p Process) close() {
	if p.status in [.not_started, .closed] {
		return
	}
	for i in 0 .. 3 {
		if p.stdio_fd[i] != -1 {
			fd_close(p.stdio_fd[i])
			p.stdio_fd[i] = -1
		}
	}
	if p.status !in [.running, .stopped] {
		p.status = .closed
	}
}

// free closes the process and releases its memory.
@[unsafe]
pub fn (mut p Process) free() {
	p.close()
}

// is_alive reports whether the child is running or stopped.
pub fn (mut p Process) is_alive() bool {
	if p.status in [.running, .stopped] {
		return p.check_status(true, 1)
	}
	return false
}

fn (mut p Process) check_redirection(fn_name string) {
	if !p.use_stdio_ctl {
		panic('Call p.set_redirect_stdio() before calling p.' + fn_name)
	}
	if p.status == .not_started {
		panic('Call p.' + fn_name + '() after you have called p.run()')
	}
}

// stdin_write writes `s` to the standard input of the child.
pub fn (mut p Process) stdin_write(s string) {
	p.check_redirection('stdin_write')
	fd_write(p.stdio_fd[0], s)
}

// stdout_slurp reads the standard output of the child to its end.
pub fn (mut p Process) stdout_slurp() string {
	p.check_redirection('stdout_slurp')
	return fd_slurp(p.stdio_fd[1]).join('')
}

// stderr_slurp reads the standard error of the child to its end.
pub fn (mut p Process) stderr_slurp() string {
	p.check_redirection('stderr_slurp')
	return fd_slurp(p.stdio_fd[2]).join('')
}

// stdout_read reads what the child wrote to its standard output, without
// waiting.
pub fn (mut p Process) stdout_read() string {
	p.check_redirection('stdout_read')
	if !fd_is_pending(p.stdio_fd[1]) {
		return ''
	}
	s, _ := fd_read(p.stdio_fd[1], 4096)
	return s
}

// stderr_read reads what the child wrote to its standard error, without
// waiting.
pub fn (mut p Process) stderr_read() string {
	p.check_redirection('stderr_read')
	if !fd_is_pending(p.stdio_fd[2]) {
		return ''
	}
	s, _ := fd_read(p.stdio_fd[2], 4096)
	return s
}

// pipe_read reads from the stream `pkind` of the child, without waiting;
// none when there is nothing to read.
pub fn (mut p Process) pipe_read(pkind ChildProcessPipeKind) ?string {
	p.check_redirection('pipe_read')
	fd := p.stdio_fd[int(pkind)]
	if !fd_is_pending(fd) {
		return none
	}
	s, _ := fd_read(fd, 4096)
	if s.len == 0 {
		return none
	}
	return s
}

// is_pending reports whether the stream `pkind` of the child can be read
// without waiting.
pub fn (mut p Process) is_pending(pkind ChildProcessPipeKind) bool {
	p.check_redirection('is_pending')
	return fd_is_pending(p.stdio_fd[int(pkind)])
}

// system_args runs the program `args[0]`, searched in PATH, with the
// arguments `args[1..]`, and returns its exit code, or -1.
pub fn system_args(args []string) int {
	if args.len == 0 {
		return -1
	}
	filename := find_abs_path_of_executable(args[0]) or { return -1 }
	mut p := new_process(filename)
	p.set_args(args[1..])
	p.wait()
	code := p.code
	p.close()
	return code
}

// capture runs `args` (or `cmd` with the shell) and returns its output,
// standard error included, and its exit code.
fn capture(args []string, cmd string, shell bool, what string) Result {
	mut pid := i32(0)
	mut fd := i32(-1)
	if C.__v_os_capture_start(args, cmd, if shell { 1 } else { 0 }, &pid, &fd) != 0 {
		return Result{
			exit_code: -1
			output:    'exec("${what}") failed'
		}
	}
	output := fd_slurp(int(fd)).join('')
	fd_close(int(fd))
	mut kind := i32(0)
	mut value := i32(0)
	if C.__v_os_wait_child(pid, 0, &kind, &value) == -1 {
		return Result{
			exit_code: -1
			output:    output
		}
	}
	return Result{
		exit_code: int(value)
		output:    output
	}
}

// exec runs the program `args[0]`, searched in PATH, with the arguments
// `args[1..]`, without a shell, and returns its exit code and output,
// standard error included.
pub fn exec(args []string) Result {
	if args.len == 0 {
		return Result{
			exit_code: -1
			output:    'exec requires at least one argument'
		}
	}
	return capture(args, '', false, args[0])
}

// exec_opt is exec, returning an error for a nonzero exit code.
pub fn exec_opt(args []string) !Result {
	res := exec(args)
	if res.exit_code != 0 {
		return error(res.output)
	}
	return res
}

// exec_or_panic is exec, panicking for a nonzero exit code.
pub fn exec_or_panic(args []string) Result {
	res := exec(args)
	if res.exit_code != 0 {
		eprintln('failed    cmd: ${args}')
		eprintln('failed   code: ${res.exit_code}')
		panic(res.output)
	}
	return res
}

// exec_or_exit is exec, exiting for a nonzero exit code.
pub fn exec_or_exit(args []string) Result {
	res := exec(args)
	if res.exit_code != 0 {
		eprintln('failed    cmd: ${args}')
		eprintln('failed   code: ${res.exit_code}')
		eprintln(res.output)
		exit(1)
	}
	return res
}

// raw_execute is execute.
@[unsafe]
pub fn raw_execute(cmd string) Result {
	return execute(cmd)
}

// Command reads, line by line, the output of a command run with the
// shell.
pub struct Command {
mut:
	f voidptr
pub mut:
	eof       bool
	exit_code int
pub:
	path            string
	redirect_stdout bool
}

// start_new_command starts `cmd` with the shell.
@[deprecated: 'use os.start_new_command_args with an argument array to avoid shell injection']
pub fn start_new_command(cmd string) !Command {
	mut c := Command{
		path: cmd
	}
	c.start_shell()!
	return c
}

// start starts the command.
@[deprecated: 'use os.start_new_command_args with an argument array to avoid shell injection']
pub fn (mut c Command) start() ! {
	c.start_shell()!
}

fn (mut c Command) start_shell() ! {
	c.f = C.__v_os_popen(c.path + ' 2>&1')
	if isnil(c.f) {
		return error('exec("${c.path}") failed')
	}
}

// read_line reads a line of the output, without its newline; at the end
// of the output it sets eof.
pub fn (mut c Command) read_line() string {
	mut eof := 0
	line := C.__v_os_read_line(c.f, &eof)
	if eof != 0 {
		c.eof = true
	}
	return line
}

// close ends the command, and sets exit_code.
pub fn (mut c Command) close() ! {
	c.exit_code = C.__v_os_pclose(c.f)
	c.f = unsafe { nil }
	if c.exit_code == 127 {
		return error_with_code('error', 127)
	}
}

// CommandArgs reads, line by line, the output of a program run without a
// shell.
pub struct CommandArgs {
mut:
	process &Process = unsafe { nil }
	pending string
pub mut:
	eof       bool
	exit_code int
pub:
	path string
}

// start_new_command_args starts the program `args[0]`, searched in PATH,
// with the arguments `args[1..]`.
pub fn start_new_command_args(args []string) !CommandArgs {
	if args.len == 0 {
		return error('start_new_command_args requires at least one argument')
	}
	filename := find_abs_path_of_executable(args[0])!
	mut p := new_process(filename)
	p.set_args(args[1..])
	p.set_redirect_stdio_merged()
	p.run()
	return CommandArgs{
		path:    args[0]
		process: p
	}
}

// read_line reads a line of the output, without its newline; at the end
// of the output it sets eof.
pub fn (mut c CommandArgs) read_line() string {
	for {
		if i := c.pending.index('\n') {
			line := c.pending[..i]
			c.pending = c.pending[i + 1..]
			return line
		}
		mut chunk := ''
		if !isnil(c.process) {
			chunk, _ = fd_read(c.process.stdio_fd[1], 4096)
		}
		if chunk.len == 0 {
			c.eof = true
			line := c.pending
			c.pending = ''
			return line
		}
		c.pending += chunk
	}
	return ''
}

// close waits for the program to end, and sets exit_code.
pub fn (mut c CommandArgs) close() ! {
	if isnil(c.process) {
		return error('os.CommandArgs.close: the command was not started')
	}
	c.process.close()
	c.process.wait()
	c.exit_code = c.process.code
	c.process.close()
}

// fork forks the process; it returns 0 in the child, and the child's
// process id in the parent.
pub fn fork() int {
	return C.__v_os_fork()
}

// wait waits for a child process, and returns its process id.
pub fn wait() int {
	return C.__v_os_wait()
}

// wait4 waits for the child `pid` like the C function wait4.
@[unsafe: gvc]
pub fn wait4(pid int, status &int, options int, rusage voidptr) int {
	return C.__v_os_wait4(pid, status, options, rusage)
}

// execvp replaces the program with `cmdpath`, searched in PATH, run with
// the arguments `cmdargs`.
pub fn execvp(cmdpath string, cmdargs []string) ! {
	res := C.__v_os_execvp(cmdpath, cmdargs)
	if res == -1 {
		return error_posix()
	}
	exit(res)
}

// execve replaces the program with `cmdpath`, run with the arguments
// `cmdargs` and the environment `envs`.
pub fn execve(cmdpath string, cmdargs []string, envs []string) ! {
	res := C.__v_os_execve(cmdpath, cmdargs, envs)
	if res == -1 {
		return error_posix()
	}
	exit(res)
}
