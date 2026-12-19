// The values of branches are passed by reference as those of calls are.
// { dg-do run }
// { dg-output-file "branch-ref-arg-1.out" }

struct Num {
	n int
}

type Ty = Num | string

interface Shape {
	area() int
}

fn (n Num) area() int {
	return n.n
}

enum Color {
	red
	blue
}

fn show(t &Ty) string {
	return t.str()
}

fn same(t &Ty) &Ty {
	return t
}

fn mk(n int) Ty {
	return Num{n}
}

fn number(p &int) int {
	return *p
}

fn text(p &string) string {
	return *p
}

fn length(p &[]int) int {
	return p.len
}

fn area(p &Shape) int {
	return p.area()
}

fn color(p &Color) string {
	return p.str()
}

fn main() {
	for c in [true, false] {
		a := mk(6)
		x := same(if c { mk(1) } else { mk(2) })
		println(x)
		println(show(match c {
			true { a }
			else { mk(4) }
		}))
		println(show(if c { a } else { Ty('s') }))
		n := 4
		println(number(if c { n } else { 3 }))
		println(text(if c { 'x' } else { 'y' }))
		println(length(if c { [1, 2] } else { [3] }))
		println(area(if c { Shape(Num{3}) } else { Shape(Num{4}) }))
		println(color(if c { Color.red } else { Color.blue }))
	}
}
