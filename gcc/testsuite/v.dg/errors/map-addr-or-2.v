// As with the official compiler, the address of a map value is taken only
// in unsafe code, also with an or block for a missing key.
fn main() {
	m := {
		'a': 1
	}
	p := &m['a'] or { nil } // { dg-error "cannot take the address of map values outside 'unsafe'" }
	println(p)
}
