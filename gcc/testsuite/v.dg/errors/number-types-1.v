// Integers become floats, and runes keys and floats, only where V has them
// do so, and chars and floats have not all operations of integers.
// { dg-do compile }

fn half(x f64) f64 {
	return x / 2
}

fn maybe() ?f64 {
	return none
}

fn wide(x i64) f64 {
	return x // { dg-error "cannot use 'i64' as 'f64' in return value" }
}

fn main() {
	n := 5
	i := i64(5)
	r := `r`
	mut f := f32(0)
	f = 1
	f = 6 * 7
	f = n // { dg-error "cannot use 'int' as 'f32' in assignment" }
	mut d := 0.0
	d = n
	d = i // { dg-error "cannot use 'i64' as 'f64' in assignment" }
	println(half(n))
	println(half(i)) // { dg-error "cannot use 'i64' as 'f64' in argument" }
	mut l := [0.5]
	l << n
	l << r // { dg-error "cannot use 'rune' as 'f64' in append" }
	d = maybe() or { n } // { dg-error "cannot use 'int' as 'f64' in .or. block value" }
	println('${f} ${d} ${l}')
	m := {
		65: 'x'
	}
	println(m[r]) // { dg-error "cannot use 'rune' as 'int' in map key" }
	println(d & 1) // { dg-error "invalid operands to '&': 'f64' and 'f64'" }
	c := char(65)
	println(int(c + 1)) // { dg-error "invalid operands to '.': 'char' and 'char'" }
	println(c == r) // { dg-error "cannot compare 'char' with 'rune'" }
	println(u64(n) == i16(n)) // { dg-error "cannot compare 'u64' with 'i16'" }
	println(true in [1, 2]) // { dg-error "cannot compare 'bool' with 'int literal'" }
	q := match n {
		1 { u8(1) }
		else { i64(0x123456) } // { dg-error "the type of the last expression in the first match branch was an explicit 'u8', not 'i64'" }
	}
	println(q)
	p := match n {
		1 { u8(1) }
		else { 300 } // { dg-error "300 does not fit the range of 'u8'" }
	}
	println(p)
}
