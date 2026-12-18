// As with the official compiler, Enum.from of a flag enum takes any
// combination of its flags.
module main

@[flag]
enum Perm {
	read
	write
	exec
}

fn main() {
	println(Perm.from(3) or { Perm.zero() })
	println(Perm.from(0) or { Perm.exec })
	Perm.from(9) or { println(err.msg()) }
}

// { dg-do run }
// { dg-output "Perm\\{.read \\| .write\\}(\r\n|\n|\r)Perm\\{\\}(\r\n|\n|\r)invalid value" }
