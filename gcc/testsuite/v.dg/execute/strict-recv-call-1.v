// The official compiler has a call of a name alone in a method of a generic
// type call the method of its receiver, rather than a function of the name.
struct Box[T] {
mut:
	v T
}

fn show(v int) string {
	return 'function ${v}'
}

fn (b Box[T]) show(v T) string {
	return 'method ${v}'
}

fn (mut b Box[T]) bump() {
	b.v++
}

fn (mut b Box[T]) all(call fn (T) string) string {
	bump()
	return show(b.v) + ' ' + call(b.v)
}

fn main() {
	mut b := Box[int]{4}
	println(b.all(show))
	println(show(1))
}

// { dg-do run }
// { dg-options "-fv-strictly-conforming" }

// { dg-output-file "strict-recv-call-1.out" }
