// { dg-do run { target { x86_64-*-linux* aarch64-*-linux* } } }
// Closures need no memory that is writable and executable at once.
import os

fn main() {
	mut fs := []fn () int{}
	for i in 0 .. 3000 {
		fs << fn [i] () int {
			return i * 2
		}
	}
	mut sum := 0
	for f in fs {
		sum += f()
	}
	println(sum)
	maps := os.read_file('/proc/self/maps') or { panic(err) }
	mut wx := 0
	for line in maps.split_into_lines() {
		perms := line.fields()[1] or { '' }
		if perms.contains('w') && perms.contains('x') {
			wx++
			eprintln(line)
		}
	}
	println('${maps.len > 0} ${wx}')
}

// { dg-output-file "closure-wx-1.out" }
