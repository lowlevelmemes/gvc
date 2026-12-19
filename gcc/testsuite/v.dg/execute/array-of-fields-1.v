// An untyped array may be made of its fields in unsafe code, and cast to one
// of a type.
fn cached[T](len int) []T {
	return unsafe {
		[]T(array{
			data:         vcalloc(len * int(sizeof(T)))
			len:          len
			cap:          len
			element_size: int(sizeof(T))
			flags:        .nogrow | .nofree
		})
	}
}

fn parts() {
	mut s := [1, 2, 3]
	unsafe {
		p := &array(&s)
		println(p.len)
		raw := array{
			data:         s.data
			len:          2
			cap:          2
			element_size: int(sizeof(int))
		}
		println(raw.len)
		println([]int(raw))
	}
}

fn main() {
	parts()
	mut a := cached[int](3)
	a[1] = 5
	println(a)
}

// { dg-output-file "array-of-fields-1.out" }
