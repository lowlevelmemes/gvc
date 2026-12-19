// A local whose part's address another local holds lives on the heap
// where that local is returned, so that the reference does not dangle, as
// with the official compiler; so does one of a sum whose value `&(v as T)`
// refers to.
struct S {
	x int
	y int
}

@[noinline]
fn f(v int) &int {
	s := S{
		x: v
		y: v + 1
	}
	p := &s.y
	return p
}

@[noinline]
fn g(v int) &int {
	arr := [v, v + 1, v + 2]!
	p := unsafe { &arr[2] }
	return p
}

@[noinline]
fn clobber() int {
	mut a := [64]int{}
	for i in 0 .. 64 {
		a[i] = i * 1000
	}
	return a[63]
}

struct Pair {
mut:
	x int
	y int
}

type Val = int | Pair

fn mk(x int) Val {
	return Pair{
		x: x
		y: x + 1
	}
}

@[noinline]
fn direct(x int) &Pair {
	value := mk(x)
	return &(value as Pair)
}

@[noinline]
fn through(x int) &Pair {
	value := mk(x)
	p := &(value as Pair)
	return p
}

fn main() {
	a := f(1)
	b := g(10)
	c := direct(100)
	d := through(1000)
	clobber()
	println('${*a} ${*b} ${c.x} ${c.y} ${d.x} ${d.y}')
}

// { dg-output-file "part-alias-escape-1.out" }
