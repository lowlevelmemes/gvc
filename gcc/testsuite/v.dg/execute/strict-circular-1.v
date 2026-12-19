// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// A struct type prints within itself once, and an array of interfaces that
// holds itself as circular.
interface Any {}

struct Wrap {
	v Any
	a []Any
}

struct Deep {
	value int
mut:
	next &Deep = unsafe { nil }
}

fn main() {
	mut root := &Deep{}
	mut cursor := root
	for i in 1 .. 80 {
		next := &Deep{
			value: i
		}
		cursor.next = next
		cursor = next
	}
	s := '${root}'
	println(s)
	mut r2 := &Deep{}
	r2.next = &Deep{
		value: 1
		next: &Deep{
			value: 2
			next: &Deep{
				value: 3
			}
		}
	}
	println(r2)
	b := [Any(1)]
	a := [Any(2), Any(b)]
	println(a)
	mut c := []Any{}
	c << Any(5)
	c << Any(c)
	println(c)
	w := Wrap{
		v: Any(Wrap{
			v: Any(3)
			a: [Any(4)]
		})
		a: [Any([Any(6)])]
	}
	println(w)
	m := {
		'x': Any({
			'y': Any(7)
		})
	}
	println(m)
}

// { dg-output-file "strict-circular-1.out" }
