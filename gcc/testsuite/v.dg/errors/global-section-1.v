// A global that a linker section holds is read from the image of the
// program, before the program runs, so it must have its value statically.
module main

fn compute() int {
	return 4
}

@[_linker_section: '.requests']
__global (
	request = compute() // { dg-error "initializer of global 'request', which '@\\\[_linker_section\\\]' puts in '.requests', is not constant" }
)

fn main() {
	println(request)
}
