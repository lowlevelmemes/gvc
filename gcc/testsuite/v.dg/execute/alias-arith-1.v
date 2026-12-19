// The types of arithmetic on aliases of numbers: two values of one alias
// give the alias, and others the type that it names, but for a float's alias
// with integers.  An alias among the branches of an if is its type.
// { dg-do run }
// { dg-output-file "alias-arith-1.out" }
type Meters = int
type Deep = Meters
type Other = int
type Big = i64
type Ratio = f64
type Letter = rune
type Value = Meters | int | string

interface Any {}

const c_met = Meters(5)

fn (m Meters) str() string {
	return '${int(m)}m'
}

fn (m Meters) double() Meters {
	return m * 2
}

fn same[T](a T, b T) string {
	return T.name
}

fn pair() (Meters, int) {
	a := Meters(3)
	return a * 2, a + a
}

fn main() {
	a := Meters(7)
	b := Meters(2)
	d := Deep(4)
	o := Other(6)
	g := Big(8)
	r := Ratio(1.5)
	f := 0.5
	i := 3
	u := u8(2)
	x1 := a + b
	x2 := a + 2
	x3 := 2 * a
	x4 := a * i
	x5 := i - a
	x6 := a / d
	x7 := d % d
	x8 := a | o
	x9 := a ^ g
	println('${typeof(x1).name} ${typeof(x2).name} ${typeof(x3).name} ${typeof(x4).name} ${typeof(x5).name}')
	println('${typeof(x6).name} ${typeof(x7).name} ${typeof(x8).name} ${typeof(x9).name}')
	println('${x1} ${x2} ${x3} ${x4} ${x5} ${x6} ${x7} ${x8} ${x9}')
	y1 := a << b
	y2 := a << 2
	y3 := a >> g
	y4 := a & u
	y5 := g * a
	y6 := a ** 2
	y7 := a ** b
	y8 := c_met * 2
	println('${typeof(y1).name} ${typeof(y2).name} ${typeof(y3).name} ${typeof(y4).name} ${typeof(y5).name} ${typeof(y6).name} ${typeof(y7).name} ${typeof(y8).name}')
	println('${y1} ${y2} ${y3} ${y4} ${y5} ${y6} ${y7} ${y8}')
	z1 := r + r
	z2 := r * 2
	z3 := 2 / r
	z4 := r - 2.0
	z5 := r * f
	z6 := f + r
	z7 := r * i
	z8 := r - a
	println('${typeof(z1).name} ${typeof(z2).name} ${typeof(z3).name} ${typeof(z4).name} ${typeof(z5).name} ${typeof(z6).name} ${typeof(z7).name} ${typeof(z8).name}')
	l := Letter(`a`) + 1
	l2 := Letter(`a`) + Letter(`b`)
	println('${typeof(l).name} ${typeof(l2).name}')
	e := a * 2 + b
	e2 := (a + b) * b
	e3 := -a
	println('${typeof(e).name} ${typeof(e2).name} ${typeof(e3).name}')
	println((a + b).double())
	println(same(a, b * 2))
	p, q := pair()
	println('${typeof(p).name} ${typeof(q).name} ${p} ${q}')
	v := Value(a * 2)
	println(v is int)
	k := Any(a * 2)
	println(k is int)
	mut s := a
	s = s * 2 + 1
	s += 3
	println(s)
	w := [1, 2, 3].map(a * it)
	println('${typeof(w).name} ${w}')
	// Branches: the alias, whichever comes first.
	c := a > 1
	println((if c { a } else { i }).double())
	println((if c { i } else { a }).double())
	b3 := if c { 7 } else { a }
	println(b3.double())
	b4 := if c { a } else { b }
	println(b4.double())
	b5 := match i {
		3 { i }
		else { a }
	}
	println(b5.double())
}
