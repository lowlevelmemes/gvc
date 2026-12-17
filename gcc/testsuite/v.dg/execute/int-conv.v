// Integer values convert to other integer types in assignments, returns
// and field values, and as arguments where they promote; C functions take
// integer arguments of any integer type.
fn C.abs(x i32) i32

struct S {
	small u8
}

fn wide(x i64) i64 {
	return x
}

fn narrow(x u64) u16 {
	return x
}

fn main() {
	big := u64(0x1_0005)
	mut a := i32(0)
	a = big
	s := S{
		small: big
	}
	println(a)
	println(s.small)
	println(narrow(big))
	println(wide(u32(7)))
	n := i64(-9)
	println(unsafe { C.abs(n) })
}

// { dg-do run }
// { dg-output-file "int-conv.out" }
