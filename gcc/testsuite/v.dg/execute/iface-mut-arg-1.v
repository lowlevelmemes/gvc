// A `mut` argument passed to a `mut` interface parameter is what the
// interface refers to, and lives on the heap if the callee may keep it.
interface Animal {
	name() string
mut:
	set_breed(b string)
}

struct Cat {
mut:
	breed string
}

fn (c &Cat) name() string {
	return 'cat ' + c.breed
}

fn (mut c Cat) set_breed(b string) {
	c.breed = b
}

struct Zoo {
mut:
	kept []Animal
}

fn change(mut a Animal, b string) {
	a.set_breed(b)
}

fn keep(mut z Zoo, mut a Animal) {
	z.kept << a
}

fn fill(mut z Zoo) {
	mut c := Cat{'tabby'}
	keep(mut z, mut c)
	c.breed = 'changed'
}

fn smash() int {
	mut x := [16]int{}
	for i in 0 .. 16 {
		x[i] = 0x41414141
	}
	return x[3]
}

fn main() {
	mut cat := Cat{'Persian'}
	change(mut cat, 'Siamese')
	println(cat.breed)
	mut z := Zoo{}
	fill(mut z)
	smash()
	println(z.kept[0].name())
	mut a := Animal(Cat{'x'})
	change(mut a, 'y')
	println(a.name())
}

// { dg-do run }
// { dg-output-file "iface-mut-arg-1.out" }
