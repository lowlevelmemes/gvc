// A reference to a voidptr and a reference to a reference or a function
// stand for each other in function types, as with the official compiler;
// reading a voidptr's slot as a function is for unsafe code.
struct Module {
	find fn (int, &fn (voidptr, int) int, &voidptr) int = unsafe { nil }
	look fn (&voidptr) int                              = unsafe { nil }
	deep fn (&&int) int                                 = unsafe { nil }
}

fn find_impl(n int, px_func &voidptr, pp_arg &voidptr) int {
	return n
}

fn look_impl(f &fn (voidptr, int) int) int {
	return 0
}

fn deep_impl(p &voidptr) int {
	return 0
}

fn main() {
	m := Module{
		find: find_impl
		deep: deep_impl
		look: look_impl // { dg-error "reads a voidptr as a reference to a type" }
	}
	_ = m
}
