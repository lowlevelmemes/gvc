// Constructs that the official compiler accepts: a bool converted to a
// float, `len` read in a match branch of several array variants, a map
// literal as the value of a block, a fixed array of references to
// references, and a smart cast value passed to a `mut` parameter of its
// declared type.
module main

type Value = []int | []string | int

fn length(v Value) int {
	return match v {
		[]int, []string { v.len }
		int { -1 }
	}
}

interface Shape {
	area() int
}

interface Big {
	Shape
	big() bool
}

struct Sq {
	s int
}

fn (q Sq) area() int {
	return q.s * q.s
}

fn (q Sq) big() bool {
	return q.s > 2
}

fn grow(mut s Shape) {
	s = Sq{10}
}

struct Box {
mut:
	s Shape
}

fn lookup(ok bool) !int {
	if ok {
		return 1
	}
	return error('missing')
}

fn main() {
	println(f64(true))
	println(f32(false))
	println(length(Value([1, 2, 3])))
	println(length(Value(['a'])))
	println(length(Value(4)))
	m := lookup(false) or {
		{
			'err': err.msg()
		}['err'].len
	}
	println(m)
	refs := unsafe { [2]&&int{} }
	println(refs.len)
	mut b := Box{
		s: Sq{3}
	}
	if b.s is Big {
		grow(mut b.s)
	}
	println(b.s.area())
}

// { dg-do run }
// { dg-output-file "misc-issue-compatible-1.out" }
