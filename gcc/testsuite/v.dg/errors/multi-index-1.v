// Several parts in an index only for overloads taking SliceIndex.
struct List {
mut:
	values []int
}

fn (l List) [] (i int) int {
	return l.values[i]
}

fn (mut l List) []= (i int, v int) {
	l.values[i] = v
}

fn main() {
	a := [1, 2, 3]
	_ = a[1, 2] // { dg-error "index expression accepts one index, got 2" }
	m := {
		1: 2
	}
	_ = m[1, 2, 3] // { dg-error "index expression accepts one index, got 3" }
	mut l := List{
		values: [1, 2]
	}
	_ = l[0, 1] // { dg-error "multi-index expressions on overloaded .... require" }
	l[0, 1] = 5 // { dg-error "multi-index expressions on overloaded .... require" }
}
