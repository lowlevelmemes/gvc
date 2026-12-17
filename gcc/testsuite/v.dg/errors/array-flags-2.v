// The flags of an array are read-only outside unsafe code.
module main

fn main() {
	mut a := [1]
	a.flags.set(.noscan_data) // { dg-error "'a.flags' cannot be modified outside 'unsafe'" }
	unsafe { a.flags.set(.noslices) }
}
