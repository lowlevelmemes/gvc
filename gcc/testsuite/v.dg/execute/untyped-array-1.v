// An untyped array made in unsafe code passes for a typed one.
// { dg-do run }
// { dg-output-file "untyped-array-1.out" }

fn view(p voidptr, n int) []u32 {
	return unsafe {
		array{
			data:         if n == 0 { nil } else { p }
			len:          n
			cap:          n
			element_size: sizeof(u32)
			flags:        .nogrow | .nofree
		}
	}
}

fn main() {
	a := [u32(1), 2, 3]
	b := view(a.data, 3)
	println(b)
	println(view(a.data, 0).len)
}
