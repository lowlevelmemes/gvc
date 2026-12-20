// { dg-do compile }
// What an immutable reference refers to cannot be changed through it: with an
// index, an append, a loop, a smart cast, nor, as V's documentation has it and
// the official compiler does not, a method.

struct Va {
mut:
	n int
	a []int
}

type Su = Va | []int | int

fn (mut v Va) inc() {
	v.n++
}

fn (v &Va) read() int {
	return v.n
}

fn f(a &[]int, m &map[string]int, v &Va, s &Su, aa &[][]int) {
	a[0] = 1 // { dg-error "cannot modify" }
	a[0]++ // { dg-error "cannot modify" }
	a << 1 // { dg-error "is immutable, declare it with 'mut' to append to it" }
	m['a'] = 1 // { dg-error "cannot modify" }
	m['a']++ // { dg-error "cannot modify" }
	aa[0][0] = 1 // { dg-error "cannot modify" }
	for mut x in a { // { dg-error "it cannot be changed" }
		x = 1
	}
	if s is Va {
		s.n = 1 // { dg-error "cannot modify" }
	}
	if s is []int {
		s[0] = 1 // { dg-error "cannot modify" }
		s << 1 // { dg-error "is immutable, declare it with 'mut' to append to it" }
	}
	v.inc() // { dg-error "'v' is an immutable reference, declare it with 'mut' to call 'inc'" }
	a.clear() // { dg-error "'a' is an immutable reference, declare it with 'mut' to call 'clear'" }
	a.sort() // { dg-error "'a' is an immutable reference, declare it with 'mut' to call 'sort'" }
	m.delete('a') // { dg-error "'m' is an immutable reference, declare it with 'mut' to call 'delete'" }
	println(a[0] + m['a'] + v.read() + aa[0][0] + a.len)
}

fn change(mut v Va, mut a []int, mut m map[string]int) {
	v.inc()
	a.clear()
	a << 1
	m['a'] = 1
}

fn main() {
	mut v := Va{}
	mut a := [1]
	mut m := {
		'a': 1
	}
	change(mut v, mut a, mut m)
	mut r := &a
	r << 2
	mut p := &v
	p.inc()
	f(&a, &m, &v, &Su(v), &[a])
	unsafe { p.inc() }
}
