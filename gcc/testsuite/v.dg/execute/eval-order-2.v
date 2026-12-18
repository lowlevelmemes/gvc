// As with the official compiler, the bounds of slices, the fields of struct
// literals, the elements of array literals, what a map lookup looks in and
// what `in` looks for are evaluated from left to right.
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
	return [10, 20, 30, 40]
}

fn (mut l Log) dict(name string) map[string]int {
	l.calls << name
	return {
		'k': 7
	}
}

fn (mut l Log) key(name string) string {
	l.calls << name
	return 'k'
}

struct Pair {
	a int
	b int
	c []int
}

fn main() {
	mut l := Log{}
	s := l.arr('base')[l.num('lo', 1)..l.num('hi', 3)]
	println(s)
	println(l.calls)
	l.calls = []
	p := Pair{
		a: l.num('a', 1)
		b: l.num('b', 2)
		c: l.arr('c')[l.num('c.lo', 1)..]
	}
	println('${p.a} ${p.b} ${p.c}')
	println(l.calls)
	l.calls = []
	cond := true
	xs := [l.num('x0', 1), if cond {
		_ := 1
		l.num('x1', 2)
	} else {
		0
	}]
	println(xs)
	println(l.calls)
	l.calls = []
	v := l.dict('map')[l.key('key')]
	println(v)
	println(l.calls)
	l.calls = []
	println(l.num('needle', 20) in l.arr('haystack'))
	println(l.calls)
}

// { dg-do run }
// { dg-output "\\\[20, 30\\\](\r\n|\n|\r)\\\['base', 'lo', 'hi'\\\](\r\n|\n|\r)1 2 \\\[20, 30, 40\\\](\r\n|\n|\r)\\\['a', 'b', 'c', 'c\\\.lo'\\\](\r\n|\n|\r)\\\[1, 2\\\](\r\n|\n|\r)\\\['x0', 'x1'\\\](\r\n|\n|\r)7(\r\n|\n|\r)\\\['map', 'key'\\\](\r\n|\n|\r)true(\r\n|\n|\r)\\\['needle', 'haystack'\\\]" }
