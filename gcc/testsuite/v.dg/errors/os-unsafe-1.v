// The functions that read memory through a voidptr are for unsafe code.
import os

fn main() {
	mut f := os.create('/dev/null') or { return }
	x := 5
	println(f.write_ptr(&x, 8)) // { dg-error "must be called from an .unsafe. block" }
	println(f.write_ptr_at(&x, 8, 0)) // { dg-error "must be called from an .unsafe. block" }
	f.write_full_buffer(&x, 8) or {} // { dg-error "must be called from an .unsafe. block" }
	println(unsafe { f.write_ptr(&x, 8) })
	f.close()
}
