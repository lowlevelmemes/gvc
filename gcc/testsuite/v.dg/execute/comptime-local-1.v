// Immutable locals whose values are known at compile time, in `$if`.
// { dg-output-file "comptime-local-1.out" }
const version = 123
const flag = true
const name = 'gvc'

fn main() {
	foo := version
	bar := foo
	$if bar == 123 {
		println('a')
	} $else {
		println('not a')
	}
	$if bar != 123 {
		println('not b')
	} $else $if bar != 124 {
		println('b')
	}
	n := 5
	$if n == 5 {
		println('c')
	}
	$if 123 == bar {
		println('d')
	}
	b := flag
	$if b {
		println('e')
	}
	$if !b {
		println('not f')
	} $else {
		println('f')
	}
	c := foo == 123 && true
	$if c {
		println('g')
	}
	s := name + '-x'
	$if s == 'gvc-x' {
		println('h')
	}
	k := 'abc'.len
	$if k == 3 {
		println('i')
	}
	r := `a`
	$if r == `a` {
		println('j')
	}
	f := 1.5
	$if f == 1.5 {
		println('k')
	}
	u := name.to_upper()
	$if u == 'GVC' {
		println('l')
	}
	z := false
	$if z {
		println('not m')
	} $else {
		println('m')
	}
}
