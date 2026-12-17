// The unsafe methods of arrays and maps, unsafe in the official builtin
// module, are called only in unsafe code.
module main

fn main() {
	mut a := [[1, 2], [3]]
	_ = a.clone_to_depth(1) // { dg-error "must be called from an 'unsafe' block" }
	_ = a.repeat_to_depth(2, 1) // { dg-error "must be called from an 'unsafe' block" }
	_ = a.pointers() // { dg-error "must be called from an 'unsafe' block" }
	a.reset() // { dg-error "must be called from an 'unsafe' block" }
	mut m := {
		'a': 1
	}
	m.free() // { dg-error "must be called from an 'unsafe' block" }
}
