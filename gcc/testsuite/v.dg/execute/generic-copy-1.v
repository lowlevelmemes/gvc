// { dg-do run }
// { dg-output-file "generic-copy-1.out" }
// Generic functions may have variables share arrays and maps.

struct Box[T] {
mut:
	items []T
	names map[string]T
}

fn (mut b Box[T]) swap(with []T) {
	mut tmp := with.clone()
	mut mine := []T{}
	mine = tmp
	b.items = mine
	mut all := b.items
	all << with[0]
	println(all)
	println(b.items)
}

fn (b Box[T]) table() map[string]T {
	m := b.names.clone()
	n := m
	return n
}

fn payload[T](m ?map[string]T) ?map[string]T {
	x := m?
	return x
}

fn refill[T](mut val []T, with []T) {
	mut tmp := with.clone()
	val = tmp
	tmp[0] = with[1]
}

fn fill[T](mut val T) {
	$if T is $array {
		mut tmp := []int{}
		tmp << 3
		val = tmp
		tmp << 4
		println(tmp)
	}
}

fn main() {
	mut b := Box[int]{
		items: [1]
		names: {
			'a': 1
		}
	}
	b.swap([5, 6])
	println(b.table())
	println(payload[int]({
		'b': 2
	}) or { map[string]int{} })
	mut d := [1]
	refill(mut d, [7, 8])
	println(d)
	fill(mut d)
	println(d)
}
