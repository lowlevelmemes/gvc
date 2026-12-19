// { dg-do run }
// As with the official compiler, an option of a function may be an explicit
// type argument, unlike the other options.

struct Holder[T] {
	f T
}

fn name[T]() string {
	return typeof[T]().name
}

fn is_option_fn[T]() bool {
	$if T is ?fn (int) int {
		return true
	} $else {
		return false
	}
}

fn id[T](x T) T {
	return x
}

fn twice(a int) int {
	return a * 2
}

fn main() {
	println(name[?fn (int) int]())
	println(name[fn (int) int]())
	println(is_option_fn[?fn (int) int]())
	println(is_option_fn[fn (int) int]())
	f := id[?fn (int) int](twice)
	if g := f {
		println(g(4))
	}
}

// { dg-output-file "fn-option-targ-1.out" }
