// As with the official compiler, & of the name of a function taken as a
// reference to a function value is a reference to a copy of it, which is
// dereferenced, and through a field called.
type MyFn = fn () int

fn hello() int {
	return 42
}

struct Holder {
	hook &MyFn = unsafe { nil }
}

fn get_ptr() ?&MyFn {
	return &hello
}

fn main() {
	if p := get_ptr() {
		println(voidptr(*p) == voidptr(hello))
		w := *p
		println(w())
	}
	h := Holder{
		hook: &hello
	}
	println(h.hook())
}

// { dg-do run }
// { dg-output "true(\r\n|\n|\r)42(\r\n|\n|\r)42" }
