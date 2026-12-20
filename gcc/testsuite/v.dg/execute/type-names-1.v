// { dg-do run }
// { dg-output-file "type-names-1.out" }
// Types whose names read alike in symbols are different ones: the functions,
// tables and conversions that are made for each are its own.

interface Any {}

struct Aa {
mut:
	s string
}

struct Aa_3 {
	n int
	m int
}

struct Aa_mut {
	s string
}

struct Aa_bb {
	n int
}

struct Cc {
	s string
}

struct Bb_cc {
	s string
}

struct Box[T] {
	v T
}

struct Box_int {
	s string
	t string
}

fn (b Box[T]) show() string {
	return 'Box[T] ${b.v}'
}

fn (b Box_int) show() string {
	return 'Box_int ${b.s}'
}

struct Expect[T] {
	v T
}

fn (e Expect[[2][]int]) len() int {
	return 2
}

fn (e Expect[[][2]int]) len() int {
	return e.v.len
}

fn text[T](v T) string {
	return '${v}'
}

fn two[T, U](a T, b U) string {
	return '${a} ${b}'
}

fn local_a[T](v T) string {
	struct Local {
		n int
	}

	return '${v} ${Local{7}}'
}

fn local_b[T](v T) string {
	struct Local {
		s string
		n int
	}

	return '${v} ${Local{'s', 5}}'
}

type Fa = fn (mut Aa)

type Fb = fn (Aa_mut)

fn fa(mut a Aa) {
	a.s = 'fa'
}

fn fb(a Aa_mut) {
	println('fb ${a.s}')
}

fn what(a Any) string {
	return match a {
		[][3]int { 'array of 3 ints' }
		[3][]int { '3 arrays of ints' }
		Box[int] { 'Box[int] ${a.v}' }
		Box_int { 'Box_int ${a.t}' }
		Fa { 'a function of mut Aa' }
		Fb { 'a function of Aa_mut' }
		map[string][2]int { 'a map of 2 ints' }
		[2]map[string]int { '2 maps of ints' }
		else { 'something else' }
	}
}

fn main() {
	x := [[1, 2, 3]!, [4, 5, 6]!]
	y := [[1, 2], [3], []int{}]!
	println(text(x))
	println(text(y))
	println(text([Aa{'x'}, Aa{'y'}, Aa{'z'}]!))
	println(text(Aa_3{1, 2}))
	println(Box[int]{7}.show())
	println(Box_int{'s', 't'}.show())
	println(Expect[[2][]int]{[[1], [2]]!}.len())
	println(Expect[[][2]int]{[[1, 2]!, [3, 4]!, [5, 6]!]}.len())
	println(two(Aa_bb{1}, Cc{'c'}))
	println(two(Aa{'a'}, Bb_cc{'bc'}))
	println(local_a(5))
	println(local_a('five'))
	println(local_b(5))
	println(local_b('five'))
	m := {
		'a': [1, 2]!
	}
	n := [{
		'a': 1
	}, {
		'b': 2
	}]!
	mut l := [Any(x), Any(y), Any(Box[int]{7}), Any(Box_int{'s', 't'}), Any(m), Any(n)]
	l << fa
	l << fb
	for v in l {
		println(what(v))
	}
}
