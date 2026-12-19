// { dg-do compile }
// Only @[comptime] functions return types, as with the official compiler.

fn no_attribute() type { // { dg-error "only .@.comptime.. functions can return .type." }
	return u8
}

struct Pt {}

@[comptime]
fn (p Pt) method() type { // { dg-error "a method cannot return .type." }
	return u8
}

fn main() {
}
