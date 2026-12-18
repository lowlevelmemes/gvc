// As with the official compiler, the names of builtin types do not name
// constants and globals.
module main

const int = 3 // { dg-error "invalid use of reserved type 'int' as a const name" }

__global u128 = 4 // { dg-error "invalid use of reserved type 'u128' as a global name" }

fn main() {
	println(int)
}
