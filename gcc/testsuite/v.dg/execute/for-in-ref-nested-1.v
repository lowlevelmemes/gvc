// As with the official compiler, a reference to an array or a map gives
// references to its elements when iterated, and the elements that are
// references or options keep their type in `for x in &arr`, so that a
// reference to a nested array iterates by reference again, and changing
// them in `for mut x in &arr` changes copies.  A mutable parameter, also
// in parentheses, iterates its values.
struct Item {
mut:
	n int
}

fn first_copy(mut entries &map[string]Item) Item {
	for _, value in (entries) {
		mut copied := value
		copied.n += 4
		return copied
	}
	return Item{}
}

fn main() {
	mut numbers := [1, 2]
	mut other := [3]
	mut groups := [&numbers, &other]
	for values in &groups {
		println(typeof(values).name)
		for number in values {
			println(typeof(number).name)
			unsafe {
				println(*number)
			}
		}
	}
	p := &numbers
	for n in p {
		println(typeof(n).name)
	}
	opts := [?int(1), none]
	for o in &opts {
		println(typeof(o).name)
	}
	mm := {
		'x': {
			'y': 2
		}
	}
	for _, inner in &mm {
		println(typeof(inner).name)
		for _, w in inner {
			println(typeof(w).name)
		}
	}
	mut items := {
		'a': Item{1}
	}
	mut pi := &items
	println(first_copy(mut pi).n)
	println(items['a'].n)
	mut a := 1
	mut b := 2
	mut arr := [&a]
	for mut v in &arr {
		v = &b
	}
	println(*arr[0])
	mut oe := {
		'k': ?int(1)
	}
	mut ref := &oe
	for _, mut o in ref {
		o = ?int(7)
	}
	println(oe['k'] or { -1 })
}

// { dg-output-file "for-in-ref-nested-1.out" }
