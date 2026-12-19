// { dg-do run }
// { dg-output-file "free-noop-1.out" }
// free() of a value of a type without such a method does nothing.

struct Plain {
	a []int
}

struct Own {
	id int
}

fn (o &Own) free() {
	println('free ${o.id}')
}

type Sum = Own | Plain | int

type Alias = Plain

interface Any {}

enum Kind {
	a
}

fn main() {
	s := Sum(Own{3})
	i := Any(Plain{})
	unsafe {
		s.free()
		i.free()
		Alias(Plain{}).free()
		Kind.a.free()
	}
	n := 3
	n.free()
	o := Own{4}
	unsafe { o.free() }
	println('end')
}
