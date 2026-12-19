// The official compiler takes an alias of a shared type for a reference, which
// is read and written without a lock.
struct Base {
	b int
}

struct Data {
	Base
mut:
	f int
}

type Alias = shared Data

struct Holder {
	d Alias
}

fn read(d Alias) int {
	return d.f
}

fn read_ref(d &Alias) int {
	return d.f + d.b
}

fn maybe() ?Alias {
	return &Data{
		f: 5
	}
}

fn main() {
	mut src := &Data{
		f: 1
	}
	d := Alias(src)
	src.f = 7
	x := d.f
	println(x)
	println(read(&Data{ f: 2 }))
	println(read_ref(&d))
	h := Holder{
		d: src
	}
	y := h.d.f
	println(y)
	o := maybe() or { return }
	z := o.f
	println(z)
	println(typeof(d).name)
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-shared-alias-1.out" }
