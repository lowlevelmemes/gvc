// { dg-output-file "fixed-typed-lit-1.out" }
// Fixed array literals of a given element type: `[N]T[a, b]`.
type Handler = fn () int

enum Color {
	red
	green
}

fn one() int {
	return 1
}

fn two() int {
	return 2
}

struct Cache {
mut:
	fixed [3]u64
}

fn main() {
	a := [3]u64[7, 8, 9]
	println(a)
	println(typeof(a).name)
	b := [4]f32[1, 2, 3, 4]
	println(b)
	pick := true
	h := [2]Handler[if pick { one } else { two }, two]
	println(h[0]() + h[1]())
	c := [2]Color[.green, .red]
	println(c)
	mut cache := Cache{}
	cache.fixed = [3]u64[4, 5, 6]
	println(cache.fixed)
	p := chan &&int{cap: 1}
	println(p.cap)
	d := [..]f32[1, 2, 3]
	println(typeof(d).name)
	e := [2][2]int[
		[1, 2],
		[3, 4],
	]
	println(e)
	f := [..][..]int[
		[5, 6, 7],
		[8, 9, 10],
	]
	println(typeof(f).name)
	row1 := [..]int[1, 2]
	row2 := [..]int[3, 4]
	g := [2][2]int[
		row1,
		row2,
	]
	println(g)
}
