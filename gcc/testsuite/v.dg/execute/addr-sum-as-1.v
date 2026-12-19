// As V's documentation has it, the address of what `as` makes of a sum
// that is no place, as `&(f() as T)`, keeps its storage, also where the
// reference outlives the call; and as with the official compiler, `&`
// takes the values of ifs, of `?` and of literals of arrays to the heap.
// The official compiler's reference to the value of an if refers to the
// stack of the function that returns it, so that it prints garbage for
// d.y where 6 is printed here.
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

fn opt(x int) ?int {
	return x
}

@[noinline]
fn direct(x int) &Pair {
	return &(mk(x) as Pair)
}

@[noinline]
fn via_local(x int) &Pair {
	p := &(mk(x) as Pair)
	return p
}

@[noinline]
fn field(x int) &int {
	p := &(mk(x) as Pair)
	return &p.y
}

@[noinline]
fn others(c bool) (&Pair, &[]int) {
	a := &(if c { Pair{ x: 5, y: 6 } } else { Pair{} })
	d := &[7, 8]
	return a, d
}

@[noinline]
fn clobber() int {
	mut a := [64]int{}
	for i in 0 .. 64 {
		a[i] = i * 1000
	}
	return a[63]
}

fn main() {
	a := direct(1)
	b := via_local(10)
	c := field(100)
	d, f := others(true)
	e := &(opt(6)?)
	clobber()
	println('${a.x} ${a.y} ${b.x} ${b.y} ${*c}')
	println('${d.y} ${*e} ${*f}')
}

// { dg-output-file "addr-sum-as-1.out" }
