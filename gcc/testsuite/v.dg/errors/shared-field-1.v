// A struct literal gives a shared field a lock of its own, which the zero
// value of the struct would not have.
module main

struct Stats {
mut:
	names shared map[string]int
}

__global (
	g Stats // { dg-error "global 'g' needs an initializer: its shared field 'Stats.names' would have no lock; 'Stats\\{\\}' gives it one" }
	h = Stats{}
)

fn main() {
	a := []Stats{len: 2} // { dg-error "shared field 'Stats.names' must be initialized \\(part of struct 'Stats'\\)" }
	b := []Stats{len: 2, init: Stats{}}
	println(a.len + b.len)
}
