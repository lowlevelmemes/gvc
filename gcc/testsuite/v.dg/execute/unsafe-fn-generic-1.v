// { dg-do run }
// { dg-output-file "unsafe-fn-generic-1.out" }
// The official compiler checks generic functions for nothing that needs unsafe
// code, so the body of an @[unsafe] one may have it outside unsafe blocks, but
// indexes are checked there too.

struct Va {
mut:
	n int
}

union Uu {
	a u32
	b [4]u8
}

@[unsafe]
fn work[T](val &T, p &Va, u Uu, v voidptr) T {
	mut q := val
	*q = T(6)
	println(p[0].n)
	r := p + 1
	println(isnil(r))
	println(u.a)
	w := &T(v)
	return *w
}

@[unsafe]
fn at[T](a []T, i int) T {
	defer {
		if msg := recover() {
			println(msg)
		}
	}
	return a[i]
}

fn main() {
	mut x := 5
	println(unsafe { work(&x, &Va{7}, Uu{ a: 8 }, &x) })
	println(x)
	println(unsafe { at([1, 2], 1) })
	println(unsafe { at([1, 2], 2) })
}
