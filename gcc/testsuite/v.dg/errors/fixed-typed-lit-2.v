// The values of `[N]T[...]` must be N.
fn main() {
	a := [3]u64[7, 8] // { dg-error "fixed array expects 3 value\\(s\\), but got 2" }
	_ = a
}
