// A mut parameter of an option takes fields and elements of options, and
// passes itself on to others.
module main

struct Box {
mut:
	v int
}

struct Holder {
mut:
	b ?Box
}

fn bump(mut b ?Box) {
	if mut b != none {
		b.v++
	}
}

fn fwd(mut b ?Box) {
	bump(mut b)
	bump(mut b)
}

fn replace(mut b ?Box) {
	b = Box{
		v: 50
	}
}

fn main() {
	mut h := Holder{
		b: Box{
			v: 1
		}
	}
	fwd(mut h.b)
	println(h.b)
	mut arr := [?Box(Box{
		v: 3
	}), none]
	bump(mut arr[0])
	replace(mut arr[1])
	println(arr)
}

// { dg-do run }
// { dg-output-file "mut-option-param-2.out" }
