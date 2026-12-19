// As V's documentation has it, the fields given to a struct of type
// parameters with the short syntax give them their types.
struct Box[T] {
	value T
}

fn wrap[U](b Box[U]) Box[U] {
	return b
}

struct SaveParams[T] {
	object &T
	label  string
}

struct Object {
	s string = 'a string'
}

fn save[T](p SaveParams[T]) string {
	return p.label + ': ' + p.object.s
}

struct Pair[A, B] {
	a A
	b B
}

fn describe[A, B](p Pair[A, B]) string {
	return '${typeof(p.a).name} ${typeof(p.b).name}'
}

fn main() {
	b := wrap(value: 42)
	println(typeof(b).name)
	println(b.value)
	f := wrap(value: 1.5)
	println(typeof(f).name)
	println(save(object: &Object{}, label: 'obj'))
	println(describe(a: 'x', b: [1, 2]))
}

// { dg-output-file "generic-short-struct-infer-1.out" }
