// Values pass where references to interfaces that their types implement
// are expected, as references to new interface values holding copies.
interface Animal {
	name() string
}

struct Cat {
	n int
}

fn (c Cat) name() string {
	return 'cat${c.n}'
}

struct Dog {}

fn (d &Dog) name() string {
	return 'dog'
}

fn take(a &Animal) string {
	return a.name()
}

fn main() {
	mut animals := []&Animal{}
	animals = [Cat{1}, Dog{}]
	animals << Cat{2}
	c := Cat{3}
	animals << c
	animals << &Dog{}
	for a in animals {
		println(a.name())
	}
	println(animals)
	println(take(Cat{4}))
	println(take(c))
	x := &Animal(Cat{5})
	println(x.name())
	mut m := map[string]&Animal{}
	m['a'] = Cat{6}
	println(m['a'] or { panic('') }.name())
}

// { dg-do run }
// { dg-output-file "iface-ref-value-1.out" }
