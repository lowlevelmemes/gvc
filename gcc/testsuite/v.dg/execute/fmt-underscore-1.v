// { dg-do run }
// { dg-output-file "fmt-underscore-1.out" }

fn generic_default[T](value T) string {
	return '${value:_}'
}

fn main() {
	// `${x:_}` formats as `${x}` in generic functions.
	println(generic_default(1.5))
	println(generic_default('ok'))
}
