// As with the official compiler, a fixed array has at least one element.
module main

const none_at_all = $d('none_at_all', 0)

fn main() {
	a := [0]int{} // { dg-error "fixed size cannot be zero or negative \\(fixed_size: 0\\)" }
	b := [-2]u8{} // { dg-error "fixed size cannot be zero or negative \\(fixed_size: -2\\)" }
	c := [none_at_all]int{} // { dg-error "fixed size cannot be zero or negative \\(fixed_size: 0\\)" }
	println(a.len + b.len + c.len)
}
