// The compare function of sort_with_compare takes references to the elements,
// which give a generic function literal its type argument.
module main

struct Msg {
	name string
	n    int
}

fn main() {
	mut ms := [Msg{'b', 2}, Msg{'a', 1}, Msg{'c', 0}]
	ms.sort_with_compare(fn [Msg](a &Msg, b &Msg) int {
		return if a.name < b.name { -1 } else if a.name > b.name { 1 } else { 0 }
	})
	println(ms.map(it.name))
	ms.sort_with_compare(fn (a &Msg, b &Msg) int {
		return a.n - b.n
	})
	println(ms.map(it.n))
}

// { dg-output-file "sort-compare-generic-1.out" }
