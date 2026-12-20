// The fields of packed structs that are not aligned are lent as copies.
// { dg-do run }

@[packed]
struct Packed {
mut:
	a u8
	b int
	c f64
	p Pair
}

struct Pair {
mut:
	x int
	y int
}

fn (mut p Pair) swap() {
	p.x, p.y = p.y, p.x
}

fn (p &Pair) sum() int {
	return p.x + p.y
}

fn add[T](mut x T, n T) {
	x += n
}

fn main() {
	mut p := Packed{1, 2, 3.0, Pair{4, 5}}
	add(mut p.b, 5)
	add(mut p.c, 0.5)
	p.p.swap()
	assert p.b == 7 && p.c == 3.5
	assert p.p.x == 5 && p.p.y == 4
	assert p.p.sum() == 9
}
