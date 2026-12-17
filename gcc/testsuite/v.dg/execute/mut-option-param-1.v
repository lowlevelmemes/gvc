// A mut parameter of an option of what may be mutable changes the option
// of the caller, its payload in place or the whole option, as with the
// official compiler.
module main

struct Box {
mut:
	v int
}

fn bump(mut b ?Box) {
	if mut b != none {
		b.v++
	}
}

fn reset(mut b ?Box) {
	b = Box{
		v: 100
	}
}

fn grow(mut a ?[]int) {
	if mut a != none {
		a << 9
	}
}

fn pair() (int, int) {
	return 3, 4
}

fn main() {
	mut x := ?Box(Box{
		v: 1
	})
	bump(mut x)
	println(x)
	mut y := ?Box(none)
	bump(mut y)
	println(y)
	reset(mut y)
	println(y)
	mut arr := ?[]int([1, 2])
	grow(mut arr)
	println(arr)
	t := spawn pair()
	p, q := t.wait()
	println(p + q)
}

// { dg-do run }
// { dg-output-file "mut-option-param-1.out" }
