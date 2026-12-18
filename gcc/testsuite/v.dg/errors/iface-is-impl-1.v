// As with the official compiler, only types that implement an interface
// are tested for, matched on and narrowed to in its values; interfaces
// are, whether or not a type implements both.
module main

interface Animal {
	speak() string
}

struct Dog {}

fn (d Dog) speak() string {
	return 'woof'
}

struct Rock {}

interface Other {
	z() int
}

fn main() {
	a := Animal(Dog{})
	println(a is Dog)
	println(a is Rock) // { dg-error "'Rock' does not implement interface 'Animal': missing method .speak." }
	println(a is &Rock) // { dg-error "'&Rock' does not implement interface 'Animal'" }
	println(a is Other)
	match a {
		Dog { println('dog') }
		Rock { println('rock') } // { dg-error "'Rock' does not implement interface 'Animal'" }
		else {}
	}
}
