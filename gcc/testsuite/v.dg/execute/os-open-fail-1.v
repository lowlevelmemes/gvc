// Failures of the C library reach V: opening a missing file fails, with
// the error number.
import os

fn main() {
	os.open('/nonexistent/file') or { println('open: ${err.code()}') }
	os.create('/nonexistent/dir/file') or { println('create: ${err.code()}') }
	os.ls('/nonexistent') or { println('ls: ${err.code()}') }
	println(os.is_dir('/nonexistent'))
	println(os.exists('/nonexistent'))
}

// { dg-output-file "os-open-fail-1.out" }
