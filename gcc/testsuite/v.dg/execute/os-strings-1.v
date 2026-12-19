// The strings that the os module gets from the C library stay valid:
// directory entries, the working directory and paths.
import os

fn main() {
	base := os.join_path(os.temp_dir(), 'gvc_os_strings_${os.getpid()}')
	os.mkdir_all(os.join_path(base, 'sub')) or { panic(err) }
	for name in ['alpha.txt', 'beta.txt', 'gamma.txt'] {
		os.write_file(os.join_path(base, name), name) or { panic(err) }
	}
	mut names := os.ls(base) or { panic(err) }
	// Allocate and list again, so that freed memory would be reused.
	for _ in 0 .. 100 {
		_ = os.ls(base) or { panic(err) }
		_ = 'x'.repeat(100)
	}
	names.sort()
	println(names)
	os.chdir(base) or { panic(err) }
	wd := os.getwd()
	_ = os.real_path('/')
	println(wd == base || wd.ends_with(os.file_name(base)))
	println(os.real_path(os.join_path(base, 'sub')).ends_with('/sub'))
	os.chdir('/') or {}
	os.rmdir_all(base) or { panic(err) }
	println(os.exists(base))
}

// { dg-output-file "os-strings-1.out" }
