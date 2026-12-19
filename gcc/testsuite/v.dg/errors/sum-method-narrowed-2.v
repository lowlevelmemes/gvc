// A value narrowed from an interface to a type that has no method of a
// name does not have that of the interface, as V's documentation has it.
interface Adoptable {}

fn (a Adoptable) speak() string {
	return 'adopt me!'
}

struct Dog {}

fn main() {
	b := Adoptable(Dog{})
	println(b.speak())
	if b is Dog {
		println(b.speak()) // { dg-error "has no method" }
	}
}
