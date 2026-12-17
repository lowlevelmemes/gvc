// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
//
// Module os gives access to the operating system: program arguments, the
// environment, files and directories, and processes.  It is only part of a
// hosted libv.
module os

fn C.__v_os_args() []string
fn C.__v_os_getenv(key string, found &bool) string
fn C.__v_os_setenv(name string, value string, overwrite int) int
fn C.__v_os_unsetenv(name string) int
fn C.__v_os_environ() []string
fn C.__v_os_errno() int
fn C.__v_os_strerror(err int) string
fn C.__v_os_stat(path string, follow int, typ &int, size &i64, mtime &i64, mode &int) int
fn C.__v_os_s_ifdir() int
fn C.__v_os_s_ifreg() int
fn C.__v_os_s_iflnk() int
fn C.__v_os_access(path string, mode int) int
fn C.__v_os_unlink(path string) int
fn C.__v_os_rmdir(path string) int
fn C.__v_os_mkdir(path string, mode int) int
fn C.__v_os_rename(from string, to string) int
fn C.__v_os_chdir(path string) int
fn C.__v_os_chmod(path string, mode int) int
fn C.__v_os_symlink(target string, link string) int
fn C.__v_os_link(target string, link string) int
fn C.__v_os_readlink(path string, err &int) string
fn C.__v_os_getcwd() string
fn C.__v_os_realpath(path string) string
fn C.__v_os_executable() string
fn C.__v_os_listdir(path string, err &int) []string
fn C.__v_os_getpid() int
fn C.__v_os_getppid() int
fn C.__v_os_getuid() int
fn C.__v_os_geteuid() int
fn C.__v_os_isatty(fd int) int
fn C.__v_os_hostname() string
fn C.__v_os_system(cmd string) int
fn C.__v_os_execute(cmd string, code &int) string

// args holds the command line arguments of the program, the program name
// first.
pub const args = C.__v_os_args()

pub const path_separator = '/'
pub const path_delimiter = ':'
pub const path_devnull = '/dev/null'

// last_error returns an error for the current errno.
fn last_error() IError {
	e := C.__v_os_errno()
	return error_with_code(C.__v_os_strerror(e), e)
}

fn path_error(op string, path string) IError {
	e := C.__v_os_errno()
	return error_with_code('${op} ${path}: ${C.__v_os_strerror(e)}', e)
}

// user_os returns the name of the operating system.
pub fn user_os() string {
	$if linux {
		return 'linux'
	} $else $if macos {
		return 'macos'
	} $else $if freebsd {
		return 'freebsd'
	} $else $if openbsd {
		return 'openbsd'
	} $else $if netbsd {
		return 'netbsd'
	} $else $if dragonfly {
		return 'dragonfly'
	} $else $if android {
		return 'android'
	} $else $if solaris {
		return 'solaris'
	} $else $if haiku {
		return 'haiku'
	} $else $if windows {
		return 'windows'
	} $else {
		return 'unknown'
	}
}

// getenv returns the value of the environment variable `key`, or ''.
pub fn getenv(key string) string {
	mut found := false
	return C.__v_os_getenv(key, &found)
}

// getenv_opt returns the value of the environment variable `key`, or none.
pub fn getenv_opt(key string) ?string {
	mut found := false
	v := C.__v_os_getenv(key, &found)
	if !found {
		return none
	}
	return v
}

// setenv sets the environment variable `name` to `value`, replacing an
// existing value only if `overwrite` is true.
pub fn setenv(name string, value string, overwrite bool) int {
	return C.__v_os_setenv(name, value, if overwrite { 1 } else { 0 })
}

// unsetenv removes the environment variable `name`.
pub fn unsetenv(name string) int {
	return C.__v_os_unsetenv(name)
}

// environ returns the environment, as a map from names to values.
pub fn environ() map[string]string {
	mut res := map[string]string{}
	for e in C.__v_os_environ() {
		i := e.index_u8(`=`)
		if i < 0 {
			res[e] = ''
		} else {
			res[e[..i]] = e[i + 1..]
		}
	}
	return res
}

struct StatInfo {
	typ   int
	size  i64
	mtime i64
	mode  int
}

fn stat_path(path string, follow bool) ?StatInfo {
	mut typ := 0
	mut size := i64(0)
	mut mtime := i64(0)
	mut mode := 0
	if C.__v_os_stat(path, if follow { 1 } else { 0 }, &typ, &size, &mtime, &mode) != 0 {
		return none
	}
	return StatInfo{typ, size, mtime, mode}
}

// exists reports whether `path` exists.
pub fn exists(path string) bool {
	return C.__v_os_access(path, 0) == 0
}

// is_dir reports whether `path` is a directory.
pub fn is_dir(path string) bool {
	st := stat_path(path, true) or { return false }
	return st.typ == C.__v_os_s_ifdir()
}

// is_file reports whether `path` is a regular file.
pub fn is_file(path string) bool {
	st := stat_path(path, true) or { return false }
	return st.typ == C.__v_os_s_ifreg()
}

// is_link reports whether `path` is a symbolic link.
pub fn is_link(path string) bool {
	st := stat_path(path, false) or { return false }
	return st.typ == C.__v_os_s_iflnk()
}

// is_readable reports whether `path` can be read.
pub fn is_readable(path string) bool {
	return C.__v_os_access(path, 4) == 0
}

// is_writable reports whether `path` can be written.
pub fn is_writable(path string) bool {
	return C.__v_os_access(path, 2) == 0
}

// is_executable reports whether `path` can be executed.
pub fn is_executable(path string) bool {
	return C.__v_os_access(path, 1) == 0
}

// file_size returns the size of the file `path`, or 0.
pub fn file_size(path string) u64 {
	st := stat_path(path, true) or { return 0 }
	return u64(st.size)
}

// file_last_mod_unix returns the modification time of `path`, in seconds
// since the Unix epoch, or 0.
pub fn file_last_mod_unix(path string) i64 {
	st := stat_path(path, true) or { return 0 }
	return st.mtime
}

// rm removes the file `path`.
pub fn rm(path string) ! {
	if C.__v_os_unlink(path) != 0 {
		return path_error('Failed to remove', path)
	}
}

// rmdir removes the empty directory `path`.
pub fn rmdir(path string) ! {
	if C.__v_os_rmdir(path) != 0 {
		return path_error('Failed to remove directory', path)
	}
}

// rmdir_all removes the directory `path` and everything in it.
pub fn rmdir_all(path string) ! {
	mut err_msg := ''
	items := ls(path)!
	for item in items {
		fullpath := join_path_single(path, item)
		if is_dir(fullpath) && !is_link(fullpath) {
			rmdir_all(fullpath) or { err_msg = err.msg() }
		} else {
			rm(fullpath) or { err_msg = err.msg() }
		}
	}
	rmdir(path) or { err_msg = err.msg() }
	if err_msg != '' {
		return error(err_msg)
	}
}

@[params]
pub struct MkdirParams {
pub:
	mode u32 = 0o777
}

// mkdir creates the directory `path`.
pub fn mkdir(path string, params MkdirParams) ! {
	if path == '.' {
		return
	}
	if C.__v_os_mkdir(path, int(params.mode)) != 0 {
		return path_error('Failed to create directory', path)
	}
}

// mkdir_all creates the directory `path` and its missing parents.
pub fn mkdir_all(opath string, params MkdirParams) ! {
	if exists(opath) {
		if is_dir(opath) {
			return
		}
		return error('path `${opath}` already exists, and is not a folder')
	}
	mut p := if opath.starts_with('/') { '/' } else { '' }
	for subdir in opath.split('/') {
		if subdir == '' {
			continue
		}
		p += subdir + '/'
		if exists(p) && is_dir(p) {
			continue
		}
		mkdir(p, params)!
	}
}

// rename renames the file or directory `src` to `dst`.
pub fn rename(src string, dst string) ! {
	if C.__v_os_rename(src, dst) != 0 {
		return path_error('Failed to rename to ${dst}:', src)
	}
}

// mv moves `src` to `dst`, into it when `dst` is a directory.
pub fn mv(src string, dst string) ! {
	mut rdst := dst
	if is_dir(rdst) {
		rdst = join_path_single(rdst.trim_right(path_separator), file_name(src.trim_right(path_separator)))
	}
	rename(src, rdst)!
}

// cp copies the file `src` to `dst`.
pub fn cp(src string, dst string) ! {
	data := read_bytes(src)!
	write_file_array(dst, data)!
}

// cp_all copies `src` to `dst`, recursively for directories.
pub fn cp_all(src string, dst string, overwrite bool) ! {
	if !is_dir(src) {
		mut adjusted := dst
		if is_dir(dst) {
			adjusted = join_path_single(dst, file_name(src))
		}
		if exists(adjusted) {
			if !overwrite {
				return error('Destination file path already exists')
			}
			rm(adjusted)!
		}
		cp(src, adjusted)!
		return
	}
	if !exists(dst) {
		mkdir_all(dst)!
	}
	for file in ls(src)! {
		sp := join_path_single(src, file)
		dp := join_path_single(dst, file)
		if is_dir(sp) {
			if !exists(dp) {
				mkdir(dp)!
			}
		}
		cp_all(sp, dp, overwrite)!
	}
}

// chmod changes the permissions of `path` to `mode`.
pub fn chmod(path string, mode int) ! {
	if C.__v_os_chmod(path, mode) != 0 {
		return path_error('chmod failed for', path)
	}
}

// symlink creates the symbolic link `link` to `target`.
pub fn symlink(target string, link string) ! {
	if C.__v_os_symlink(target, link) != 0 {
		return last_error()
	}
}

// link creates the hard link `link` to `target`.
pub fn link(target string, link string) ! {
	if C.__v_os_link(target, link) != 0 {
		return last_error()
	}
}

// readlink returns the target of the symbolic link `path`.
pub fn readlink(path string) !string {
	mut err := 0
	r := C.__v_os_readlink(path, &err)
	if err != 0 {
		return error_with_code(C.__v_os_strerror(err), err)
	}
	return r
}

// ls returns the names of the entries of the directory `path`.
pub fn ls(path string) ![]string {
	if path == '' {
		return error('ls() expects a folder, not an empty string')
	}
	mut err := 0
	res := C.__v_os_listdir(path, &err)
	if err != 0 {
		return error_with_code('ls() couldnt open dir "${path}": ${C.__v_os_strerror(err)}',
			err)
	}
	return res
}

// walk calls `f` with the path of every file below the directory `path`.
pub fn walk(path string, f fn (string)) {
	if path == '' || !is_dir(path) {
		return
	}
	files := ls(path) or { return }
	for file in files {
		p := join_path_single(path, file)
		if is_dir(p) && !is_link(p) {
			walk(p, f)
		} else {
			f(p)
		}
	}
}

// walk_with_context calls `fcb(context, path)` for every file below the
// directory `path`.
pub fn walk_with_context(path string, context voidptr, fcb fn (voidptr, string)) {
	if path == '' || !is_dir(path) {
		return
	}
	files := ls(path) or { return }
	for file in files {
		p := join_path_single(path, file)
		fcb(context, p)
		if is_dir(p) && !is_link(p) {
			walk_with_context(p, context, fcb)
		}
	}
}

// walk_ext returns the paths of the files below `path` ending with `ext`.
pub fn walk_ext(path string, ext string) []string {
	mut res := []string{}
	walk_ext_into(path, ext, mut res)
	return res
}

fn walk_ext_into(path string, ext string, mut out []string) {
	if path == '' || !is_dir(path) {
		return
	}
	files := ls(path) or { return }
	for file in files {
		if file.starts_with('.') {
			continue
		}
		p := join_path_single(path, file)
		if is_dir(p) && !is_link(p) {
			walk_ext_into(p, ext, mut out)
		} else if file.ends_with(ext) {
			out << p
		}
	}
}

// getwd returns the current working directory.
pub fn getwd() string {
	return C.__v_os_getcwd()
}

// chdir changes the current working directory to `path`.
pub fn chdir(path string) ! {
	if C.__v_os_chdir(path) != 0 {
		return path_error('Failed to change directory to', path)
	}
}

// real_path returns the canonical absolute form of `path`, or `path`.
pub fn real_path(path string) string {
	return C.__v_os_realpath(path)
}

// executable returns the path of the running program.
pub fn executable() string {
	return C.__v_os_executable()
}

// home_dir returns the home directory of the user.
pub fn home_dir() string {
	return getenv('HOME')
}

// temp_dir returns the directory for temporary files.
pub fn temp_dir() string {
	mut path := getenv('TMPDIR')
	if path == '' {
		path = '/tmp'
	}
	return path
}

// cache_dir returns the directory for the user's cached data.
pub fn cache_dir() string {
	xdg := getenv('XDG_CACHE_HOME')
	if xdg != '' {
		return xdg
	}
	return join_path_single(home_dir(), '.cache')
}

// config_dir returns the directory for the user's configuration files.
pub fn config_dir() !string {
	xdg := getenv('XDG_CONFIG_HOME')
	if xdg != '' {
		return xdg
	}
	home := home_dir()
	if home == '' {
		return error('Cannot find the home directory')
	}
	return join_path_single(home, '.config')
}

// vtmp_dir returns the directory for the temporary files of V programs:
// that of the VTMP environment variable, or a v_<uid> directory in
// temp_dir(), which it sets VTMP to.  The directory is created if it does
// not exist.
pub fn vtmp_dir() string {
	mut vtmp := getenv('VTMP')
	if vtmp.len == 0 {
		vtmp = join_path_single(temp_dir(), 'v_${getuid()}')
		setenv('VTMP', vtmp, true)
	}
	if !is_dir(vtmp) {
		mkdir_all(vtmp, mode: 0o700) or {}
	}
	return vtmp
}

// getpid returns the process ID.
pub fn getpid() int {
	return C.__v_os_getpid()
}

// getppid returns the process ID of the parent process.
pub fn getppid() int {
	return C.__v_os_getppid()
}

// getuid returns the user ID.
pub fn getuid() int {
	return C.__v_os_getuid()
}

// geteuid returns the effective user ID.
pub fn geteuid() int {
	return C.__v_os_geteuid()
}

// hostname returns the name of the host.
pub fn hostname() !string {
	h := C.__v_os_hostname()
	if h == '' {
		return last_error()
	}
	return h
}

// is_atty reports whether the file descriptor `fd` is a terminal (1) or
// not (0).
pub fn is_atty(fd int) int {
	return C.__v_os_isatty(fd)
}

// Result is the result of running a command.
pub struct Result {
pub:
	exit_code int
	output    string
}

// execute runs `cmd` with the shell and returns its exit code and its
// standard output.  Add 2>&1 to `cmd` to capture standard error too.
pub fn execute(cmd string) Result {
	mut code := 0
	out := C.__v_os_execute(cmd, &code)
	return Result{
		exit_code: code
		output:    out
	}
}

// execute_opt is execute, returning an error for a nonzero exit code.
pub fn execute_opt(cmd string) !Result {
	res := execute(cmd)
	if res.exit_code != 0 {
		return error(res.output)
	}
	return res
}

// execute_or_panic is execute, panicking for a nonzero exit code.
pub fn execute_or_panic(cmd string) Result {
	res := execute(cmd)
	if res.exit_code != 0 {
		eprintln('failed    cmd: ${cmd}')
		eprintln('failed   code: ${res.exit_code}')
		panic(res.output)
	}
	return res
}

// execute_or_exit is execute, exiting for a nonzero exit code.
pub fn execute_or_exit(cmd string) Result {
	res := execute(cmd)
	if res.exit_code != 0 {
		eprintln('failed    cmd: ${cmd}')
		eprintln('failed   code: ${res.exit_code}')
		eprintln(res.output)
		exit(1)
	}
	return res
}

// system runs `cmd` with the shell, and returns its exit code.
pub fn system(cmd string) int {
	return C.__v_os_system(cmd)
}

// quoted_path returns `path`, quoted for the shell when needed.
pub fn quoted_path(path string) string {
	if path.contains(' ') || path.contains("'") || path.contains('"') {
		return "'" + path.replace("'", "'\\''") + "'"
	}
	return path
}

// find_abs_path_of_executable returns the absolute path of the program
// `exe_name`, searched in PATH.
pub fn find_abs_path_of_executable(exe_name string) !string {
	if exe_name == '' {
		return error('expected non empty `exe_name`')
	}
	if is_abs_path(exe_name) {
		return real_path(exe_name)
	}
	if exe_name.contains(path_separator) && exists(exe_name) {
		return real_path(join_path_single(getwd(), exe_name))
	}
	for dir in getenv('PATH').split(path_delimiter) {
		if dir == '' {
			continue
		}
		candidate := join_path_single(dir, exe_name)
		if is_file(candidate) && is_executable(candidate) {
			return real_path(candidate)
		}
	}
	return error('failed to find executable')
}
