// type_idx() of interface and sum values is the index of the type held,
// as typeof(T).idx has it, and 0 for an interface that holds nothing.
// { dg-options "-fv-strictly-conforming" }
interface Sp {
	s() string
}

struct A {}

fn (a A) s() string {
	return 'a'
}

struct B {}

fn (b B) s() string {
	return 'b'
}

type Sum = A | B

struct Cfg {
	r Sp
}

fn main() {
	x := Sp(A{})
	y := Sp(B{})
	println(x.type_idx() > 0)
	println(x.type_idx() == y.type_idx())
	println(x.type_idx() == Sp(A{}).type_idx())
	println(x.type_idx() == typeof[A]().idx)
	c := Cfg{}
	println(c.r.type_idx())
	s := Sum(B{})
	println(s.type_idx() == typeof[B]().idx)
	println(x.type_name())
}

// { dg-do run }
// { dg-prune-output "note" }
// { dg-output-file "type-idx-1.out" }
