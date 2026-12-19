// { dg-do compile }
// What a `mut a ?T` parameter does not take.
struct Foo {
mut:
	n int
}

fn bump(mut a ?Foo) {
	if mut v := a {
		v.n++
	}
}

fn main() {
	a := Foo{1}
	bump(mut a) // { dg-error "immutable" }
	mut s := 'x'
	bump(mut s) // { dg-error "cannot use 'string' as 'mut .Foo' argument" }
	mut n := ?int(3)
	bump(mut n) // { dg-error "cannot use '.int' as 'mut .Foo' argument" }
	mut b := Foo{2}
	bump(b) // { dg-error "takes a 'mut' argument" }
}
