// A struct value is not a reference, and does not compare with nil.
struct TS {
	sec i64
}

fn main() {
	t := TS{}
	println(t == unsafe { nil }) // { dg-error "cannot compare with 'nil' because 'TS' is not a pointer" }
}
