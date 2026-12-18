// As with the official compiler, isreftype() tells whether a value of a
// type holds a reference, also in its fields, variants and elements.
struct WithVoidptr {
	p voidptr
}

struct Plain {
	i int
}

struct WithRef {
	x &Plain
	y int
}

struct Nested {
	x Plain
mut:
	y f64
}

struct Embeds {
	WithRef
	a f32
}

struct WithString {
	s string
}

struct WithFixed {
	a [2]&Plain
}

struct WithOption {
	o ?[]int
}

type Mixed = Plain | WithString

type Flat = Plain | f64

struct Node {
	n Plain
	next ?&Node
}

fn main() {
	println('${isreftype(WithVoidptr)} ${isreftype(Plain)} ${isreftype(WithRef)}')
	println('${isreftype(Nested)} ${isreftype(Embeds)} ${isreftype(WithString)}')
	println('${isreftype(WithFixed)} ${isreftype(WithOption)} ${isreftype(Mixed)}')
	println('${isreftype(Flat)} ${isreftype(Node)} ${isreftype([3]int)}')
	println('${isreftype(map[int]int)} ${isreftype(chan int)} ${isreftype(?int)}')
}

// { dg-do run }
// { dg-output "true false true(\r\n|\n|\r)false true true(\r\n|\n|\r)true true true(\r\n|\n|\r)false true false(\r\n|\n|\r)true true false" }
