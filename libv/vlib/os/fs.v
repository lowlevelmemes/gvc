// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module os

fn C.__v_os_stat_full(path string, follow int, f &i64) int
fn C.__v_os_uname(out &string) int
fn C.__v_os_utime(path string, actime i64, modtime i64) int
fn C.__v_os_disk_usage(path string, out &u64) int
fn C.__v_os_truncate(path string, len u64) int
fn C.__v_os_chown(path string, owner int, group int) int
fn C.__v_os_getgid() int
fn C.__v_os_getegid() int
fn C.__v_os_page_size() int
fn C.__v_os_getlogin(ok &int) string
fn C.__v_os_try_temp_file(folder string) int
fn C.__v_os_set_echo(fd int, on int) int
fn C.__v_os_debugger_present() int
fn C.__v_os_flush()

// The error codes of the system for missing files, refused access,
// unpermitted operations, existing files and paths that are not folders.
pub const error_code_noent = 2
pub const error_code_denied = 13
pub const error_code_perm = 1
pub const error_code_exist = 17
pub const error_code_notdir = 20

// error_code_not_set is the code of a SystemError without a code.
pub const error_code_not_set = int(-1)

// max_path_len is the longest path the module supports.
pub const max_path_len = 4096

// wd_at_startup is the working folder of the program when it started.
pub const wd_at_startup = getwd()

// The numbers of a few Linux system calls.
pub const sys_write = 1
pub const sys_open = 2
pub const sys_close = 3
pub const sys_mkdir = 83
pub const sys_creat = 85

// The bits of Stat.mode.
pub const s_ifmt = u32(0xF000) // type of file
pub const s_ifsock = u32(0xC000) // socket
pub const s_iflnk = u32(0xa000) // link
pub const s_ifreg = u32(0x8000) // regular file
pub const s_ifblk = u32(0x6000) // block device
pub const s_ifdir = u32(0x4000) // directory
pub const s_ifchr = u32(0x2000) // character device
pub const s_ififo = u32(0x1000) // FIFO
pub const s_isuid = u32(0o4000) // SUID
pub const s_isgid = u32(0o2000) // SGID
pub const s_isvtx = u32(0o1000) // Sticky
pub const s_irusr = u32(0o0400) // Read by owner
pub const s_iwusr = u32(0o0200) // Write by owner
pub const s_ixusr = u32(0o0100) // Execute by owner
pub const s_irgrp = u32(0o0040) // Read by group
pub const s_iwgrp = u32(0o0020) // Write by group
pub const s_ixgrp = u32(0o0010) // Execute by group
pub const s_iroth = u32(0o0004) // Read by others
pub const s_iwoth = u32(0o0002) // Write by others
pub const s_ixoth = u32(0o0001) // Execute by others

fn has_error_code(err IError, code int) bool {
	return err.code() == code
}

// is_not_exist reports whether `err` says that a file does not exist.
pub fn is_not_exist(err IError) bool {
	return has_error_code(err, error_code_noent)
}

// is_exist reports whether `err` says that a file exists already.
pub fn is_exist(err IError) bool {
	return has_error_code(err, error_code_exist)
}

// is_permission_denied reports whether `err` says that an operation was
// not permitted.
pub fn is_permission_denied(err IError) bool {
	return has_error_code(err, error_code_denied) || has_error_code(err, error_code_perm)
}

// SystemError describes an error of the system, for error_posix.
@[params]
pub struct SystemError {
pub:
	msg  string
	code int = error_code_not_set
}

// error_posix returns an error with `e`'s message and code: errno and its
// description when they are not set.
pub fn error_posix(e SystemError) IError {
	code := if e.code == error_code_not_set { C.__v_os_errno() } else { e.code }
	message := if e.msg == '' { posix_get_error_msg(code) } else { e.msg }
	return error_with_code(message, code)
}

// error_win32 is for Windows only.
pub fn error_win32(e SystemError) IError {
	panic('Win32 API not available on this platform.')
}

// posix_get_error_msg returns the description of the error number `code`.
pub fn posix_get_error_msg(code int) string {
	return C.__v_os_strerror(code)
}

// get_error_msg returns the description of the error number `code`.
pub fn get_error_msg(code int) string {
	return posix_get_error_msg(code)
}

// Eof is the error of reads at the end of a file.
pub struct Eof {
	Error
}

// NotExpected is the error of an unexpected failure.
pub struct NotExpected {
	cause string
	code  int
}

fn (err NotExpected) msg() string {
	return err.cause
}

fn (err NotExpected) code() int {
	return err.code
}

// FileNotOpenedError is the error of operations on closed files.
pub struct FileNotOpenedError {
	Error
}

// msg returns the description of the error.
pub fn (err FileNotOpenedError) msg() string {
	return 'os: file not opened'
}

// SizeOfTypeIs0Error is the error of reading or writing values of a type
// without a size.
pub struct SizeOfTypeIs0Error {
	Error
}

// msg returns the description of the error.
pub fn (err SizeOfTypeIs0Error) msg() string {
	return 'os: size of type is 0'
}

fn error_file_not_opened() IError {
	return &FileNotOpenedError{}
}

fn error_size_of_type_0() IError {
	return &SizeOfTypeIs0Error{}
}

// ExecutableNotFoundError is the error of searches for programs that find
// none.
pub struct ExecutableNotFoundError {
	Error
}

// msg returns the description of the error.
pub fn (err ExecutableNotFoundError) msg() string {
	return 'os: failed to find executable'
}

fn error_failed_to_find_executable() IError {
	return &ExecutableNotFoundError{}
}

// Stat describes a file.
pub struct Stat {
pub:
	dev   u64 // ID of device containing file
	inode u64 // Inode number
	mode  u32 // File type and user/group/world permission bits
	nlink u64 // Number of hard links to file
	uid   u32 // Owner user ID
	gid   u32 // Owner group ID
	rdev  u64 // Device ID (if special file)
	size  u64 // Total size in bytes
	atime i64 // Last access (seconds since UNIX epoch)
	mtime i64 // Last modified (seconds since UNIX epoch)
	ctime i64 // Last status change (seconds since UNIX epoch)
}

fn stat_of(path string, follow bool) !Stat {
	mut f := [11]i64{}
	if C.__v_os_stat_full(path, if follow { 1 } else { 0 }, &f[0]) != 0 {
		return error_posix()
	}
	return Stat{
		dev:   u64(f[0])
		inode: u64(f[1])
		mode:  u32(f[2])
		nlink: u64(f[3])
		uid:   u32(f[4])
		gid:   u32(f[5])
		rdev:  u64(f[6])
		size:  u64(f[7])
		atime: f[8]
		mtime: f[9]
		ctime: f[10]
	}
}

// stat describes the file `path`, following symbolic links.
pub fn stat(path string) !Stat {
	return stat_of(path, true)
}

// lstat describes the file `path`, or the symbolic link `path`.
pub fn lstat(path string) !Stat {
	return stat_of(path, false)
}

// FileType is the type of a file.
pub enum FileType {
	unknown
	regular
	directory
	character_device
	block_device
	fifo
	symbolic_link
	socket
}

// FilePermission says what someone can do with a file.
pub struct FilePermission {
pub:
	read    bool
	write   bool
	execute bool
}

// bitmask returns the permission as three bits: read, write and execute.
pub fn (p FilePermission) bitmask() u32 {
	mut mask := u32(0)
	if p.read {
		mask |= 4
	}
	if p.write {
		mask |= 2
	}
	if p.execute {
		mask |= 1
	}
	return mask
}

// FileMode is the type and the permissions of a file.
pub struct FileMode {
pub:
	typ    FileType
	owner  FilePermission
	group  FilePermission
	others FilePermission
}

// bitmask returns the permissions as nine bits, those of the owner first.
pub fn (m FileMode) bitmask() u32 {
	return m.owner.bitmask() << 6 | m.group.bitmask() << 3 | m.others.bitmask()
}

// FileInfo is the mode, size and modification time of a file.
pub struct FileInfo {
	FileMode
pub:
	size  u64 // size of the file in bytes
	mtime i64 // last modification time in seconds after the Unix epoch
}

// get_filetype returns the type of the file.
pub fn (st Stat) get_filetype() FileType {
	return match st.mode & s_ifmt {
		s_ifreg { .regular }
		s_ifdir { .directory }
		s_ifchr { .character_device }
		s_ifblk { .block_device }
		s_ififo { .fifo }
		s_iflnk { .symbolic_link }
		s_ifsock { .socket }
		else { .unknown }
	}
}

fn permission(mode u32, r u32, w u32, x u32) FilePermission {
	return FilePermission{
		read:    mode & r != 0
		write:   mode & w != 0
		execute: mode & x != 0
	}
}

// get_mode returns the type and the permissions of the file.
pub fn (st Stat) get_mode() FileMode {
	return FileMode{
		typ:    st.get_filetype()
		owner:  permission(st.mode, s_irusr, s_iwusr, s_ixusr)
		group:  permission(st.mode, s_irgrp, s_iwgrp, s_ixgrp)
		others: permission(st.mode, s_iroth, s_iwoth, s_ixoth)
	}
}

// inode returns the mode, size and modification time of the file or link
// `path`, or zero values.
pub fn inode(path string) FileInfo {
	attr := lstat(path) or { Stat{} }
	fm := attr.get_mode()
	return FileInfo{
		typ:    fm.typ
		owner:  fm.owner
		group:  fm.group
		others: fm.others
		size:   attr.size
		mtime:  attr.mtime
	}
}

// same_file reports whether `a` and `b` are the same file.
pub fn same_file(a string, b string) !bool {
	sa := stat(a) or { return error('os.same_file: cannot stat `${a}`') }
	sb := stat(b) or { return error('os.same_file: cannot stat `${b}`') }
	return sa.dev == sb.dev && sa.inode == sb.inode
}

// copy_file copies the file `src` to `dst`, with its permissions.
pub fn copy_file(src string, dst string) ! {
	mode := int(stat(src)!.mode & 0o777)
	if exists(dst) && same_file(src, dst)! {
		return error('os.copy_file: source and destination are the same file')
	}
	write_file(dst, read_file(src)!)!
	chmod(dst, mode)!
}

// Uname describes the system, like the uname command.
pub struct Uname {
pub mut:
	sysname  string
	nodename string
	release  string
	version  string
	machine  string
}

// uname describes the system.
pub fn uname() Uname {
	mut out := [5]string{}
	if C.__v_os_uname(&out[0]) != 0 {
		return Uname{}
	}
	return Uname{
		sysname:  out[0]
		nodename: out[1]
		release:  out[2]
		version:  out[3]
		machine:  out[4]
	}
}

// utime sets the access and modification times of `path`, in seconds
// since the Unix epoch.
pub fn utime(path string, actime i64, modtime i64) ! {
	if C.__v_os_utime(path, actime, modtime) != 0 {
		e := C.__v_os_errno()
		return error_with_code(posix_get_error_msg(e), e)
	}
}

// chown sets the owner and group of `path`.
pub fn chown(path string, owner int, group int) ! {
	if C.__v_os_chown(path, owner, group) != 0 {
		return error_posix()
	}
}

// truncate sets the size of the file `path` to `len`.
pub fn truncate(path string, len u64) ! {
	if C.__v_os_truncate(path, len) != 0 {
		return error_posix()
	}
}

// rename_dir renames the folder `src` to `dst`.
pub fn rename_dir(src string, dst string) ! {
	if C.__v_os_rename(src, dst) != 0 {
		code := C.__v_os_errno()
		return error_posix(
			msg:  'failed to rename ${src} to ${dst}: ${posix_get_error_msg(code)}'
			code: code
		)
	}
}

// DiskUsage is the space of a file system.
pub struct DiskUsage {
pub:
	total     u64
	available u64
	used      u64
}

// disk_usage returns the space of the file system of `path`.
pub fn disk_usage(path string) !DiskUsage {
	mut out := [3]u64{}
	if C.__v_os_disk_usage(if path == '' { '.' } else { path }, &out[0]) != 0 {
		return error('cannot get disk usage of path')
	}
	return DiskUsage{
		total:     out[0]
		available: out[1]
		used:      out[2]
	}
}

// page_size returns the size of a page of memory.
pub fn page_size() int {
	return C.__v_os_page_size()
}

// getgid returns the group id of the process.
pub fn getgid() int {
	return C.__v_os_getgid()
}

// getegid returns the effective group id of the process.
pub fn getegid() int {
	return C.__v_os_getegid()
}

// loginname returns the name of the logged in user.
pub fn loginname() !string {
	mut ok := 0
	name := C.__v_os_getlogin(&ok)
	if ok == 0 {
		return error(posix_get_error_msg(C.__v_os_errno()))
	}
	return name
}

// user_names returns the names of the users of the system.
pub fn user_names() ![]string {
	lines := read_lines('/etc/passwd')!
	mut users := []string{cap: lines.len}
	for line in lines {
		end := line.index(':') or { line.len }
		users << line[0..end]
	}
	return users
}

// posix_set_permission_bit sets (`enable`) or clears the permission bits
// `mode` of `path`.
pub fn posix_set_permission_bit(path_s string, mode u32, enable bool) {
	mut new_mode := u32(0)
	if s := stat(path_s) {
		new_mode = s.mode
	}
	if enable {
		new_mode |= mode
	} else {
		new_mode &= 0o7777 - mode
	}
	C.__v_os_chmod(path_s, int(new_mode))
}

// ensure_folder_is_writable returns an error unless `folder` is a folder
// in which files can be created.
pub fn ensure_folder_is_writable(folder string) ! {
	if !exists(folder) {
		return error_with_code('`${folder}` does not exist', 1)
	}
	if !is_dir(folder) {
		return error_with_code('`${folder}` is not a folder', 2)
	}
	if C.__v_os_try_temp_file(folder) != 0 {
		return error_with_code('folder `${folder}` is not writable', 3)
	}
}

// is_absolute reports whether `path` is absolute.
pub fn is_absolute(path string) bool {
	return path != '' && path[0] == `/`
}

// is_path_separator reports whether `c` separates the parts of paths.
pub fn is_path_separator(c u8) bool {
	return c == `/`
}

// volume_name returns the volume of `path`: '' outside Windows.
pub fn volume_name(path string) string {
	return ''
}

// short_path returns `path`: short paths are for Windows.
pub fn short_path(path string) string {
	return path
}

// user_home_dir returns the home folder of the user.
pub fn user_home_dir() !string {
	home := getenv('HOME')
	if home != '' {
		return home
	}
	return error('os: HOME is not set')
}

// user_cache_dir returns the folder for the cached files of the user.
pub fn user_cache_dir() !string {
	cache := getenv('XDG_CACHE_HOME')
	if cache != '' {
		if !is_absolute(cache) {
			return error('os: XDG_CACHE_HOME must be absolute')
		}
		return cache
	}
	return join_path(user_home_dir()!, '.cache')
}

// user_config_dir returns the folder for the configuration files of the
// user.
pub fn user_config_dir() !string {
	config := getenv('XDG_CONFIG_HOME')
	if config != '' {
		if !is_absolute(config) {
			return error('os: XDG_CONFIG_HOME must be absolute')
		}
		return config
	}
	return join_path(user_home_dir()!, '.config')
}

fn create_folder_when_it_does_not_exist(path string) {
	if is_dir(path) || is_link(path) {
		return
	}
	mut error_msg := ''
	for _ in 0 .. 10 {
		mkdir_all(path, mode: 0o700) or {
			if is_dir(path) || is_link(path) {
				return
			}
			error_msg = err.msg()
			continue
		}
		break
	}
	if is_dir(path) || is_link(path) {
		return
	}
	panic(error_msg)
}

fn xdg_home_folder(ename string, lpath string) string {
	xdg := getenv(ename)
	dir := if xdg != '' { xdg } else { join_path_single(home_dir(), lpath) }
	create_folder_when_it_does_not_exist(dir)
	return dir
}

// data_dir returns the folder for the data of the user, creating it if
// needed.
pub fn data_dir() string {
	return xdg_home_folder('XDG_DATA_HOME', '.local/share')
}

// state_dir returns the folder for the state of programs, creating it if
// needed.
pub fn state_dir() string {
	return xdg_home_folder('XDG_STATE_HOME', '.local/state')
}

// local_bin_dir returns the folder for the programs of the user, creating
// it if needed.
pub fn local_bin_dir() string {
	return xdg_home_folder('LOCAL_BIN_DIR', '.local/bin')
}

fn default_vmodules_path() string {
	hdir := home_dir()
	if hdir != '' {
		return join_path_single(hdir, '.vmodules')
	}
	return join_path_single(vtmp_dir(), '.vmodules')
}

// vmodules_paths returns the folders of V modules: those of VMODULES, or
// ~/.vmodules.
pub fn vmodules_paths() []string {
	mut path := getenv('VMODULES')
	if path == '' {
		path = default_vmodules_path()
	}
	return path.split(path_delimiter).map(it.trim_right(path_separator))
}

// vmodules_dir returns the first folder of vmodules_paths().
pub fn vmodules_dir() string {
	paths := vmodules_paths()
	if paths.len > 0 {
		return paths[0]
	}
	return default_vmodules_path()
}

// resource_abs_path returns the absolute path of the resource `path`, in
// the folder of the program or of V_RESOURCE_PATH.
pub fn resource_abs_path(path string) string {
	mut base := real_path(dir(executable()))
	vresource := getenv('V_RESOURCE_PATH')
	if vresource.len != 0 {
		base = vresource
	}
	return real_path(join_path_single(base, path))
}

// expand_tilde_to_home replaces a leading `~` of `path` with the home
// folder.
pub fn expand_tilde_to_home(path string) string {
	if path == '~' {
		return home_dir().trim_right(path_separator)
	}
	source := '~' + path_separator
	if path.starts_with(source) {
		return path.replace_once(source, home_dir().trim_right(path_separator) + path_separator)
	}
	return path
}

// exists_in_system_path reports whether the program `prog` is in PATH.
pub fn exists_in_system_path(prog string) bool {
	find_abs_path_of_executable(prog) or { return false }
	return true
}

// log prints `s` with a prefix.
pub fn log(s string) {
	println('os.log: ' + s)
}

// flush flushes the standard output of the C library.
pub fn flush() {
	C.__v_os_flush()
}

// debugger_present reports whether a debugger traces the program.
pub fn debugger_present() bool {
	return C.__v_os_debugger_present() != 0
}

// clearenv removes all environment variables.
pub fn clearenv() {
	for key, _ in environ() {
		unsetenv(key)
	}
}

// expand_env replaces the references to environment variables in `s`,
// $NAME and ${NAME}, with their values.
pub fn expand_env(s string) string {
	mut b := []u8{cap: s.len}
	mut i := 0
	for i < s.len {
		if s[i] == `$` && i + 1 < s.len {
			if s[i + 1] == `{` {
				if end := s.index_after('}', i + 2) {
					name := s[i + 2..end]
					if name.len > 0 && !name.contains_u8(0) {
						b << getenv(name).bytes()
					}
					i = end + 1
					continue
				}
				i += 2
				continue
			}
			mut j := i + 1
			if s[j].is_digit() || s[j] in [`*`, `#`, `$`, `@`, `!`, `?`, `-`] {
				j++
			} else {
				for j < s.len && (s[j].is_letter() || s[j].is_digit() || s[j] == `_`) {
					j++
				}
			}
			if j > i + 1 {
				b << getenv(s[i + 1..j]).bytes()
				i = j
				continue
			}
		}
		b << s[i]
		i++
	}
	return b.bytestr()
}

// args_after returns the program name and the arguments after the first
// `cut_word`, or all the arguments if there is no `cut_word`.
pub fn args_after(cut_word string) []string {
	if args.len == 0 {
		return []string{}
	}
	if cut_word !in args {
		return args.clone()
	}
	mut res := [args[0]]
	mut found := false
	for a in args[1..] {
		if a == cut_word {
			found = true
			continue
		}
		if found {
			res << a
		}
	}
	return res
}

// args_before returns the arguments before the first `cut_word`, or all of
// them if there is no `cut_word`.
pub fn args_before(cut_word string) []string {
	if args.len == 0 {
		return []string{}
	}
	if cut_word !in args {
		return args.clone()
	}
	mut res := [args[0]]
	for a in args[1..] {
		if a == cut_word {
			break
		}
		res << a
	}
	return res
}

// split_args splits the command line `input` into arguments, like a shell
// without expansions: blanks separate them, quotes group them, and
// backslashes escape blanks, quotes and backslashes (only quotes and
// backslashes within double quotes, and nothing within single quotes).
pub fn split_args(input string) ![]string {
	mut res := []string{}
	mut cur := []u8{}
	mut quote := u8(0)
	mut has_arg := false
	mut i := 0
	for i < input.len {
		ch := input[i]
		if quote == 0 && ch in [` `, `\t`, `\r`, `\n`] {
			if has_arg {
				res << cur.bytestr()
				cur.clear()
				has_arg = false
			}
			i++
			continue
		}
		if ch in [`'`, `"`] {
			if quote == 0 {
				quote = ch
				has_arg = true
				i++
				continue
			}
			if quote == ch {
				quote = 0
				i++
				continue
			}
		}
		if ch == `\\` && quote != `'` && i + 1 < input.len {
			next := input[i + 1]
			escapable := if quote == `"` {
				next in [`"`, `\\`]
			} else {
				next in [` `, `\t`, `\r`, `\n`, `'`, `"`, `\\`]
			}
			if escapable {
				cur << next
				has_arg = true
				i += 2
				continue
			}
		}
		cur << ch
		has_arg = true
		i++
	}
	if quote != 0 {
		return error('unterminated quote in argument list')
	}
	if has_arg {
		res << cur.bytestr()
	}
	return res
}

// path_rel returns the relative path from `basepath` to `targpath`.
pub fn path_rel(basepath string, targpath string) !string {
	nbase := norm_path(basepath)
	ntarg := norm_path(targpath)
	if nbase == ntarg {
		return '.'
	}
	if is_abs_path(nbase) != is_abs_path(ntarg) {
		return error('path_rel: cannot make "${targpath}" relative to "${basepath}"')
	}
	base := if nbase == '.' { []string{} } else { nbase.split(path_separator).filter(it != '') }
	targ := if ntarg == '.' { []string{} } else { ntarg.split(path_separator).filter(it != '') }
	mut common := 0
	for common < base.len && common < targ.len && base[common] == targ[common] {
		common++
	}
	if common < base.len && base[common] == '..' {
		return error('path_rel: cannot make "${targpath}" relative to "${basepath}"')
	}
	mut res := []string{}
	for _ in common .. base.len {
		res << '..'
	}
	res << targ[common..]
	if res.len == 0 {
		return '.'
	}
	return res.join(path_separator)
}

// existing_path returns the longest leading part of `path` that exists,
// or an error if none does.
pub fn existing_path(path string) !string {
	err := error('path does not exist')
	if path == '' {
		return err
	}
	if exists(path) {
		return path
	}
	mut recent := ''
	for i := 0; i < path.len; i++ {
		c := path[i]
		prev := if i > 0 { int(path[i - 1]) } else { -1 }
		next := if i + 1 < path.len { int(path[i + 1]) } else { -1 }
		// Skip `.` components.
		if c == `.` && (prev < 0 || prev == `/`) && (next < 0 || next == `/`) {
			continue
		}
		if c == `/` && next != `/` {
			recent = path[..i + 1]
			continue
		}
		if c != `/` && (next < 0 || next == `/`) {
			cur := path[..i + 1]
			if exists(cur) {
				recent = cur
				continue
			}
			if recent == '' {
				break
			}
			return recent
		}
	}
	return err
}

// parent_dir returns the folder that holds `path`, or ''.
pub fn parent_dir(path string) string {
	if path == '' {
		return ''
	}
	mut end := path.len
	for end > 1 && path[end - 1] == `/` {
		end--
	}
	mut pos := -1
	for i := end - 1; i >= 0; i-- {
		if path[i] == `/` {
			pos = i
			break
		}
	}
	if pos < 0 || pos == end - 1 {
		return ''
	}
	if pos == 0 {
		return path[..1]
	}
	return path[..pos]
}

// mv_by_cp copies `source` to `target`, and removes `source`.
pub fn mv_by_cp(source string, target string, opts MvParams) ! {
	cp_all(source, target, opts.overwrite)!
	if is_dir(source) {
		rmdir_all(source)!
		return
	}
	rm(source)!
}

// write_lines writes `lines`, each with a newline, to the file `path`.
pub fn write_lines(path string, lines []string) ! {
	mut f := create(path)!
	defer {
		f.close()
	}
	for line in lines {
		f.writeln(line)!
	}
}

// is_dir_empty reports whether the folder `path` is empty, or cannot be
// read.
pub fn is_dir_empty(path string) bool {
	items := ls(path) or { return true }
	return items.len == 0
}

// get_raw_stdin reads the standard input to its end.
pub fn get_raw_stdin() []u8 {
	mut res := []u8{}
	mut buf := []u8{len: 4096}
	for {
		n := C.__v_os_read(0, buf.data, buf.len)
		if n <= 0 {
			break
		}
		res << buf[..int(n)]
	}
	return res
}

// get_raw_lines reads the lines of the standard input, with their
// newlines.
pub fn get_raw_lines() []string {
	mut lines := []string{}
	for {
		line := get_raw_line()
		if line.len <= 0 {
			break
		}
		lines << line
	}
	return lines
}

// get_raw_lines_joined reads the standard input to its end.
pub fn get_raw_lines_joined() string {
	return get_raw_lines().join('')
}

// get_trimmed_lines reads the lines of the standard input, without their
// newlines.
pub fn get_trimmed_lines() []string {
	mut lines := []string{}
	for {
		line := get_raw_line()
		if line.len <= 0 {
			break
		}
		mut end := line.len
		if end > 0 && line[end - 1] == `\n` {
			end--
		}
		if end > 0 && line[end - 1] == `\r` {
			end--
		}
		lines << line[..end]
	}
	return lines
}

// input_password prints `prompt` and reads a line from the terminal
// without echoing it.
pub fn input_password(prompt string) !string {
	if is_atty(1) <= 0 || getenv('TERM') == 'dumb' {
		return error('Could not obtain password discretely.')
	}
	if C.__v_os_set_echo(0, 0) != 0 {
		return last_error()
	}
	defer {
		C.__v_os_set_echo(0, 1)
		println('')
	}
	return input_opt(prompt) or { return error('Failed to read password') }
}

// create_temp_file creates a new file in `dir` (or temp_dir()), and
// returns its path and the file, opened for reading and writing.
pub fn create_temp_file(dir string) !(string, File) {
	directory := if dir == '' { temp_dir() } else { dir }
	if !is_dir(directory) {
		return error('os.create_temp_file: `${directory}` is not a directory')
	}
	for _ in 0 .. 100 {
		mut random := open('/dev/urandom')!
		mut bytes := []u8{len: 16}
		n := random.read(mut bytes)!
		random.close()
		if n != bytes.len {
			return error('os.create_temp_file: incomplete random data')
		}
		path := join_path(directory, 'v_tmp_${bytes.hex()}')
		file := open_file(path, 'wx+', 0o600) or {
			if exists(path) {
				continue
			}
			return error('os.create_temp_file: cannot create a file in `${directory}`: ${err}')
		}
		return path, file
	}
	return error('os.create_temp_file: cannot create a unique file in `${directory}`')
}

// open_uri opens `uri` with the program of VOPEN_URI_CMD, or the first of
// xdg-open, x-www-browser, www-browser, wslview and exo-open there is.
pub fn open_uri(uri string) ! {
	mut cmd := getenv('VOPEN_URI_CMD')
	if cmd == '' {
		for provider in ['xdg-open', 'x-www-browser', 'www-browser', 'wslview', 'exo-open'] {
			if exists_in_system_path(provider) {
				cmd = provider
				break
			}
		}
	}
	if cmd == '' {
		return error('unsupported platform')
	}
	mut argv := split_args(cmd)!
	argv << uri
	result := exec(argv)
	if result.exit_code != 0 {
		return error('unable to open url: ${result.output}')
	}
}

// glob returns the sorted paths that match the patterns.  In a pattern, *
// matches any characters of a file name, and ** any files below a folder.
pub fn glob(patterns ...string) ![]string {
	mut matches := []string{}
	for pattern in patterns {
		glob_pattern(pattern, mut matches)!
	}
	matches.sort()
	return matches
}

// glob_wildcard reports whether `name` matches `pattern`, whose stars
// match any characters.
fn glob_wildcard(name string, pattern string) bool {
	parts := pattern.split('*')
	if !name.starts_with(parts[0]) {
		return false
	}
	mut pos := parts[0].len
	for i in 1 .. parts.len {
		part := parts[i]
		if part == '' {
			continue
		}
		if i == parts.len - 1 {
			return name.ends_with(part) && name.len - part.len >= pos
		}
		offset := name[pos..].index(part) or { return false }
		pos += offset + part.len
	}
	return true
}

// glob_dir adds to `matches` the entries of `dir` that match `pattern`,
// and returns the folders among them; `next` is the pattern of the next
// level, or `pattern` itself at the last level.
fn glob_dir(dir string, pattern string, next string, mut matches []string) []string {
	mut subdirs := []string{}
	if is_file(dir) {
		return subdirs
	}
	mut files := ls(dir) or { return subdirs }
	mut pat := pattern
	if pat == '*' && next != pattern && next != '' {
		// Only the folders of an intermediate level matter.
		for file in files {
			if is_dir('${dir}/${file}') {
				subdirs << '${dir}/${file}'
			}
		}
		return subdirs
	}
	if pat == '**' {
		files = walk_ext(dir, '')
		pat = next
	}
	any := pattern == '*'
	full := if pattern == '**' { next } else { pattern }
	for file in files {
		mut fpath := file
		f := if file.contains(path_separator) {
			file.all_after_last(path_separator)
		} else {
			fpath = if dir == '.' { file } else { '${dir}/${file}' }
			file
		}
		if f in ['.', '..'] || f == '' {
			continue
		}
		hit := any || (pat.contains('*') && glob_wildcard(f, full)) || f == pat
		if hit {
			if is_dir(fpath) {
				subdirs << fpath
				if next == pattern && next != '' {
					matches << fpath + path_separator
				}
			} else {
				matches << fpath
			}
		}
	}
	return subdirs
}

fn glob_pattern(pattern string, mut matches []string) ! {
	steps := pattern.split(path_separator)
	mut cwd := if pattern.starts_with(path_separator) { path_separator } else { '.' }
	// Leading `.` and `..` say where the search starts, and stay in front
	// of the results.
	mut first := 0
	mut prefix := ''
	for first + 1 < steps.len && (steps[first] == '.' || steps[first] == '..') {
		prefix += steps[first] + path_separator
		cwd = if cwd == '.' { steps[first] } else { '${cwd}/${steps[first]}' }
		first++
	}
	from := matches.len
	mut subdirs := [cwd]
	for i := first; i < steps.len; i++ {
		step := steps[i]
		next := if i + 1 == steps.len { step } else { steps[i + 1] }
		if step == '' {
			continue
		}
		if is_dir('${cwd}${path_separator}${step}') {
			dd := if cwd == '/' || cwd == '.' || cwd == '' {
				step
			} else if step == '.' || step == '/' {
				cwd
			} else {
				'${cwd}/${step}'
			}
			if i + 1 != steps.len && dd !in subdirs {
				subdirs << dd
			}
		}
		mut subs := []string{}
		for sd in subdirs {
			subs << glob_dir(sd.replace('//', '/'), step, next, mut matches)
		}
		subdirs = subs.clone()
	}
	if prefix != '' {
		walked := cwd + path_separator
		for i := from; i < matches.len; i++ {
			found := matches[i]
			matches[i] = if found.starts_with(walked) {
				prefix + found[walked.len..]
			} else {
				prefix + found
			}
		}
	}
}

// WalkParams are the options of walk_ext.
@[params]
pub struct WalkParams {
pub:
	hidden bool // whether to visit hidden files and folders
}

// WalkDirAction is what a callback of walk_dir asks it to do next.
pub enum WalkDirAction {
	proceed  // carry on with the next entry
	skip_dir // do not descend into the directory that was just reported
	stop     // end the walk
}

// WalkDirEntry describes an entry that walk_dir reports.
pub struct WalkDirEntry {
pub:
	name   string // the entry's base name, without any directory part
	is_dir bool   // true for a directory; symlinks are reported, never followed
	typ    FileType
	err    ?IError // why the entry could not be read or listed; none when it could
}

// WalkDirFn is the callback of walk_dir.
pub type WalkDirFn = fn (path string, entry WalkDirEntry) WalkDirAction

// FnWalkContextCB is the callback of walk_with_context.
pub type FnWalkContextCB = fn (voidptr, string)

struct WalkDirPending {
	path string
	name string
}

// walk_dir calls `cb` with every entry below `root`, root included, in
// lexical order, depth first, without following symbolic links.
pub fn walk_dir(root string, cb WalkDirFn) ! {
	if root == '' {
		return error('os: walk_dir needs a non-empty root path')
	}
	mut pending := [WalkDirPending{
		path: norm_path(root)
	}]
	for pending.len > 0 {
		cur := pending.pop()
		mut typ := FileType.unknown
		mut entry_err := ?IError(none)
		if attr := lstat(cur.path) {
			typ = attr.get_filetype()
		} else {
			entry_err = err
		}
		entry := WalkDirEntry{
			name:   file_name(cur.path)
			typ:    typ
			is_dir: typ == .directory
			err:    entry_err
		}
		match cb(cur.path, entry) {
			.stop {
				return
			}
			.skip_dir {
				continue
			}
			.proceed {}
		}
		if !entry.is_dir {
			continue
		}
		names := ls(cur.path) or {
			if cb(cur.path, WalkDirEntry{ ...entry, err: err }) == .stop {
				return
			}
			continue
		}
		mut children := names.map(WalkDirPending{
			path: join_path_single(cur.path, it)
			name: it
		})
		children.sort(a.name < b.name)
		for i := children.len - 1; i >= 0; i-- {
			pending << children[i]
		}
	}
}
