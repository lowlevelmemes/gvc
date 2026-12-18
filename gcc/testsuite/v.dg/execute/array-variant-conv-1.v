// As with the official compiler, an array of a variant of a sum converts
// to an array of the sum, one element after the other, also into a sum
// whose variant is an array of the sum; an array that is a variant of
// the sum is one element of an array of the sum, but for the result of a
// call, which appends its elements.
module main

type Animal = Cat | Dog

struct Cat {
	n int
}

struct Dog {}

type Prim = []Prim | int

type Child = []Child | int

fn count(a []Animal) int {
	return a.len
}

fn prims() []Prim {
	return [Prim(1), Prim(2)]
}

fn main() {
	cats := [Cat{1}, Cat{2}]
	println(count(cats))
	mut zoo := []Animal{}
	zoo << cats
	println(zoo.len)
	mut args := []Prim{}
	args << [Prim(1), Prim(2)]
	println(args.len)
	args << prims()
	println(args.len)
	ints := [1, 2, 3]
	c := Child(ints)
	if c is []Child {
		println(c.len)
		println(c[2] as int)
	}
}

// { dg-do run }
// { dg-output "2(\r\n|\n|\r)2(\r\n|\n|\r)1(\r\n|\n|\r)3(\r\n|\n|\r)3(\r\n|\n|\r)3" }
