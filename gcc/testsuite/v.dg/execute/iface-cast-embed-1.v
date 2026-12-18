// Casts between interfaces at run time find the fields of the structs
// embedded in what the interface values hold.
module main

interface Node {
	name string
mut:
	count int
}

interface Element {
	Node
	tag string
}

struct Base {
	name string
mut:
	count int
}

struct Body {
	Base
	tag string
}

fn grow(mut n Node) {
	n.count = n.count + 1
}

fn main() {
	mut b := &Body{
		Base: Base{
			name: 'body'
		}
		tag:  'b'
	}
	mut e := Element(b)
	mut n := Node(e)
	grow(mut n)
	grow(mut n)
	println('${n.name} ${n.count} ${b.count} ${e.tag}')
	println(e is Node)
}

// { dg-do run }
// { dg-output "body 2 2 b(\r\n|\n|\r)true" }
