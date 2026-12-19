// { dg-do compile }
// Errors of compile-time functions that return types, as the official compiler
// has them.

@[comptime]
fn word(bits int) type {
	return if bits == 32 { u32 } else { u64 }
}

@[comptime]
fn record(names []string) type {
	mut s := $struct()
	for name in names {
		s.add_field(name, int)
	}
	return s
}

@[comptime]
fn fails(n int) type {
	if n > 3 {
		return u8
	}
	panic('no type for ${n}')
}

@[comptime]
fn number() type {
	return 5
}

@[comptime]
fn array_type() type {
	return []int
}

@[comptime]
fn endless() type {
	for {
	}
	return int
}

fn plain() int {
	return 3
}

type Dup = $comptime(record(['a', 'a'])) // { dg-error "duplicate field" }
type Bad = $comptime(record(['Bad name'])) // { dg-error "invalid field name" }
type Fails = $comptime(fails(1)) // { dg-error "no type for 1" }
type Number = $comptime(number()) // { dg-error "expected a type" }
type Array = $comptime(array_type()) // { dg-error "expected a type" }
type Endless = $comptime(endless()) // { dg-error "did not finish" }
type Plain = $comptime(plain()) // { dg-error "expected a type" }

struct User {
	a Dup
	b Bad
	c Fails
	d Number
	e Array
	f Endless
	g Plain
}

fn main() {
	x := word(32) // { dg-error "can only be called while compiling" }
	println(x)
	println(sizeof(User))
}
