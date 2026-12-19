// As with the official compiler, `&T{x}` of a scalar type T is a
// reference to a copy of x on the heap.
struct Hh {
	p &int
}

fn main() {
	value := 5
	h := Hh{
		p: &int{value}
	}
	println(*h.p)
	mut q := &int{7}
	unsafe {
		*q = 8
	}
	println(*q)
	r := &u8{9}
	println(*r)
	t := &f64{1.5}
	println(*t)
	b := &bool{true}
	println(*b)
	println(value)
}

// { dg-output-file "scalar-box-1.out" }
