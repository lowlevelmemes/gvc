// As with the official compiler, a new variable declared from a narrowed
// variable alone has the type that it is narrowed to inside the branch or
// the loop that narrows it, and after `if x == none { return }`, but its
// declared type after other `if`s whose body leaves, asserts, and
// assignments.  Other expressions have the narrowed types.  An assert of
// an option compared with none narrows nothing.
struct Aa {
	x int
}

struct Bb {}

type Ss = Aa | Bb

struct Hh {
	o ?int
	s Ss
}

fn branch(o ?int) string {
	if o != none {
		y := o
		return typeof(y).name
	}
	return '-'
}

fn asserted(o ?int) string {
	assert o != none
	y := o
	return typeof(y).name
}

fn none_exit(o ?int) string {
	if o == none {
		return '-'
	}
	if o > 0 {
		y := o
		return typeof(y).name
	}
	return '-'
}

fn is_exit(s Ss) string {
	if s !is Aa {
		return '-'
	}
	t := s
	return typeof(t).name + ' ' + typeof(s).name + ' ${s.x}'
}

fn assert_is(s Ss) string {
	assert s is Aa
	t := s
	return typeof(t).name + ' ' + typeof(s).name
}

fn looped(o ?int) string {
	for o != none {
		y := o
		return typeof(y).name
	}
	return '-'
}

fn assigned(o ?int) string {
	mut x := o
	if x == none {
		x = 3
		y := x
		return typeof(y).name + ' ${x + 1}'
	}
	return '-'
}

fn field_exit(hh Hh) string {
	if hh.o == none {
		return '-'
	}
	y := hh.o
	return '${y + 1} ' + typeof(hh.o).name + ' ${hh.o + 1}'
}

fn field_branch(hh Hh) string {
	if hh.s is Aa {
		y := hh.s
		z := hh.s.x
		w := [hh.s]
		return '${y.x} ' + typeof(z).name + ' ' + typeof(w).name
	}
	return '-'
}

fn element(arr []Ss) string {
	if arr[0] is Aa {
		y := arr[0]
		return typeof(y).name
	}
	return '-'
}

fn main() {
	println(branch(1))
	println(asserted(1))
	println(none_exit(1))
	println(is_exit(Aa{1}))
	println(assert_is(Aa{1}))
	println(looped(1))
	println(assigned(none))
	println(field_exit(Hh{ o: 1, s: Aa{1} }))
	println(field_branch(Hh{ o: 1, s: Aa{1} }))
	println(element([Ss(Aa{1})]))
}

// { dg-output-file "decl-narrow-1.out" }
