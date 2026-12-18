// As with the official compiler, references to sums and interfaces
// compare what they refer to as references to structs do, as do options
// of such references when both hold one, and parameters of generic types
// that references instantiate; addresses taken with & and reference
// parameters still compare as addresses, but where their type defines ==.
struct S {
	v int
}

interface Shape {}

type Num = int | i64

type Loose = Num

fn (a Num) == (b Num) bool {
	return true
}

struct P {
	v int
	w int
}

fn (a P) == (b P) bool {
	return a.v == b.v
}

fn gen_eq[T](a T, b T) bool {
	return a == b
}

fn closure_eq[T](a T, b T) bool {
	cmp := fn (x T, y T) bool {
		return x == y
	}
	return cmp(a, b)
}

fn ref_eq(a &S, b &S) bool {
	return a == b
}

struct Keyed {
	key     int
	ignored int
}

fn (l &Keyed) == (r &Keyed) bool {
	return l.key == r.key
}

fn keyed_eq(a &Keyed, b &Keyed) bool {
	return a == b
}

fn main() {
	shapes := [&Shape(S{1}), &Shape(S{1}), &Shape(S{2})]
	println('${shapes[0] == shapes[1]} ${shapes[0] == shapes[2]}')
	x := &S{2}
	y := &S{2}
	println('${gen_eq(x, y)} ${ref_eq(x, y)} ${gen_eq(x, x)} ${closure_eq(x, y)}')
	oa := ?&S(&S{3})
	ob := ?&S(&S{3})
	oc := ?&S(&S{4})
	on := ?&S(none)
	on2 := ?&S(none)
	println('${oa == ob} ${oa != oc} ${oa == on} ${on == on2} ${on != oa}')
	five := Loose(Num(5))
	other := Loose(Num(5))
	p1 := &five
	p2 := &other
	println('${p1 == p2} ${!(p1 != p2)}')
	n1 := Num(1)
	n2 := Num(i64(2))
	q1 := &n1
	q2 := &n2
	println(q1 == q2)
	c := P{1, 2}
	d := P{1, 3}
	pc := &c
	pd := &d
	println(pc == pd)
	s1 := S{4}
	s2 := S{4}
	println(&s1 == &s2)
	k1 := Keyed{1, 2}
	k2 := Keyed{1, 3}
	println('${keyed_eq(&k1, &k2)} ${&k1 == &k2}')
}

// { dg-do run }
// { dg-output "true false(\r\n|\n|\r)true false true true(\r\n|\n|\r)true true false true true(\r\n|\n|\r)true true(\r\n|\n|\r)true(\r\n|\n|\r)true(\r\n|\n|\r)false(\r\n|\n|\r)true true" }
