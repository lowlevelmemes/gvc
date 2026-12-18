// { dg-do run }
// { dg-output-file "sum-alias-as-1.out" }

struct Null {}

type NullAlias = Null

type Sum = Null | int
type SumA = Null | NullAlias | int

type Raw = i8
type Sp = Raw
type Off = Raw | Sp

fn main() {
	a := Sum(NullAlias{})
	println(a)
	println(a is NullAlias)
	println(a as NullAlias)
	b := SumA(NullAlias{})
	println(b)
	println(b is Null)
	println(b as Null)
	c := SumA(Null{})
	println(c as NullAlias)
	o := Off(Sp(5))
	println(o as Raw)
	p := Off(Raw(6))
	println(p as Sp)
	println(o is Raw)
}
