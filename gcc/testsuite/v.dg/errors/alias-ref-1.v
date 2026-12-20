// A mutable variable declared as an immutable reference, or as what a function
// returns of one, changes nothing that it refers to.
// { dg-do compile }

@[heap]
struct Foo {
mut:
	value int
	arr   []int
	next  &Foo = unsafe { nil }
	kids  []&Foo
}

const fixed = Foo{}

fn same(f &Foo, b bool) &Foo {
	if b {
		return f
	}
	return &Foo{}
}

fn (f &Foo) first() &Foo {
	return f.kids[0]
}

fn (f &Foo) follow() &Foo {
	return f.next
}

fn param(x &Foo) {
	mut m := x
	m.value = 1 // { dg-error "'m.value' aliases mutable data from an immutable value" }
	m.value += 1 // { dg-error "'m.value' aliases mutable data from an immutable value" }
	m.value++ // { dg-error "'m.value' aliases mutable data from an immutable value" }
	m.arr[0] = 1 // { dg-error "'m.arr.0.' aliases mutable data from an immutable value" }
	m.next.value = 1 // { dg-error "'m.next.value' aliases mutable data from an immutable value" }
}

fn main() {
	x := &Foo{}
	mut a := same(x, true)
	a.value = 1 // { dg-error "'a.value' aliases mutable data from an immutable value" }
	mut b := x.first()
	b.value = 1 // { dg-error "'b.value' aliases mutable data from an immutable value" }
	mut c := same(fixed, true)
	c.value = 1 // { dg-error "'c.value' aliases mutable data from an immutable value" }
	same(x, true).value = 1 // { dg-error "aliases mutable data from an immutable value" }
	for k in x.kids {
		mut d := k
		d.value = 1 // { dg-error "'d.value' aliases mutable data from an immutable value" }
	}
	mut e := x.follow() // What a field refers to is no part of X.
	e.value = 1
	mut y := &Foo{}
	mut f := same(y, true)
	f.value = 1
	f = y
	f.value = 2
	z := Foo{}
	f = &z // { dg-error "'z' is immutable, cannot have a mutable reference to it" }
	mut g := &x // { dg-error "'x' is immutable, cannot have a mutable reference to it" }
	_ = g
	unsafe {
		mut h := x
		h.value = 1
	}
}
