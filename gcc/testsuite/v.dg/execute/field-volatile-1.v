// `volatile` names a field where a type follows it, and marks one where a
// name does.
struct S {
mut:
	volatile u8
	mut      u8
	pub      int = 3
	volatile reg &u32 = unsafe { nil }
}

fn main() {
	mut s := S{
		volatile: 12
		mut:      4
	}
	s.volatile++
	println('${s.volatile} ${s.mut} ${s.pub} ${isnil(s.reg)}')
}

// { dg-output-file "field-volatile-1.out" }
