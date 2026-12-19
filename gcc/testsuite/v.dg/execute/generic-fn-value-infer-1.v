// As with the official compiler, a generic function used as a value
// without type arguments takes them from the function type expected of it.
import math

fn apply_f64(value f64, f fn (f64) f64) f64 {
	return f(value)
}

struct Foo {}

fn handler[U](x U) int {
	_ := x
	return 41
}

fn run[T](h fn (T) int) int {
	return h(T{}) + 1
}

fn run_inferred[T](x T, h fn (T) int) int {
	return h(x) + 1
}

fn run_variadic[T](handlers ...fn (T) int) int {
	return handlers[0](T{}) + 1
}

fn main() {
	println(apply_f64(-1.25, math.abs))
	println(run[Foo](handler))
	println(run_inferred(Foo{}, handler))
	println(run_variadic[Foo](handler))
}

// { dg-output-file "generic-fn-value-infer-1.out" }
