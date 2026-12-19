// { dg-options "-fv-strictly-conforming" }
// As with the official compiler, T{} of a generic T that is a reference to
// a number or a string is a null reference.
module main

fn new_value[T]() T {
	return T{}
}

fn main() {
	i := new_value[&int]()
	println(voidptr(i) == unsafe { nil })
	i2 := new_value[&&string]()
	println(voidptr(i2) == unsafe { nil })
	println(voidptr(*i2) == unsafe { nil })
}

// { dg-output-file "generic-init-ref-2.out" }
