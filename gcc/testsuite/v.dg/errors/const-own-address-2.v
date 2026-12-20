// But its value needs none of itself.
// { dg-do compile }

struct Node {
	n    int
	next &Node = unsafe { nil }
}

const through = [Node{1, unsafe { &through[1].next.next }}, Node{2, unsafe { nil }}]! // { dg-error "constant 'through' depends on itself" }
const value = [Node{value[1].n, unsafe { nil }}, Node{2, unsafe { nil }}]! // { dg-error "constant 'value' depends on itself" }

fn main() {
	println(through.len + value.len)
}
