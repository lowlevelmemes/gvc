// A reference to an interface value passes where an interface value is
// expected as the value it refers to.
interface Animal {
	name() string
}

struct Dog {
	breed string
}

fn (d Dog) name() string {
	return 'Dog'
}

fn kind(a Animal) string {
	return if a is Dog { 'dog ${a.breed}' } else { 'other' }
}

fn on_ptr(a &Animal) {
	println(kind(a))
	b := Animal(a)
	println(kind(b))
	println(a is Dog)
	arr := [a]
	println(typeof(arr).name)
	mut vals := []Animal{}
	vals << a
	println(kind(vals[0]))
}

fn main() {
	on_ptr(Dog{'lab'})
	d := Dog{'pug'}
	on_ptr(&d)
}

// { dg-do run }
// { dg-output-file "iface-ref-deref-1.out" }
