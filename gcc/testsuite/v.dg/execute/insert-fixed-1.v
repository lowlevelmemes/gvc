// As with the official compiler, insert() and prepend() of a fixed array
// of the elements of an array insert its elements, from a local, from a
// local whose address escapes, from a mut parameter, while a fixed array
// that is an element is inserted whole.
struct FixedRef {
	p &[2]int
}

fn keep_fixed_ref(p &[2]int) FixedRef {
	return FixedRef{
		p: p
	}
}

fn insert_from_mut_fixed_param(mut a []int, mut f [2]int) {
	a.insert(1, f)
	a.prepend(f)
}

fn main() {
	mut a := [3, 4]
	fixed := [7, 8]!
	a.insert(a.len, fixed)
	a.prepend(fixed)
	println(a)
	mut words := ['c']
	word_pair := ['a', 'b']!
	words.insert(1, word_pair)
	words.prepend(word_pair)
	println(words)
	mut b := [3, 4]
	escaping := [9, 10]!
	kept := keep_fixed_ref(&escaping)
	b.insert(0, escaping)
	println(b)
	println(unsafe { (*kept.p)[1] })
	mut c := [0]
	mut f := [1, 2]!
	insert_from_mut_fixed_param(mut c, mut f)
	println(c)
	mut rows := [][2]int{}
	rows.insert(0, [1, 2]!)
	rows.prepend([5, 6]!)
	println(rows)
}

// { dg-output-file "insert-fixed-1.out" }
