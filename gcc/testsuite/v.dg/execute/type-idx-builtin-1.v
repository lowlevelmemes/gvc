// As with the official compiler, the builtin types have fixed indexes, to
// which a reference to one adds 65536 times its depth, also as type_idx()
// of an interface or a sum holds them.
module main

interface Any {}

type Sum = int | string

fn main() {
	println(typeof[int]().idx)
	println(typeof[u32]().idx)
	println(typeof[string]().idx)
	println(typeof[&u8]().idx)
	println(typeof[&&char]().idx)
	a := Any(5)
	println(a.type_idx())
	s := Sum('x')
	println(s.type_idx())
}

// { dg-do run }
// { dg-output "8(\r\n|\n|\r)13(\r\n|\n|\r)21(\r\n|\n|\r)65547(\r\n|\n|\r)131090(\r\n|\n|\r)8(\r\n|\n|\r)21" }
