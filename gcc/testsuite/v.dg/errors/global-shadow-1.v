// As with the official V compiler, a variable does not have the name of a
// global, which is visible in every module.
@[has_globals]
module main

__global (
	gcount int
)

fn f(gcount int) int { // { dg-error "variable 'gcount' shadows a global variable" }
	return gcount
}

fn main() {
	gcount := 3 // { dg-error "variable 'gcount' shadows a global variable" }
	println(f(gcount))
}
