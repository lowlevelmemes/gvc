// An explicit cast of an array to an array of an interface or of a sum
// boxes each element, also in arrays of arrays, as with the official
// compiler; the source keeps its own elements.
module main

interface Named {
	name() string
}

struct Item {
	n int
}

fn (i Item) name() string {
	return 'item${i.n}'
}

type NamedList = []Named

struct Circle {
	r int
}

struct Square {
	side int
}

type Shape = Circle | Square

fn main() {
	items := [Item{1}, Item{2}]
	println([]Named(items).map(it.name()))
	mut list := NamedList(items)
	list << Item{3}
	println('${list.map(it.name())} ${items.len}')
	fixed := [Item{4}, Item{5}]!
	println([]Named(fixed[..]).map(it.name()))
	maybe := ?[]Named(items)
	println((maybe or { []Named{} }).map(it.name()))
	rows := [[Item{7}], [Item{8}, Item{9}]]
	println([][]Named(rows).map(it.map(it.name())))
	shapes := []Shape([Circle{1}, Circle{2}])
	println(shapes)
	println([]Named(list).len)
}

// { dg-do run }
// { dg-output-file "array-cast-box-1.out" }
