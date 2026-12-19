// As the official V compiler has it, a shared struct or array is used only
// in a lock or rlock block; shared maps lock themselves for one operation.
module main

struct Counter {
mut:
	n int
}

__global (
	total shared Counter
)

fn main() {
	shared c := Counter{}
	c.n = 5 // { dg-error "'c' is 'shared' and needs an explicit 'lock' or 'rlock' block" }
	println(total.n) // { dg-error "'total' is 'shared' and needs an explicit 'lock' or 'rlock' block" }
	lock c {
		c.n = 6
	}
	rlock c {
		println(c.n)
	}
	shared a := []int{}
	a << 1
	a[0] = 2 // { dg-error "'a' is 'shared' and needs an explicit 'lock' or 'rlock' block" }
	shared m := map[string]int{}
	m['k'] = 1
}
