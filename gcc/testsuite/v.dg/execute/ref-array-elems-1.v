// A value as the first element of an array literal whose elements are
// references, or references to references, to its type, or to an
// interface that it implements, is a reference to a copy of it on the
// heap, through references on the heap, as with the official compiler.

struct S {
	v int
}

interface Reader {
	read() int
}

fn (s S) read() int {
	return s.v * 10
}

type Node = S | int

type Readers = &&Reader

fn refs(n int) []&S {
	s := S{
		v: n
	}
	return [s]
}

fn refs2(n int) []&&S {
	return [S{ v: n }]
}

fn nodes(n int) []&&Node {
	return [Node(S{ v: n })]
}

fn readers(n int) []&&Reader {
	return [S{ v: n }]
}

fn readers3(n int) []&&&Reader {
	return [S{ v: n }]
}

fn readers_alias(n int) []Readers {
	return [S{ v: n }]
}

fn main() {
	a := refs(1)
	a2 := refs(2)
	println('${a[0].v} ${a2[0].v} ${voidptr(a[0]) != voidptr(a2[0])}')
	b := refs2(3)
	println((**b[0]).v)
	n := nodes(4)
	node := **n[0]
	if node is S {
		println(node.v)
	}
	r := readers(5)
	println((**r[0]).read())
	r3 := readers3(6)
	println((***r3[0]).read())
	ra := readers_alias(7)
	println((**ra[0]).read())
}

// { dg-output-file "ref-array-elems-1.out" }
