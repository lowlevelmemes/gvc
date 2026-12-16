// GCC-style options take the place of the official V compiler's -prod:
// -fno-assert leaves out assertions, -Dprod makes `$if prod` true, and
// -fno-bounds-check turns off index checks.

fn main() {
	assert 1 == 2
	println('assertions are not compiled')
	$if prod {
		println('prod')
	} $else {
		println('not prod')
	}
	$if no_bounds_checking {
		println('no bounds checking')
	}
	a := [1, 2, 3]
	println(a[1])
}

// { dg-do run }
// { dg-options "-fno-assert -Dprod -fno-bounds-check" }
// { dg-output-file "options-1.out" }
