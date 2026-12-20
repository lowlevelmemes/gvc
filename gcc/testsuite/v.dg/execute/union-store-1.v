// A member of a union may be stored to in safe code, by any name, and unsafe
// code reads it, also through interfaces that are looked up at run time, which
// do not see the members of a union.
// { dg-do run }
// { dg-output-file "union-store-1.out" }

struct In {
mut:
	k int
	s string
}

union Bits {
	In
mut:
	s2 string
	n  u64
	f  [4]u8
}

interface Any {}

interface HasN {
	n u64
}

fn fill[T](mut t T) {
	$for f in T.fields {
		$if f.typ is u64 {
			t.$(f.name) = u64(7)
		}
	}
}

fn two() (int, string) {
	return 1, 'two'
}

fn main() {
	mut b := Bits{}
	b.n = 5
	println(unsafe { b.n })
	b.s2 = 'abc'
	println(unsafe { b.s2 })
	(b.n) = 6
	println(unsafe { b.n })
	mut a := 0
	a, b.s2 = two()
	println('${a} ${unsafe { b.s2 }}')
	fill(mut b)
	println(unsafe { b.n })
	ch := chan string{cap: 2}
	ch <- 'one'
	ch <- 'more'
	b.s2 = <-ch
	println(unsafe { b.s2 })
	select {
		b.s2 = <-ch {
			println(unsafe { b.s2 })
		}
	}
	unsafe {
		b.f[0] = 1
		b.In.s = 'inner'
		println(b.s)
		println(b.In.k >= 0)
		add := fn (mut s []u8) {
			s << 1
		}
		_ = add
	}
	x := Any(b)
	println(x is HasN)
}
