// first () and last () are the elements of an array, which can be changed
// through them when the array can be, as with the official compiler.
module main

struct Item {
mut:
	n    int
	tags []string
}

struct Holder {
mut:
	items []Item
	calls int
}

fn (mut h Holder) next_items() []Item {
	h.calls++
	return h.items
}

fn bump(mut item Item) {
	item.n++
}

fn main() {
	mut items := [Item{
		n: 1
	}, Item{
		n: 2
	}]
	items.first().n += 10
	items.last().n = 20
	items.first().tags << 'tag'
	bump(mut items.last())
	println(items)
	mut rows := [[1], [2]]
	rows.last() << 3
	rows.first()[0] = 9
	println(rows)
	mut grid := [[Item{}]]
	grid.last().last().n = 8
	println(grid[0][0].n)
	mut h := Holder{
		items: [Item{}]
	}
	h.next_items().last().n = 5
	println('${h.items[0].n} ${h.calls}')
	mut empty := []Item{}
	println(empty.len)
}

// { dg-do run }
// { dg-output-file "first-last-place-1.out" }
