// As with the official compiler, the names of builtin types do not name
// variables, parameters and loop variables.
module main

fn f(i8 int) int { // { dg-error "invalid use of reserved type 'i8' as a parameter name" }
	return i8
}

fn g() ?int {
	return 1
}

fn main() {
	for u8 in [1, 2] { // { dg-error "invalid use of reserved type 'u8' as a loop variable name" }
		println(u8)
	}
	mut string := 1 // { dg-error "invalid use of reserved type 'string' as a variable name" }
	string++
	if u32 := g() {
		println(u32)
	}
	byte := 2
	println('${f(2)} ${string} ${byte}')
}
