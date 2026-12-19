// A struct literal gives a shared field a lock of its own, which the zero
// value of the struct would not have; a global without an initializer
// starts out as the literal does, as with the official compiler.
module main

struct Stats {
mut:
	names shared map[string]int
}

__global (
	g Stats
	h = Stats{}
)

fn main() {
	a := []Stats{len: 2} // { dg-error "shared field 'Stats.names' must be initialized \\(part of struct 'Stats'\\)" }
	b := []Stats{len: 2, init: Stats{}}
	println(a.len + b.len)
}
