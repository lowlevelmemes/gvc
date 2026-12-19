// { dg-do compile }
import os

enum Where {
	a = os.SeekMode.end // { dg-error "must be an integer, not a value of" }
	b = int(os.SeekMode.nowhere) // { dg-error "enum value must be a compile-time constant" }
}

fn main() {
	println(@VMOD_FILE) // { dg-error "can only be used in projects that have a .v.mod. file" }
	println(@VMODHASH) // { dg-error "can only be used in projects that have a .v.mod. file" }
	println(os.args.len)
}
