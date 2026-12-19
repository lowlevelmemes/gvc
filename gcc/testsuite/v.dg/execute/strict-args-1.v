// What the official compiler passes to `mut` parameters and integers: a voidptr
// without unsafe, a value to a `mut p &T` of a function value, and the
// variable of a loop over a range for an integer of any type.
struct Handlers {
mut:
	list  []fn (mut &Handlers, int)
	total int
}

fn add(mut h &Handlers, n int) {
	h.total += n
}

fn (mut h Handlers) run(i int, n int) {
	h.list[i](mut h, n)
}

fn fill(mut h Handlers) {
	h.total = 50
}

fn take(n u8) int {
	return int(n)
}

fn main() {
	mut h := Handlers{}
	h.list << add
	h.list[0](mut h, 1)
	h.run(0, 5)
	println(h.total)
	mut r := voidptr(&h)
	fill(mut r)
	println(h.total)
	for i in 254 .. 256 {
		println(take(i))
	}
	a := [1, 2]
	for i in 0 .. a.len {
		println(take(i))
	}
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-args-1.out" }
