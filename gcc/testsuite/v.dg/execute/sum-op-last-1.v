// { dg-do run }
// The element that last() is before the value given appends another.
type Num = f64 | int

fn (a Num) + (b Num) Num {
	return Num(num(a) * 10 + num(b))
}

fn num(a Num) int {
	return match a {
		int { a }
		f64 { int(a) }
	}
}

struct Cell {
mut:
	v Num
}

fn grow(mut cells []Cell) Num {
	cells << Cell{Num(99)}
	return Num(5)
}

fn main() {
	mut a := [Cell{Num(1)}, Cell{Num(7)}]
	a.last().v += grow(mut a)
	println(a.map(num(it.v)))
	mut b := [Cell{Num(2)}, Cell{Num(8)}]
	b.first().v += grow(mut b)
	println(b.map(num(it.v)))
	mut c := [[Cell{Num(3)}], [Cell{Num(4)}]]
	c.last().last().v += Num(6)
	println(c.map(it.map(num(it.v))))
}

// { dg-output-file "sum-op-last-1.out" }
