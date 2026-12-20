// The os module, compared with the official one.
import os

struct Rec {
	a int
	b u16
	c u8
}

fn main() {
	base := os.join_path(os.temp_dir(), 'gvc_os_api_${os.getpid()}')
	os.rmdir_all(base) or {}
	os.mkdir_all(base) or { panic(err) }
	defer {
		os.rmdir_all(base) or {}
	}
	os.chdir(base) or { panic(err) }
	files(base)
	stat_part(base)
	process_part()
	exec_part()
	pipes_part()
	paths_part(base)
	misc_part()
	glob_part(base)
	walk_part(base)
	mmap_part(base)
	fifo_part(base)
	errors_part(base)
}

fn files(base string) {
	p := os.join_path(base, 'a.txt')
	os.write_file(p, 'hello\nworld\r\nthird\rfourth') or { panic(err) }
	println(os.read_lines(p) or { panic(err) })
	mut f := os.open_file(p, 'r+') or { panic(err) }
	println('eof at start: ${f.eof()}')
	mut buf := []u8{len: 5}
	println('read: ${f.read(mut buf) or { -1 }} ${buf.bytestr()}')
	println('read_bytes: ${f.read_bytes(3).bytestr()}')
	println('read_bytes_at: ${f.read_bytes_at(5, 6).bytestr()}')
	mut nl := []u8{len: 100}
	f.seek(0, .start) or {}
	n := f.read_bytes_with_newline(mut nl) or { -1 }
	println('with newline: ${n} ${nl[..n].bytestr().replace('\n', '\\n')}')
	mut into := []u8{len: 4}
	println('read_bytes_into: ${f.read_bytes_into(12, mut into) or { -1 }} ${into.bytestr()}')
	println('read_from: ${f.read_from(0, mut into) or { -1 }} ${into.bytestr()}')
	f.seek(0, .end) or {}
	f.read(mut buf) or { println('read at end: ${err is os.Eof} eof=${f.eof()}') }
	f.seek(0, .start) or {}
	println('eof after seek: ${f.eof()}')
	println('write_to: ${f.write_to(0, 'HE'.bytes()) or { -1 }}')
	println('tell: ${f.tell() or { -1 }}')
	f.close()
	println(os.read_file(p) or { '' }.replace('\r', '\\r').replace('\n', '\\n'))
	f.read(mut buf) or { println('closed read: ${err}') }
	f.write('x'.bytes()) or { println('closed write: ${err}') }

	q := os.join_path(base, 'b.bin')
	mut g := os.create(q) or { panic(err) }
	r := Rec{
		a: 0x01020304
		b: 0x0506
		c: 7
	}
	g.write_struct(&r) or { panic(err) }
	g.write_raw(&r) or { panic(err) }
	g.write_le[u32](0x11223344) or { panic(err) }
	g.write_be[u32](0x11223344) or { panic(err) }
	g.write_be[i16](-2) or { panic(err) }
	g.write_u8(0xab) or { panic(err) }
	g.write_be[int](0x01020304) or { panic(err) }
	g.close()
	data := os.read_bytes(q) or { panic(err) }
	println('size=${data.len} tail=${data[2 * sizeof(Rec)..].hex()}')
	mut h := os.open(q) or { panic(err) }
	mut r2 := Rec{}
	h.read_struct(mut r2) or { panic(err) }
	println('struct ${r2.a:x} ${r2.b:x} ${r2.c}')
	r3 := h.read_raw[Rec]() or { panic(err) }
	println('raw ${r3.a:x}')
	println('le ${h.read_le[u32]() or { 0 }:x} be ${h.read_be[u32]() or { 0 }:x} i16 ${h.read_be[i16]() or { 0 }} u8 ${h.read_u8() or { 0 }:x}')
	println('be int ${h.read_be[int]() or { 0 }:x}')
	h.read_u8() or { println('read_u8 at end: ${err}') }
	println('eof=${h.eof()}')
	r4 := h.read_raw_at[Rec](0) or { panic(err) }
	println('raw_at ${r4.c}')
	h.close()
	arr := os.read_file_array[u16](q)
	println('file array ${arr.len} ${arr[0]:x}')
	os.write_file_array(q, [u16(1), 2, 3]) or { panic(err) }
	println('write_file_array ${os.read_bytes(q) or { [] }.hex()}')
	os.write_lines(q, ['x', 'y']) or { panic(err) }
	println(os.read_file(q) or { '' }.replace('\n', '|'))
	mut m := os.open_file(q, 'a') or { panic(err) }
	m.write_string('z') or {}
	m.set_line_buffered()
	m.set_unbuffered()
	mut bb := []u8{len: 8}
	println('set_buffer ${m.set_buffer(mut bb, .fully_buffered)}')
	m.close()
	println(os.read_file(q) or { '' }.replace('\n', '|'))
	os.open_file(q, 'x') or { println('x alone: ${err}') }
	os.open_file(q, 'wx') or { println('wx exists: ${err.code() == os.error_code_exist}') }
	mut w := os.open_file(q, 'w+') or { panic(err) }
	written := unsafe { w.write_ptr('abc'.str, 3) }
	println('write_ptr ${written} at ${unsafe { w.write_ptr_at('Z'.str, 1, 1) }}')
	w.close()
	println(os.read_file(q) or { '' })
	mut ro := os.open(q) or { panic(err) }
	ro.reopen(p, 'r') or { panic(err) }
	println('reopened: ${ro.read_bytes(2).bytestr()}')
	ro.close()
	os.cp(q, os.join_path(base, 'c.txt')) or { panic(err) }
	os.cp(q, os.join_path(base, 'c.txt'), fail_if_exists: true) or { println('cp fail_if_exists: ${err}'.replace(base, 'BASE')) }
	os.mv(os.join_path(base, 'c.txt'), os.join_path(base, 'd.txt'), overwrite: false) or {
		panic(err)
	}
	os.write_file(os.join_path(base, 'e.txt'), '') or {}
	os.mv(os.join_path(base, 'd.txt'), os.join_path(base, 'e.txt'), overwrite: false) or {
		println('mv no overwrite: ${err}')
	}
	println(os.exists(os.join_path(base, 'd.txt')))
	os.truncate(os.join_path(base, 'd.txt'), 2) or { panic(err) }
	println(os.read_file(os.join_path(base, 'd.txt')) or { '' })
	os.copy_file(os.join_path(base, 'd.txt'), os.join_path(base, 'f.txt')) or { panic(err) }
	os.copy_file(os.join_path(base, 'f.txt'), os.join_path(base, 'f.txt')) or { println(err) }
	println(os.is_dir_empty(base))
	os.mkdir(os.join_path(base, 'empty')) or {}
	println(os.is_dir_empty(os.join_path(base, 'empty')))
}

fn stat_part(base string) {
	p := os.join_path(base, 'a.txt')
	os.chmod(p, 0o640) or {}
	st := os.stat(p) or { panic(err) }
	println('stat size=${st.size} type=${st.get_filetype()} mode=${st.mode & 0o777:o} nlink=${st.nlink}')
	m := st.get_mode()
	println('${m.owner} ${m.group.bitmask()} ${m.others.bitmask()} ${m.bitmask():o}')
	os.symlink(p, os.join_path(base, 'link')) or { panic(err) }
	lst := os.lstat(os.join_path(base, 'link')) or { panic(err) }
	println('lstat type=${lst.get_filetype()}')
	info := os.inode(os.join_path(base, 'link'))
	println('inode ${info.typ} ${os.inode(base).typ} ${os.inode('/nonexistent').typ}')
	println('same ${os.same_file(p, os.join_path(base, 'link')) or { false }}')
	os.same_file(p, '/nonexistent') or { println(err) }
	os.utime(p, 1000000, 2000000) or { panic(err) }
	st2 := os.stat(p) or { panic(err) }
	println('utime ${st2.atime} ${st2.mtime} ${os.file_last_mod_unix(p)}')
	os.posix_set_permission_bit(p, os.s_ixusr, true)
	println('perm ${(os.stat(p) or { panic(err) }).mode & 0o777:o}')
	os.posix_set_permission_bit(p, os.s_ixusr | os.s_irgrp, false)
	println('perm ${(os.stat(p) or { panic(err) }).mode & 0o777:o}')
	os.stat('/nonexistent') or { println('stat: ${err} ${err.code()}') }
	println(os.s_ifmt)
	println('${os.s_ifdir:x} ${os.s_iflnk:x} ${os.s_isvtx:o}')
	println(os.FileType.socket)
	du := os.disk_usage(base) or { panic(err) }
	println('disk ${du.total > 0} ${du.used <= du.total}')
	println('page ${os.page_size()}')
	println('gid ${os.getgid() >= 0} ${os.getegid() >= 0}')
	u := os.uname()
	println('uname ${u.sysname != ''} ${u.machine != ''}')
	os.ensure_folder_is_writable(base) or { panic(err) }
	os.ensure_folder_is_writable('/nonexistent') or { println(err) }
	os.ensure_folder_is_writable(p) or { println(err.msg().replace(base, 'BASE')) }
	os.chown(p, -1, -1) or { println(err) }
	println('users ${(os.user_names() or { [] }).contains('root')}')
}

fn process_part() {
	mut p := os.new_process('/bin/sh')
	p.set_args(['-c', 'echo out; echo err >&2; exit 3'])
	p.set_redirect_stdio()
	p.run()
	out := p.stdout_slurp()
	errs := p.stderr_slurp()
	p.wait()
	println('out=${out.trim_space()} err=${errs.trim_space()} code=${p.code} status=${p.status}')
	p.close()
	println('status ${p.status}')

	mut q := os.new_process('cat')
	q.set_redirect_stdio_merged()
	q.run()
	q.stdin_write('piped')
	os.fd_close(q.stdio_fd[0])
	q.stdio_fd[0] = -1
	println('cat: ${q.stdout_slurp()}')
	q.wait()
	println('cat code ${q.code}')

	mut k := os.new_process('/bin/sleep')
	k.set_args(['10'])
	k.run()
	println('alive ${k.is_alive()} ${k.status}')
	k.signal_stop()
	println('stopped ${k.status}')
	k.signal_continue()
	k.signal_kill()
	k.wait()
	println('killed ${k.status} code=${k.code} err=${k.err}')

	mut e := os.new_process('/nonexistent/prog')
	e.set_redirect_stdio()
	e.run()
	eo := e.stderr_slurp()
	e.wait()
	println('nonexistent: code=${e.code} err=${eo.all_before(';')}')

	mut nf := os.new_process('no_such_program_xyz')
	nf.set_redirect_stdio()
	nf.run()
	nfo := nf.stderr_slurp()
	nf.wait()
	println('not found: code=${nf.code} ${nfo.trim_space()}')

	mut w := os.new_process('/bin/pwd')
	w.set_work_folder('/')
	w.set_redirect_stdio()
	w.run()
	println('pwd ${w.stdout_slurp().trim_space()}')
	w.wait()

	mut en := os.new_process('/usr/bin/env')
	en.set_environment({
		'FOO': 'bar'
	})
	en.set_redirect_stdio()
	en.run()
	println('env ${en.stdout_slurp().trim_space()}')
	en.wait()

	mut si := os.new_process('/bin/cat')
	si.set_stdin_path('/etc/passwd')
	si.set_redirect_stdio()
	si.run()
	println('stdin path ${si.stdout_slurp().len > 0}')
	si.wait()

	mut rs := os.new_process('/bin/sh')
	rs.set_args(['-c', 'exit 0'])
	rs.run_stopped() or { panic(err) }
	println('run_stopped ${rs.status}')
	rs.signal_continue()
	rs.wait()
	println('after continue ${rs.status} ${rs.code}')

	println('system_args ${os.system_args(['sh', '-c', 'exit 5'])} ${os.system_args([])}')
	mut nw := os.new_process('/bin/echo')
	nw.set_args(['waited'])
	nw.wait()
	println('wait without run ${nw.status} ${nw.code}')

	mut ca := os.start_new_command_args(['sh', '-c', 'echo one; echo two >&2; printf three']) or {
		panic(err)
	}
	for !ca.eof {
		println('line: ${ca.read_line()}')
	}
	ca.close() or {}
	println('cmd args exit ${ca.exit_code}')
	mut c := os.start_new_command('echo a; echo b; exit 2') or { panic(err) } // { dg-warning "deprecated" }
	for !c.eof {
		l := c.read_line()
		println('cmd line: `${l}`')
	}
	c.close() or { println(err) }
	println('cmd exit ${c.exit_code}')
}

fn exec_part() {
	r := os.execute('echo hi; echo there >&2; exit 4')
	println('execute ${r.exit_code} ${r.output.replace('\n', '|')}')
	r2 := os.exec(['sh', '-c', 'echo x; echo y >&2'])
	println('exec ${r2.exit_code} ${r2.output.replace('\n', '|')}')
	r3 := os.exec(['no_such_program_xyz'])
	println('exec missing ${r3.exit_code} ${r3.output}')
	r4 := os.exec([])
	println('exec empty ${r4.exit_code} ${r4.output}')
	r5 := os.execute('kill -9 $$')
	println('execute killed ${r5.exit_code}')
	os.exec_opt(['false']) or { println('exec_opt: `${err}`') }
	println(unsafe { os.raw_execute('echo raw') }.output.trim_space())
	println('system ${os.system('exit 7')}')
	println('exists_in_system_path ${os.exists_in_system_path('sh')} ${os.exists_in_system_path('no_such_program_xyz')}')
	os.find_abs_path_of_executable('no_such_program_xyz') or { println(err) }
	println(os.find_abs_path_of_executable('/bin/sh') or { '' })
	println(os.quoted_path("a b'c"))
}

fn pipes_part() {
	mut p := os.pipe() or { panic(err) }
	p.write_string('through the pipe') or {}
	p.write('!'.bytes()) or {}
	mut buf := []u8{len: 4}
	println('pipe read ${p.read(mut buf) or { -1 }} ${buf.bytestr()}')
	println('slurp ${p.slurp()}')
	p.close()
	mut q := os.pipe() or { panic(err) }
	println('pending ${os.fd_is_pending(q.read_fd)}')
	os.fd_write(q.write_fd, 'data')
	println('pending ${os.fd_is_pending(q.read_fd)}')
	s, n := os.fd_read(q.read_fd, 2)
	println('fd_read ${s} ${n}')
	d := os.fd_dup(q.write_fd)
	os.fd_close(q.write_fd)
	os.fd_write(d, 'more')
	os.fd_close(d)
	println('fd_slurp ${os.fd_slurp(q.read_fd)}')
	println('fd_close -1: ${os.fd_close(-1)}')
	mut c := os.stdio_capture() or { panic(err) }
	println('captured out')
	eprintln('captured err')
	out, errs := c.finish()
	println('capture ${out} ${errs}')
}

fn paths_part(base string) {
	println(os.path_rel('/a/b/c', '/a/d') or { '' })
	println(os.path_rel('/a/b', '/a/b') or { '' })
	println(os.path_rel('a/b', 'a/b/c/d') or { '' })
	os.path_rel('/a', 'b') or { println(err) }
	os.path_rel('../a', 'b') or { println(err) }
	println(os.path_rel('.', 'x/y') or { '' })
	println(os.parent_dir('/a/b/c/'))
	println(os.parent_dir('/a'))
	println(os.parent_dir('a'))
	println('[${os.parent_dir('/')}]')
	println(os.parent_dir('a/b//'))
	println(os.existing_path(os.join_path(base, 'nope', 'deeper')) or { 'err' } == base + '/')
	println(os.existing_path('/') or { 'err' })
	os.existing_path('') or { println(err) }
	println(os.existing_path(os.join_path(base, '.', 'a.txt', 'x')) or { 'err' }.ends_with('a.txt'))
	println(os.is_absolute('/x') && !os.is_absolute('x') && !os.is_absolute(''))
	println(os.is_path_separator(`/`) && !os.is_path_separator(`\\`))
	println('[${os.volume_name('/x')}] ${os.short_path('/a/b')}')
	println(os.expand_tilde_to_home('~') == os.home_dir().trim_right('/'))
	println(os.expand_tilde_to_home('~/x') == os.home_dir().trim_right('/') + '/x')
	println(os.expand_tilde_to_home('a~/x'))
}

fn misc_part() {
	os.setenv('DOS_A', 'alpha', true)
	println(os.expand_env(r'x=$DOS_A y=${DOS_A}z w=$DOS_UNSET. $1 $$x ${} ${unterminated $'))
	println(os.split_args(r'a "b c" ' + "'d e'" + r' f\ g "h\"i" ' + r"'j\k'" + r' l\m') or { [] })
	os.split_args('a "b') or { println(err) }
	println(os.split_args('  ') or { [] })
	println(os.args_after('zz').len == os.args.len)
	println(os.args_before('zz').len == os.args.len)
	println(os.sigint_to_signal_name(9))
	println(os.sigint_to_signal_name(99))
	println(os.Signal.term)
	println(os.Signal.usr1)
	println(os.is_main_thread())
	t := spawn fn () bool {
		return os.is_main_thread()
	}()
	println(t.wait())
	println(os.error_code_noent)
	err := os.error_posix(code: 2)
	println('${err} ${os.is_not_exist(err)} ${os.is_exist(err)} ${os.is_permission_denied(os.error_posix(code: 13))}')
	println(os.error_posix(msg: 'custom', code: 5))
	println(os.posix_get_error_msg(17))
	println(os.get_error_msg(1))
	println(os.max_path_len)
	println(os.wd_at_startup != '')
	println(os.vmodules_paths().len > 0)
	println(os.sys_write + os.sys_creat)
	_ := os.debugger_present()
	os.log('message')
	os.flush()
	os.signal_opt(.usr1, fn (s os.Signal) {
		println('got ${s}')
	}) or { panic(err) }
	prev := os.signal_opt(.usr1, fn (s os.Signal) {
		println('second ${s}')
	}) or { panic(err) }
	println(prev != unsafe { nil })
	os.signal_ignore(.usr2)
	os.execute('kill -USR2 ${os.getpid()}')
	println('ignored usr2')
	l := os.loginname() or { 'none' }
	println(l != '')
	println(os.Uname{} == os.Uname{})
}

fn glob_part(base string) {
	g := os.join_path(base, 'g')
	os.mkdir_all(os.join_path(g, 'sub', 'deep')) or {}
	for f in ['a.v', 'b.v', 'c.txt', '.hidden.v', 'sub/d.v', 'sub/e.c', 'sub/deep/f.v', 'abc_test.v'] {
		os.write_file(os.join_path(g, f), '') or {}
	}
	os.chdir(g) or {}
	println(os.glob('*.v') or { [] })
	println(os.glob('*') or { [] })
	println(os.glob('sub/*') or { [] })
	println(os.glob('*/*.v') or { [] })
	println(os.glob('**/*.v') or { [] })
	println(os.glob('a*') or { [] })
	println(os.glob('*_test.v', '*.txt') or { [] })
	println(os.glob('./sub/*.v') or { [] })
	println(os.glob('a*c*') or { [] })
	println(os.glob(os.join_path(g, '*.txt')) or { [] }.map(it.all_after_last('/')))
	println(os.walk_ext(g, '.v').map(it.all_after(g)).sorted())
	println(os.walk_ext(g, '.v', hidden: true).map(it.all_after(g)).sorted())
	os.chdir(base) or {}
}

@[heap]
struct Seen {
mut:
	items []string
}

fn walk_part(base string) {
	g := os.join_path(base, 'g')
	mut seen := &Seen{}
	os.walk_dir(g, fn [mut seen, g] (path string, e os.WalkDirEntry) os.WalkDirAction {
		seen.items << '${path.all_after(g)}:${e.name}:${e.is_dir}:${e.typ}'
		if e.name == 'deep' {
			return .skip_dir
		}
		return .proceed
	}) or { panic(err) }
	println(seen.items)
	mut first := &Seen{}
	os.walk_dir(g, fn [mut first] (path string, e os.WalkDirEntry) os.WalkDirAction {
		first.items << e.name
		return if first.items.len == 3 { .stop } else { .proceed }
	}) or {}
	println(first.items)
	os.walk_dir('', fn (path string, e os.WalkDirEntry) os.WalkDirAction {
		return .proceed
	}) or { println(err) }
	mut errs := &Seen{}
	os.walk_dir('/nonexistent_dir', fn [mut errs] (path string, e os.WalkDirEntry) os.WalkDirAction {
		errs.items << '${e.name} ${e.err != none}'
		return .proceed
	}) or {}
	println(errs.items)
}

fn mmap_part(base string) {
	p := os.join_path(base, 'm.bin')
	mut m := os.mmap_create(p, 8) or { panic(err) }
	println('mmap len ${m.len()}')
	unsafe {
		mut b := m.bytes()
		b[0] = `A`
		b[7] = `Z`
	}
	m.sync() or { panic(err) }
	m.close()
	m.sync() or { println(err) }
	println(os.read_bytes(p) or { [] }.hex())
	mut r := os.mmap_open(p, .read_only) or { panic(err) }
	println('read ${unsafe { r.bytes() }[7].ascii_str()}')
	r.sync() or { println(err) }
	r.close()
	os.mmap_create(p, 0) or { println(err) }
	os.write_file(os.join_path(base, 'empty.bin'), '') or {}
	os.mmap_open(os.join_path(base, 'empty.bin'), .read_only) or {
		println(err.msg().replace(base, 'BASE'))
	}
	os.mmap_open('/nonexistent', .read_only) or { println(err) }
}

fn fifo_part(base string) {
	p := os.join_path(base, 'fifo')
	t := spawn fn [p] () string {
		mut f := os.fifo_server(p, 0o600) or { return 'server: ${err}' }
		mut buf := []u8{len: 64}
		n := f.read(mut buf) or { return 'read: ${err}' }
		got := buf[..n].bytestr()
		f.read(mut buf) or {
			f.close()
			return got + ' then eof ${err is os.Eof}'
		}
		f.close()
		return got
	}()
	for !os.exists(p) {
	}
	mut c := os.fifo_client(p) or { panic(err) }
	c.write('via fifo'.bytes()) or { panic(err) }
	c.close()
	println(t.wait())
	os.fifo_client(os.join_path(base, 'a.txt')) or { println(err.msg().replace(base, 'BASE')) }
}

fn errors_part(base string) {
	os.open('/nonexistent/x') or { println('open: ${err} ${err.code()}') }
	os.create('/nonexistent/x') or { println('create: ${err}') }
	os.open_append('/nonexistent/x') or { println('append: ${err}') }
	os.open_file('/nonexistent/x', 'r') or { println('open_file: ${err}') }
	os.vfopen('/nonexistent/x', 'r') or { println('vfopen: ${err}') }
	os.vfopen('', 'r') or { println('vfopen: ${err}') }
	f := os.vfopen(os.join_path(base, 'a.txt'), 'r') or { panic(err) }
	println(unsafe { os.fileno(f) } > 2)
	println(os.FileNotOpenedError{}.msg())
	println(os.SizeOfTypeIs0Error{}.msg())
	println(os.ExecutableNotFoundError{}.msg())
	println(os.config_dir() or { '' } != '')
	os.rename_dir('/nonexistent/a', '/nonexistent/b') or { println(err) }
	os.chdir('/nonexistent') or { println(err) }
	os.rm('/nonexistent') or { println(err) }
	os.mkdir('/nonexistent/a/b') or { println(err) }
	os.ls('/nonexistent') or { println(err) }
	os.ls('') or { println(err) }
	os.read_file('/nonexistent') or { println(err) }
	os.create_temp_file('/nonexistent') or { println(err) }
	path, mut tf := os.create_temp_file('') or { panic(err) }
	tf.write_string('tmp') or {}
	tf.close()
	println('${path.all_after_last('/').len} ${os.read_file(path) or { '' }}')
	os.rm(path) or {}
	_ := os.data_dir()
	_ := os.state_dir()
	println(os.user_home_dir() or { '' } == os.home_dir())
	println(os.user_config_dir() or { '' } != '')
	println(os.user_cache_dir() or { '' } != '')
	mut res := os.Result{
		exit_code: 1
		output:    'x'
	}
	unsafe { res.free() }
}

// { dg-output-file "os-api-1.out" }
