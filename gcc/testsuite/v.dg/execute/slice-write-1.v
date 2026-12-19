// As V's documentation has it, a slice whose elements are written to
// refers to the array, which is changed as much as it may be.
struct P {
mut:
	n int
}

fn (mut p P) bump() {
	p.n++
}

fn ints() {
	mut a := [1, 2, 3]!
	a[1..][0] = 8
	a[1..][1] += 10
	(a[..2])[0] = 0
	println(a)
	mut n := [[1, 2, 3]!, [4, 5, 6]!]!
	n[1][1..][0] = 9
	println(n)
}

fn structs() {
	mut fixed := [P{1}, P{2}, P{3}]!
	fixed[1..][0].n = 20
	fixed[1..][1].bump()
	println(fixed)
	mut dynamic := [P{1}, P{2}, P{3}]
	dynamic[1..][1].bump()
	dynamic[1..][0].n = 7
	println(dynamic)
}

fn main() {
	ints()
	structs()
}

// { dg-output-file "slice-write-1.out" }
