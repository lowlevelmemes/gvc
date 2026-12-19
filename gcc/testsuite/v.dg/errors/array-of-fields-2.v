// Only unsafe code may make an array of its fields, or take one for an array
// of some type.
fn main() {
	a := array{ // { dg-error "can only be made of its fields in .unsafe. blocks" }
		len: 3
	}
	b := unsafe {
		array{
			len: 0
		}
	}
	c := []int(b) // { dg-error "unsafe" }
	d := unsafe {
		array{
			size: 1 // { dg-error "unknown field .size." }
		}
	}
	_ = a
	_ = c
	_ = d
}
