// { dg-do run }
// { dg-output-file "literal-order-1.out" }
// The fields that a struct literal gives are evaluated in the order that it
// has them in, before the defaults of the others, and each is read before a
// later one may change what it reads.

__global seen = []int{}

fn g(n int) int {
	seen << n
	return n
}

struct In {
mut:
	p int = g(50)
	q int
	r int
}

struct Out {
	In
mut:
	a int = g(10)
	b int
	c int = g(30)
	d int
	i In
}

struct World {
mut:
	n int
	s string
	x int
	y int
	z int
}

fn (mut w World) f(k int) int {
	w.n += k
	w.s += k.str()
	return w.n
}

fn new_world() World {
	return World{
		n: 1
		s: 's'
	}
}

fn (w World) show() {
	println('${w.n} ${w.s} ${w.x} ${w.y} ${w.z}')
}

fn (o Out) show() {
	println('${seen} ${o.p} ${o.q} ${o.r} ${o.a} ${o.b} ${o.c} ${o.d} ${o.i.r}')
	seen.clear()
}

fn main() {
	Out{
		d: g(4)
		b: g(2)
	}.show()
	Out{}.show()
	Out{
		r: g(7)
		b: g(2)
		q: g(6)
	}.show()
	Out{
		i: In{
			r: g(8)
			q: g(9)
		}
		a: g(1)
	}.show()
	mut w := new_world()
	World{
		z: w.f(1)
		y: w.f(2)
		x: w.f(3)
	}.show()
	w = new_world()
	World{
		s: w.s
		n: w.n
		x: w.f(1)
	}.show()
	w = new_world()
	World{
		n: w.n
		x: w.f(1)
		y: w.n
		z: w.f(2)
	}.show()
	w = new_world()
	World{
		...w
		z: w.f(1)
		y: w.n
	}.show()
	w = new_world()
	World{w.n, w.s, w.f(1), w.n, w.f(2)}.show()
	w = new_world()
	p := &World{
		n: w.n
		x: w.f(1)
		y: w.n
	}
	p.show()
	w = new_world()
	println({
		'a': w.n
		'b': w.f(1)
		'c': w.n
	})
}
