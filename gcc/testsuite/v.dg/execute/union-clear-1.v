// { dg-do run }
// A union that may hold an interface is cleared before it is initialized.
interface Any {}

struct Thing {
	n int
}

union Cell {
	n i64
	b [4]u8
	a Any
}

union Outer {
	cell  Cell
	bytes [sizeof(Cell)]u8
}

fn fill(n i64) i64 {
	mut a := [64]i64{}
	for i in 0 .. 64 {
		a[i] = -1 - n
	}
	return a[n % 64]
}

fn tail(n i64) []u8 {
	o := Outer{
		cell: Cell{
			n: n
		}
	}
	bytes := unsafe { o.bytes }
	return bytes[8..].clone()
}

fn main() {
	for i in 0 .. 3 {
		println('${fill(i)} ${tail(i + 1).all(it == 0)}')
	}
	c := Cell{
		a: Any(Thing{4})
	}
	t := unsafe { c.a }
	if t is Thing {
		println(t.n)
	}
}

// { dg-output-file "union-clear-1.out" }
