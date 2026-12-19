// What the official compiler takes for mutable though it is declared
// immutable: the elements and fields that `&` refers to, `&x` in parentheses,
// the fields that embedded structs promote and that the variants of a sum
// share, and what `for mut` iterates in constants and immutable fields.
struct Inner {
	v int
	o ?int
}

struct Middle {
	Inner
}

struct Outer {
	Middle
	items []int
}

struct First {
	size int
}

struct Second {
	size int
mut:
	n int
}

type Sized = First | Second

const numbers = [1, 2, 3]

fn first(a []int) &int {
	mut p := &a[0]
	return p
}

fn main() {
	n := 1
	mut b := (&n)
	println(*b)
	println(*first([7, 8]))
	mut o := Outer{
		items: [1, 2]
	}
	o.v = 4
	o.o = 5
	println('${o.v} ${o.o}')
	for mut x in o.items {
		x++
	}
	println(o.items)
	for mut x in numbers {
		x++
	}
	println(numbers)
	mut s := [Sized(First{1}), Second{
		size: 2
	}]
	s[0].size += 2
	s[1].size = 9
	println(s)
	fixed := [1, 2, 3]!
	for mut x in (fixed[1..])[..1] {
		x = 8
		println(x)
	}
	println(fixed)
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-immutable-1.out" }
