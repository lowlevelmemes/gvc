// The initializer of a @[cinit] global must be constant.
fn compute() int {
	return 1
}

@[cinit]
__global (
	early = compute() // { dg-error "initializer of '@\\\[cinit\\\]' global 'early' is not constant" }
)

fn main() {
	println(early)
}
