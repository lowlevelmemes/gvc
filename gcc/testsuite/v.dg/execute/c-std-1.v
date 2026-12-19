// As with the official compiler, `c_std` in compile-time conditions is
// the C dialect, which is the default, gnu11, for gvc, which generates
// no C.
fn main() {
	$if c_std == 'gnu11' {
		println('gnu11')
	} $else {
		println('other')
	}
	$if c_std != 'c99' {
		println('not c99')
	}
}

// { dg-output-file "c-std-1.out" }
