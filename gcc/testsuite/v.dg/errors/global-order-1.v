// Initializers that need each other would read a null reference.
struct Item {
	n int
}

__global first = &Item{
	n: second_number()
}
__global second = &Item{ // { dg-error "the initializers of 'second' and of the global 'first' need each other, so that one of them reads a null reference" }
	n: first_number()
}

fn first_number() int {
	return first.n
}

fn second_number() int {
	return second.n
}

fn main() {
	println(first.n + second.n)
}
