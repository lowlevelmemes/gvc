// As with the official compiler, the operands of an operator, the parts
// of an interpolation and what is indexed before its index are evaluated
// from left to right.
module main

struct Log {
mut:
	calls []string
}

fn (mut l Log) num(name string, n int) int {
	l.calls << name
	return n
}

fn (mut l Log) arr(name string) []int {
	l.calls << name
	return [10, 20, 30]
}

fn main() {
	mut l := Log{}
	_ = l.num('L', 1) + l.num('R', 2)
	println(l.calls)
	l.calls = []
	_ = l.num('L', 1) == l.num('R', 2)
	println(l.calls)
	l.calls = []
	s := '${l.num('a', 1)} ${l.num('b', 2)} ${l.num('c', 3)}'
	println(s)
	println(l.calls)
	l.calls = []
	x := l.arr('base')[l.num('index', 1)]
	println(x)
	println(l.calls)
}

// { dg-do run }
// { dg-output "\\\['L', 'R'\\\](\r\n|\n|\r)\\\['L', 'R'\\\](\r\n|\n|\r)1 2 3(\r\n|\n|\r)\\\['a', 'b', 'c'\\\](\r\n|\n|\r)20(\r\n|\n|\r)\\\['base', 'index'\\\]" }
