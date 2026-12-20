// Only unsafe code reads a member of a union, whatever names it.
// { dg-do compile }

struct In {
mut:
	s string
	a []int
}

fn (i In) show() string {
	return i.s
}

union Bits {
mut:
	s string
	a []int
	n u64
	r &int
}

union Part {
	In
	n u64
}

struct Outer {
	Bits
	x int
}

struct Copy {
	s string
}

type Either = Bits | Copy

interface Named {
	s string
}

interface Shows {
	show() string
}

fn add(mut a []int) {
	a << 1
}

fn names[T Named](t T) string {
	return t.s // { dg-error "reading a union field .or its address. requires 'unsafe'" }
}

fn reflect[T](mut t T) {
	$for f in T.fields {
		$if f.typ is string {
			println(t.$(f.name)) // { dg-error "reading a union field .or its address. requires 'unsafe'" }
		}
	}
}

fn main() {
	mut b := Bits{
		n: 5
	}
	p := Part{
		n: 5
	}
	o := Outer{}
	println(Named(b).s) // { dg-error "in a union, which only .unsafe. code reads" }
	println(Named(o).s) // { dg-error "in a union, which only .unsafe. code reads" }
	println(Shows(p).show()) // { dg-error "of a member of a union, which only .unsafe. code reads" }
	println(Copy{
		...b // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	})
	println(Either(b).s) // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	println(p.s) // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	println(p.show()) // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	println(o.s) // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	add(mut b.a) // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	b.a << 1 // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	b.a[0] = 1 // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	b.s += 'x' // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	b.n++ // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	for mut x in b.a { // { dg-error "reading a union field .or its address. requires 'unsafe'" }
		x++
	}
	show := Part.show
	println(show(p)) // { dg-error "reading a union field .or its address. requires 'unsafe'" }
	println(names(b))
	reflect(mut b)
}
