// C functions that the modules os and time declare.
// { dg-do run }
// { dg-output-file "os-c-decls-1.out" }

import os
import time

fn main() {
	dir := os.join_path(os.vtmp_dir(), 'os_c_decls_${os.getpid()}')
	os.mkdir_all(dir)!
	defer { os.rmdir_all(dir) or {} }
	os.write_file(os.join_path(dir, 'entry'), 'x')!
	d := C.opendir(&char(dir.str))
	mut names := []string{}
	for {
		ent := C.readdir(d)
		if isnil(ent) {
			break
		}
		names << unsafe { cstring_to_vstring(&char(&ent.d_name[0])) }
	}
	C.closedir(d)
	names.sort()
	println(names)
	println(C.getppid() > 0)
	t := i64(86400)
	tm := C.gmtime(&t)
	println('${tm.tm_year} ${tm.tm_yday}')
	println(C.symlink(c'entry', &char(os.join_path(dir, 'link').str)))
	println(os.is_link(os.join_path(dir, 'link')))
	println(time.unix(int(C.time(unsafe { nil }))).year > 2000)
}
