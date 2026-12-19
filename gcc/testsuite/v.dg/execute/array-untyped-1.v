// As in the official compiler, any array passes where os and the other
// library modules that may use the untyped array expect one.
import os

fn main() {
	path := os.join_path(os.temp_dir(), 'gvc_array_untyped_${os.getpid()}')
	os.write_file_array(path, [u16(0x4241), 0x4443]) or { panic(err) }
	println(os.read_file(path) or { '' })
	os.write_file_array(path, [u8(`x`), `y`]) or { panic(err) }
	println(os.read_file(path) or { '' })
	os.write_file_array(path, [i64(0x4847464544434241)]) or { panic(err) }
	println(os.read_file(path) or { '' })
	os.rm(path) or {}
}

// { dg-output-file "array-untyped-1.out" }
