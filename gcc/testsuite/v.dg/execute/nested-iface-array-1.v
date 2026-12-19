// As with the official compiler, an array of arrays passes where an array
// of arrays of an interface that their elements implement is expected, as
// a new array of new arrays of the elements boxed.
interface Named {
	name() string
}

struct Item {
	n int
}

fn (i Item) name() string {
	return 'item${i.n}'
}

fn names(rows [][]Named) []string {
	mut out := []string{}
	for row in rows {
		for x in row {
			out << x.name()
		}
	}
	return out
}

fn main() {
	rows := [[Item{3}], [Item{4}, Item{5}]]
	println(names(rows))
	mut grid := [][]Named{}
	grid = rows
	println(grid.len)
	println(grid[1][1].name())
}

// { dg-output-file "nested-iface-array-1.out" }
