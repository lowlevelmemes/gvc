// As with the official compiler, the address of what `as` makes of a
// conversion to a sum, or of an element of the fixed array that it makes,
// keeps its storage, also where the reference outlives the call.
struct Pair {
mut:
	x int
	y int
}

type Val = int | Pair

type Arr = [2]Pair | bool

@[noinline]
fn whole(x int) &Pair {
	return &(Val(Pair{ x: x, y: x + 1 }) as Pair)
}

@[noinline]
fn element(x int) &Pair {
	return &((Arr([Pair{ x: x, y: x + 1 }, Pair{ x: x + 2, y: x + 3 }]!) as [2]Pair)[1])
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
	a := whole(1)
	b := element(10)
	c := element(20)
	clobber()
	println('${a.x} ${a.y} ${b.x} ${b.y} ${c.x} ${c.y}')
}

// { dg-output-file "addr-sum-as-3.out" }
