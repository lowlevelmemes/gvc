// As with the official compiler, `as` casts an option to its payload
// type, which a none gives the zero value of.
module main

struct Foo {
	o ?string
	n ?int
}

fn main() {
	f := Foo{
		o: 'hello'
		n: 3
	}
	println(f.o as string)
	println((f.n as int) + 1)
	g := Foo{}
	println('[${g.o as string}]')
	println(g.n as int)
	vals := [?string('a'), ?string(none)]
	println('[${vals[1] or { '' } as string}]')
}

// { dg-do run }
// { dg-output "hello(\r\n|\n|\r)4(\r\n|\n|\r)\\\[\\\](\r\n|\n|\r)0(\r\n|\n|\r)\\\[\\\]" }
