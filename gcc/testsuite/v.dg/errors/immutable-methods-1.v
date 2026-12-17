// Methods that change an array or a map, and loops that change the
// elements, need a mutable one; nor do they change the elements in place
// through a variable that shares them with an immutable value.
module main

fn f(a []int, m map[string]int) {
	a.sort() // { dg-error "'a' is immutable, declare it with 'mut'" }
	a.sort_with_compare(fn (x &int, y &int) int { // { dg-error "'a' is immutable, declare it with 'mut'" }
		return *x - *y
	})
	a.reverse_in_place() // { dg-error "'a' is immutable, declare it with 'mut'" }
	m.delete('a') // { dg-error "'m' is immutable, declare it with 'mut'" }
	m.clear() // { dg-error "'m' is immutable, declare it with 'mut'" }
	for mut x in a { // { dg-error "'a' is immutable, it cannot be changed" }
		x++
	}
}

fn main() {
	a := [3, 1, 2]
	mut b := a
	b.sort() // { dg-error "'b' aliases mutable data from an immutable value" }
	b.delete(0) // { dg-error "'b' aliases mutable data from an immutable value" }
	b.insert(0, 4) // { dg-error "'b' aliases mutable data from an immutable value" }
	for mut x in b { // { dg-error "'b' aliases mutable data from an immutable value" }
		x++
	}
	b << 5
	mut c := a.clone()
	c.sort()
	for mut x in c {
		x++
	}
	f(a, {
		'a': 1
	})
	println('${b} ${c}')
}
