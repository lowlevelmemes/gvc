// A type parameter of a function literal stands for a type that the
// expected function type or the enclosing generic function gives it.
module main

fn main() {
	f := fn [T](x T) T { // { dg-error "cannot infer the generic parameter 'T' of the anonymous function" }
		return x
	}
	println(f(1))
}
