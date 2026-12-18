// An enum starts out as its first value, as with the official compiler,
// in struct fields, arrays and map lookups of missing keys, but for a flag
// enum, which starts out empty.
enum Ee {
	two = 1
	one
}

enum Ff {
	a = 5
	b = 0
}

@[flag]
enum Gg {
	x
	y
}

struct S {
	e Ee
	f Ff
	g Gg
}

fn main() {
	println(S{})
	a := []Ee{len: 2}
	println(a)
	m := map[string]Ee{}
	println(m['x'])
	println([2]Ff{})
	z := Ee.two
	println(int(z))
}

// { dg-do run }
// { dg-output "S\\\{(\r\n|\n|\r)    e: two(\r\n|\n|\r)    f: a(\r\n|\n|\r)    g: Gg\\\{\\\}(\r\n|\n|\r)\\\}(\r\n|\n|\r)\\\[two, two\\\](\r\n|\n|\r)two(\r\n|\n|\r)\\\[a, a\\\](\r\n|\n|\r)1" }
